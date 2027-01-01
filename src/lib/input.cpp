#include "input.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <nlohmann/json.hpp>
#include <utility>
#include <vector>

#ifndef __ANDROID__
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>  // the one that raylib's window is made with
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace {

/** raylib's mouse buttons, in the order of Bureau's numbers. */
constexpr std::array kMouseButtons = {MOUSE_BUTTON_LEFT, MOUSE_BUTTON_MIDDLE, MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_SIDE, MOUSE_BUTTON_EXTRA};

/** raylib's gamepad buttons, in the order of Bureau's GamepadButton: a browser's "standard" one. */
constexpr std::array kPadButtons = {
    GAMEPAD_BUTTON_RIGHT_FACE_DOWN,
    GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
    GAMEPAD_BUTTON_RIGHT_FACE_LEFT,
    GAMEPAD_BUTTON_RIGHT_FACE_UP,
    GAMEPAD_BUTTON_LEFT_TRIGGER_1,
    GAMEPAD_BUTTON_RIGHT_TRIGGER_1,
    GAMEPAD_BUTTON_LEFT_TRIGGER_2,
    GAMEPAD_BUTTON_RIGHT_TRIGGER_2,
    GAMEPAD_BUTTON_MIDDLE_LEFT,
    GAMEPAD_BUTTON_MIDDLE_RIGHT,
    GAMEPAD_BUTTON_LEFT_THUMB,
    GAMEPAD_BUTTON_RIGHT_THUMB,
    GAMEPAD_BUTTON_LEFT_FACE_UP,
    GAMEPAD_BUTTON_LEFT_FACE_DOWN,
    GAMEPAD_BUTTON_LEFT_FACE_LEFT,
    GAMEPAD_BUTTON_LEFT_FACE_RIGHT,
};
constexpr std::array kPadAxes = {GAMEPAD_AXIS_LEFT_X, GAMEPAD_AXIS_LEFT_Y, GAMEPAD_AXIS_RIGHT_X, GAMEPAD_AXIS_RIGHT_Y};
constexpr int kMaxPads = 4;

/** What the mouse's buttons did since the last frame, in order. raylib only tells how each is when a
 * frame begins, and so misses a click that was over sooner, like a tap on a trackpad. */
struct Click {
  int button;
  bool isDown;
};
std::vector<Click> clicks;

/** How far the wheel went since the last frame. raylib keeps the last event, and a trackpad sends several. */
Vector2 wheeled = {};

#ifndef __ANDROID__
GLFWmousebuttonfun raylibsButtonCallback;
GLFWscrollfun raylibsScrollCallback;
#endif

/** The points in one step of the wheel: ten of a trackpad's on a mac, and elsewhere one notch of a mouse. */
#ifdef __APPLE__
constexpr float kWheelStep = 10;
#else
constexpr float kWheelStep = 60;
#endif

/** A key as Bureau knows it: where it sits, and what it does. */
struct Key {
  int key;
  const char* code;
  const char* name;
  /** It types something, which the keyboard's layout may say is another character. */
  bool isTyped = false;
};

/** The keys that have no rule in codeOf(). */
constexpr Key kKeys[] = {
    {KEY_SPACE, "Space", " "},
    {KEY_ENTER, "Enter", "Enter"},
    {KEY_ESCAPE, "Escape", "Escape"},
    {KEY_BACK, "Escape", "Escape"},  // android's back
    {KEY_TAB, "Tab", "Tab"},
    {KEY_BACKSPACE, "Backspace", "Backspace"},
    {KEY_INSERT, "Insert", "Insert"},
    {KEY_DELETE, "Delete", "Delete"},
    {KEY_LEFT, "ArrowLeft", "ArrowLeft"},
    {KEY_RIGHT, "ArrowRight", "ArrowRight"},
    {KEY_UP, "ArrowUp", "ArrowUp"},
    {KEY_DOWN, "ArrowDown", "ArrowDown"},
    {KEY_PAGE_UP, "PageUp", "PageUp"},
    {KEY_PAGE_DOWN, "PageDown", "PageDown"},
    {KEY_HOME, "Home", "Home"},
    {KEY_END, "End", "End"},
    {KEY_LEFT_SHIFT, "ShiftLeft", "Shift"},
    {KEY_RIGHT_SHIFT, "ShiftRight", "Shift"},
    {KEY_LEFT_CONTROL, "ControlLeft", "Control"},
    {KEY_RIGHT_CONTROL, "ControlRight", "Control"},
    {KEY_LEFT_ALT, "AltLeft", "Alt"},
    {KEY_RIGHT_ALT, "AltRight", "Alt"},
    {KEY_LEFT_SUPER, "MetaLeft", "Meta"},
    {KEY_RIGHT_SUPER, "MetaRight", "Meta"},
    {KEY_GRAVE, "Backquote", "`", true},
    {KEY_MINUS, "Minus", "-", true},
    {KEY_EQUAL, "Equal", "=", true},
    {KEY_LEFT_BRACKET, "BracketLeft", "[", true},
    {KEY_RIGHT_BRACKET, "BracketRight", "]", true},
    {KEY_BACKSLASH, "Backslash", "\\", true},
    {KEY_SEMICOLON, "Semicolon", ";", true},
    {KEY_APOSTROPHE, "Quote", "'", true},
    {KEY_COMMA, "Comma", ",", true},
    {KEY_PERIOD, "Period", ".", true},
    {KEY_SLASH, "Slash", "/", true},
    {KEY_KP_DECIMAL, "NumpadDecimal", "."},
    {KEY_KP_DIVIDE, "NumpadDivide", "/"},
    {KEY_KP_MULTIPLY, "NumpadMultiply", "*"},
    {KEY_KP_SUBTRACT, "NumpadSubtract", "-"},
    {KEY_KP_ADD, "NumpadAdd", "+"},
    {KEY_KP_ENTER, "NumpadEnter", "Enter"},
    {KEY_KP_EQUAL, "NumpadEqual", "="},
};

const Key* find(int key) {
  const auto found = std::find_if(std::begin(kKeys), std::end(kKeys), [&](const Key& known) { return known.key == key; });
  return found == std::end(kKeys) ? nullptr : found;
}

/** Where a key sits on the keyboard, or nothing for one that Bureau has no use for. */
std::string codeOf(int key) {
  const char letter = static_cast<char>(key);  // raylib's numbers are ASCII's
  if (key >= KEY_A && key <= KEY_Z)
    return std::string("Key") + letter;
  if (key >= KEY_ZERO && key <= KEY_NINE)
    return std::string("Digit") + letter;
  if (key >= KEY_F1 && key <= KEY_F12)
    return "F" + std::to_string(key - KEY_F1 + 1);
  if (key >= KEY_KP_0 && key <= KEY_KP_9)
    return "Numpad" + std::to_string(key - KEY_KP_0);
  const Key* known = find(key);
  return known ? known->code : "";
}

/** What a key does, or the character it types without shift: a text field gets its text whole, from typed(). */
std::string nameOf(int key, const std::string& code) {
  if (key >= KEY_F1 && key <= KEY_F12)
    return code;
  if (key >= KEY_KP_0 && key <= KEY_KP_9)
    return code.substr(code.size() - 1);
  const Key* known = find(key);
  if (known && !known->isTyped)
    return known->name;
#if !RAYLIB_USES_PIXELS
  // only a desktop knows the layout. Ctrl+C has to work on a greek keyboard too, so ASCII or nothing
  const char* typed = GetKeyName(key);
  if (typed && std::isprint(static_cast<unsigned char>(typed[0])))
    return typed;
#endif
  if (known)
    return known->name;
  return std::string(1, static_cast<char>(std::tolower(key)));
}

/** One of Bureau's events, with the modifiers that are held. */
template <typename Event>
Event eventNow() {
  const auto isHeld = [](int left, int right) { return IsKeyDown(left) || IsKeyDown(right); };
  Event event;
  event.shift = isHeld(KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT);
  event.control = isHeld(KEY_LEFT_CONTROL, KEY_RIGHT_CONTROL);
  event.alt = isHeld(KEY_LEFT_ALT, KEY_RIGHT_ALT);
  event.meta = isHeld(KEY_LEFT_SUPER, KEY_RIGHT_SUPER);
  return event;
}

MouseCursor cursorOf(const bureau::Ui::Frame& frame) {
  if (frame.cursor == "text")
    return MOUSE_CURSOR_IBEAM;
  if (frame.cursor == "crosshair")
    return MOUSE_CURSOR_CROSSHAIR;
  if (frame.cursor == "move" || frame.cursor == "grab")
    return MOUSE_CURSOR_RESIZE_ALL;
  if (frame.cursor == "ew-resize")
    return MOUSE_CURSOR_RESIZE_EW;
  if (frame.cursor == "ns-resize")
    return MOUSE_CURSOR_RESIZE_NS;
  if (frame.cursor == "not-allowed")
    return MOUSE_CURSOR_NOT_ALLOWED;
  if (frame.pressable)
    return MOUSE_CURSOR_POINTING_HAND;
  return MOUSE_CURSOR_DEFAULT;
}

#ifdef __EMSCRIPTEN__
std::string browserPasted;  // only for the page's own thread, like all of raylib
bool hasBrowserPasted = false;
#endif

}  // namespace

