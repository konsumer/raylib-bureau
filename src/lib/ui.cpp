// https://github.com/explodi/bureau/blob/main/docs/integrating.md says why each part is here.
//
// The UI runs on a thread of its own. So what it asks for waits in a queue until the next update(),
// and what it reads is a copy of the state, as JSON.
#include "ui.h"

#include <jsi/jsi.h>

#include <array>
#include <cmath>
#include <map>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

#include "bureau/backends/opengl.h"
#include "bureau/bridge.h"
#include "bureau/ui.h"
#include "input.h"
#include "sounds.h"
#include "storage.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/html5_webgl.h>
#endif

namespace jsi = facebook::jsi;
using bureau::bridge::define;
using nlohmann::json;

namespace {

/** A file beside the game, or inside the apk. Any thread can ask for one. */
std::optional<std::string> readFile(const std::string& path) {
  int size = 0;
  unsigned char* data = LoadFileData(path.c_str(), &size);
  if (!data)
    return std::nullopt;
  std::string bytes(reinterpret_cast<char*>(data), size);
  UnloadFileData(data);
  return bytes;
}

std::vector<std::uint8_t> readBundle() {
  const std::string bytes = readFile("ui/bundle.hbc").value_or("");
  return {bytes.begin(), bytes.end()};
}
std::string readLooks() {
  return readFile("tokens.json").value_or("");
}

/** Finds an OpenGL function for Bureau. raylib's own way knows few of the web's. */
void* findGl(const char* name) {
#ifdef __EMSCRIPTEN__
  return emscripten_webgl_get_proc_address(name);
#else
  return rlGetProcAddress(name);
#endif
}

/** The camera's matrix, column by column. */
std::array<double, 16> projectionOf(const Camera3D& camera) {
  const double aspect = static_cast<double>(GetScreenWidth()) / std::max(GetScreenHeight(), 1);
  const double top = camera.fovy / 2;
  const double near = rlGetCullDistanceNear();
  const double far = rlGetCullDistanceFar();
  const Matrix lens = camera.projection == CAMERA_PERSPECTIVE
                          ? MatrixPerspective(camera.fovy * DEG2RAD, aspect, near, far)
                          : MatrixOrtho(-top * aspect, top * aspect, -top, top, near, far);
  // OpenGL's depth goes from -1 to 1, and Bureau's from 0 to 1
  const Matrix depth = MatrixMultiply(MatrixScale(1, 1, 0.5f), MatrixTranslate(0, 0, 0.5f));
  const float16 columns = MatrixToFloatV(MatrixMultiply(MatrixMultiply(GetCameraMatrix(camera), lens), depth));
  std::array<double, 16> matrix;
  std::copy(std::begin(columns.v), std::end(columns.v), matrix.begin());
  return matrix;
}

}  // namespace

struct Ui::Impl {
  explicit Impl(Ui& owner)
      : owner(owner), ui(options()), backend(findGl, rlGetVersion() == RL_OPENGL_ES_30) {
  }
  // the UI's thread uses the rest, so it ends first
  ~Impl() {
    ui.stop();
  }

  bureau::Ui::Options options() {
    bureau::Ui::Options options;
    options.bytecode = readBundle();
    options.tokens = readLooks();
    options.readAsset = [](const std::string& path) { return readFile("assets" + path); };
    options.debugBundle = "ui/bundle.hbc";
    options.width = screen.width;
    options.height = screen.height;
    options.scale = screen.scale;
    options.onError = [](const std::string& message) { TraceLog(LOG_ERROR, "UI: %s", message.c_str()); };
    options.install = [this](jsi::Runtime& js, jsi::Object& native) { install(js, native); };
    options.uninstall = [this](jsi::Runtime&) { watcher.reset(); };
    options.surfacePointer = [this](const std::string& kind, const bureau::PointerEvent& event) {
      later([this, kind, event] { point(kind, event); });
    };
    options.readClipboard = [this] { return input.pasted(); };
    options.writeClipboard = [this](const std::string& text) {
      later([text] { Input::copy(text); });
    };
    return options;
  }

  /** Makes `__native`, which src/lib/connect.ts uses. This is on the UI's thread. */
  void install(jsi::Runtime& js, jsi::Object& native) {
    storage.install(js, native);
    define(js, native, "state", [this](jsi::Runtime& js, const jsi::Value&, const jsi::Value*, size_t) {
      return readState(js);
    });
    define(js, native, "watch", [this](jsi::Runtime& js, const jsi::Value&, const jsi::Value* args, size_t) {
      watcher = args[0].asObject(js).asFunction(js);
      return jsi::Value::undefined();
    });
    // for the edits that need the whole UI to start over (tools/dev.ts)
    define(js, native, "reloadUi", [this](jsi::Runtime&, const jsi::Value&, const jsi::Value*, size_t) {
      ui.reload(readBundle(), readLooks());
      return jsi::Value::undefined();
    });
    for (const auto& [name, handler] : handlers) {
      define(js, native, name.c_str(), [this, &handler](jsi::Runtime& js, const jsi::Value&, const jsi::Value* args, size_t count) {
        json given = json::array();
        for (size_t index = 0; index < count; ++index) given.push_back(bureau::bridge::jsonOf(js, args[index]));
        later([&handler, given = std::move(given)] { handler(given); });
        return jsi::Value::undefined();
      });
    }
  }

