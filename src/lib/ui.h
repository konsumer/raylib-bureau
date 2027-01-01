// Everything between raylib and Bureau, so a game only needs this:
//
//   struct Game {
//     Ui ui;
//     void frame() {
//       ui.update();
//       ui.setState({{"score", score}});
//       BeginDrawing();
//       ...
//       ui.draw();
//       EndDrawing();
//     }
//   };
//   int main() { return run<Game>("My game", 1280, 720); }
#pragma once

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include <functional>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "window.h"

class Ui {
 public:
  /** What TypeScript gave to a function: args[0], args[1]... */
  using Args = const nlohmann::json&;

  Ui();
  ~Ui();

  /** Gives TypeScript a function to call. Do this before the first frame. */
  void on(const std::string& name, std::function<void(Args)> handler);
  /** What `useGame()` returns in TypeScript. Give it each frame: only a change is sent. */
  void setState(const nlohmann::json& state);

  /** First in a frame: gives the UI its input, and runs the functions that it called. */
  void update();
  /** Last in a frame: draws the UI over the game. The camera is for what stands in the world, like labels. */
  void draw(const Camera3D& camera = {});

  /** The mouse or a finger, where the UI is not in the way. */
  struct Pointer {
    Vector2 position;
    bool isClicked;
    Vector2 drag;  // since the last frame, in points
    float wheel;
  } pointer = {};

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

/** "#ff0000", as raylib's. */
inline Color hexColor(const std::string& hex) {
  return GetColor(static_cast<unsigned int>(std::strtoul((hex.substr(1) + "ff").c_str(), nullptr, 16)));
}

/** Opens a window, and calls the game's frame() until it is closed. */
template <typename Game>
int run(const char* title, int width, int height) {
  openWindow(title, width, height);
  Game* game = new Game();
#ifdef __EMSCRIPTEN__
  // the browser calls each frame, for as long as the page is open
  emscripten_set_main_loop_arg([](void* game) { static_cast<Game*>(game)->frame(); }, game, 0, false);
#else
  while (!WindowShouldClose()) game->frame();
  delete game;
  closeWindow();
#endif
  return 0;
}