#ifdef __EMSCRIPTEN__
/** src/web/shell.html calls this: a browser only gives its clipboard to a paste event. */
extern "C" EMSCRIPTEN_KEEPALIVE void game_paste(const char* text) {
  browserPasted = text;
  hasBrowserPasted = true;
}
#endif

Input::Input() {
#ifndef __ANDROID__
  GLFWwindow* const window = glfwGetCurrentContext();
  raylibsButtonCallback = glfwSetMouseButtonCallback(window, [](GLFWwindow* window, int button, int action, int mods) {
    clicks.push_back({button, action == GLFW_PRESS});
    raylibsButtonCallback(window, button, action, mods);
  });
  raylibsScrollCallback = glfwSetScrollCallback(window, [](GLFWwindow* window, double x, double y) {
    wheeled.x += static_cast<float>(x);
    wheeled.y += static_cast<float>(y);
    raylibsScrollCallback(window, x, y);
  });
#endif
}

void Input::send(bureau::Ui& ui, const Screen& screen) {
  if (sendTouches(ui, screen)) {
    wasTouched_ = true;
    clicks.clear();
  } else if (wasTouched_) {
    // the mouse that raylib made of the finger is still where that was lifted
    wasTouched_ = false;
    mouse_ = screen.toPoints(GetMousePosition());
    clicks.clear();
  } else {
    sendMouse(ui, screen);
  }
  sendKeys(ui);
  sendGamepads(ui);

  std::string typed;
  while (const int character = GetCharPressed()) {
    int size = 0;
    const char* bytes = CodepointToUTF8(character, &size);
    typed.append(bytes, size);
  }
  if (!typed.empty())
    ui.typed(typed);
}