  jsi::Value readState(jsi::Runtime& js) {
    const std::lock_guard lock(mutex);
    return jsi::Value::createFromJsonUtf8(js, reinterpret_cast<const std::uint8_t*>(stateText.data()), stateText.size());
  }

  /** Leaves something for the next update(), from any thread. */
  void later(std::function<void()> task) {
    const std::lock_guard lock(mutex);
    tasks.push_back(std::move(task));
  }

  /** The pointer, where it misses the UI. */
  void point(const std::string& kind, const bureau::PointerEvent& event) {
    Pointer& pointer = owner.pointer;
    const Vector2 at = {event.x, event.y};
    pointer.position = screen.fromPoints(at);
    if (kind == "wheel")
      pointer.wheel += event.deltaY;
    if (kind == "down") {
      isDown = true;
      dragged = 0;
    }
    if (kind == "move" && isDown) {
      const Vector2 moved = Vector2Subtract(at, last);
      pointer.drag = Vector2Add(pointer.drag, moved);
      dragged += Vector2Length(moved);
    }
    // a press that hardly moved is a click
    if (kind == "up" && isDown && dragged < 6)
      pointer.isClicked = true;
    if (kind == "up" || kind == "upAnywhere")
      isDown = false;
    last = at;
  }

  Ui& owner;
  Screen screen = Screen::now();
  Sounds sounds;
  Storage storage;
  Input input;
  std::map<std::string, std::function<void(Args)>> handlers;

  std::mutex mutex;  // guards the two below
  std::vector<std::function<void()>> tasks;
  std::string stateText = "null";

  json state;
  std::optional<jsi::Function> watcher;  // only for the UI's thread
  bool isDown = false;
  float dragged = 0;
  Vector2 last = {};

  bureau::Ui ui;
  bureau::OpenGlBackend backend;
  std::shared_ptr<const bureau::DisplayList> list;
  bool isStarted = false;
};

Ui::Ui() : impl_(std::make_unique<Impl>(*this)) {
  on("playSound", [this](Args args) { impl_->sounds.play(args[0]); });
}
Ui::~Ui() = default;

void Ui::on(const std::string& name, std::function<void(Args)> handler) {
  impl_->handlers[name] = std::move(handler);
}

void Ui::setState(const json& state) {
  if (state == impl_->state)
    return;
  impl_->state = state;
  {
    const std::lock_guard lock(impl_->mutex);
    impl_->stateText = bureau::bridge::jsonText(state);
  }
  const auto tell = [impl = impl_.get()](jsi::Runtime& js) {
    if (impl->watcher)
      impl->watcher->call(js, impl->readState(js));
  };
  if (impl_->isStarted)
    impl_->ui.post(tell, "state");
}

void Ui::update() {
  fitWindow();
  if (const Screen now = Screen::now(); now != impl_->screen) {
    impl_->screen = now;
    impl_->ui.resize(now.width, now.height, now.scale);
  }
  if (impl_->isStarted) {
    impl_->ui.refresh(GetTime() * 1000);
    impl_->input.send(impl_->ui, impl_->screen);
  }

  pointer = {.position = pointer.position};
  std::vector<std::function<void()>> tasks;
  {
    const std::lock_guard lock(impl_->mutex);
    tasks.swap(impl_->tasks);
  }
  for (const auto& task : tasks) task();
  impl_->storage.save();
}

void Ui::draw(const Camera3D& camera) {
  // not before now, when the game has its functions and its first state
  if (!std::exchange(impl_->isStarted, true))
    impl_->ui.start();
  if (camera.fovy > 0)
    impl_->ui.setProjection(projectionOf(camera));

  rlDrawRenderBatchActive();  // what raylib still holds goes under the UI
  bureau::Ui::Frame frame = impl_->ui.takeFrame();
  impl_->backend.upload(frame.uploads);
  if (frame.list)
    impl_->list = std::move(frame.list);
  if (impl_->list)
    impl_->backend.draw(*impl_->list, impl_->screen.pixelWidth, impl_->screen.pixelHeight);
  impl_->input.showCursor(frame);
}