bool Input::sendTouches(bureau::Ui& ui, const Screen& screen) {
#if RAYLIB_USES_PIXELS
  using Kind = bureau::PointerEvent::Kind;
  std::map<int, Vector2> now;
  for (int index = 0; index < GetTouchPointCount(); ++index) {
    now[GetTouchPointId(index)] = screen.toPoints(GetTouchPosition(index));
  }
  const auto send = [&](Kind kind, int id, Vector2 at) {
    bureau::PointerEvent event;
    event.kind = kind;
    event.touch = true;
    event.id = id;
    event.x = at.x;
    event.y = at.y;
    ui.pointer(event);
  };
  for (const auto& [id, at] : fingers_) {
    if (!now.contains(id))
      send(Kind::Up, id, at);
  }
  for (const auto& [id, at] : now) {
    const auto before = fingers_.find(id);
    if (before == fingers_.end()) {
      send(Kind::Down, id, at);
    } else if (before->second.x != at.x || before->second.y != at.y) {
      send(Kind::Move, id, at);
    }
  }
  const bool isTouched = !now.empty() || !fingers_.empty();
  fingers_ = std::move(now);
  return isTouched;
#else
  return false;
#endif
}

void Input::sendMouse(bureau::Ui& ui, const Screen& screen) {
#ifndef __ANDROID__
  using Kind = bureau::PointerEvent::Kind;
  auto event = eventNow<bureau::PointerEvent>();
  const auto send = [&](Kind kind) {
    event.kind = kind;
    ui.pointer(event);
  };

  const Vector2 mouse = screen.toPoints(GetMousePosition());
  event.x = mouse.x;
  event.y = mouse.y;
  if (mouse.x != mouse_.x || mouse.y != mouse_.y)
    send(Kind::Move);
  if (wasInWindow_ && !IsCursorOnScreen())
    send(Kind::Leave);
  mouse_ = mouse;
  wasInWindow_ = IsCursorOnScreen();

  const Vector2 wheel = std::exchange(wheeled, {});
  event.deltaX = -wheel.x * kWheelStep;
  event.deltaY = -wheel.y * kWheelStep;
  if (wheel.x != 0 || wheel.y != 0)
    send(Kind::Wheel);

  for (const Click& click : std::exchange(clicks, {})) {
    const auto button = std::find(kMouseButtons.begin(), kMouseButtons.end(), click.button);
    if (button == kMouseButtons.end())
      continue;
    event.button = static_cast<int>(button - kMouseButtons.begin());
    send(click.isDown ? Kind::Down : Kind::Up);
  }
#endif
}

void Input::sendKeys(bureau::Ui& ui) {
  auto event = eventNow<bureau::KeyEvent>();
  const auto paste = [&](const char* text) {
    const std::lock_guard lock(mutex_);
    pasted_ = text ? text : "";
  };
  const auto send = [&](int key) {
    event.repeat = IsKeyPressedRepeat(key);
    event.down = IsKeyPressed(key) || event.repeat;
    if (!event.down && !IsKeyReleased(key))
      return;
    event.code = codeOf(key);
    if (event.code.empty())
      return;
    event.key = nameOf(key, event.code);
    if (event.key == "v" && (event.control || event.meta)) {
#ifdef __EMSCRIPTEN__
      return;  // the browser's paste comes by itself, below
#else
      // raylib reads the clipboard on this thread only, and the UI asks on its own
      if (event.down)
        paste(GetClipboardText());
#endif
    }
    ui.key(event);
  };
  send(KEY_BACK);
  for (int key = KEY_SPACE; key <= KEY_KB_MENU; ++key) send(key);

#ifdef __EMSCRIPTEN__
  if (!std::exchange(hasBrowserPasted, false))
    return;
  paste(browserPasted.c_str());
  bureau::KeyEvent pasteKey;
  pasteKey.key = "v";
  pasteKey.code = "KeyV";
  pasteKey.control = true;
  ui.key(pasteKey);
  pasteKey.down = false;
  ui.key(pasteKey);
#endif
}

void Input::sendGamepads(bureau::Ui& ui) {
  nlohmann::json pads = nlohmann::json::array();
  for (int pad = 0; pad < kMaxPads; ++pad) {
    if (!IsGamepadAvailable(pad))
      continue;
    std::vector<int> buttons;
    for (const int button : kPadButtons) buttons.push_back(IsGamepadButtonDown(pad, button));
    std::vector<float> axes;
    for (const int axis : kPadAxes) axes.push_back(GetGamepadAxisMovement(pad, axis));
    const char* name = GetGamepadName(pad);
    pads.push_back({{"id", std::to_string(pad)}, {"name", name ? name : ""}, {"buttons", buttons}, {"axes", axes}});
  }
  // a name can be any bytes, which JSON can't
  std::string text = pads.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
  if (text == gamepads_)
    return;
  gamepads_ = std::move(text);
  ui.gamepads(gamepads_);
}

std::string Input::pasted() {
  const std::lock_guard lock(mutex_);
  return pasted_;
}

void Input::copy(const std::string& text) {
#ifdef __EMSCRIPTEN__
  EM_ASM({ if (navigator.clipboard) navigator.clipboard.writeText(UTF8ToString($0)); }, text.c_str());
#else
  SetClipboardText(text.c_str());
#endif
}

void Input::showCursor(const bureau::Ui::Frame& frame) {
  const MouseCursor cursor = cursorOf(frame);
  // raylib makes a new cursor each time it is asked
  if (cursor != cursor_)
    SetMouseCursor(cursor);
  cursor_ = cursor;
}
