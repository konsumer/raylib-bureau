// The game: a cube that turns. Its UI is in src/ui/App.tsx, and what both know of each other in src/ui/game.ts.
#include "ui.h"

struct Game {
  Ui ui;
  Camera3D camera = {{4, 3, 4}, {0, 0, 0}, {0, 1, 0}, 45, CAMERA_PERSPECTIVE};

  std::string name = "Cube";
  std::string color = "#d95763";
  float speed = 30;  // degrees in a second
  float angle = 0;
  bool isOpen = true;

  // what the UI can do
  Game() {
    ui.on("setName", [this](Ui::Args args) { name = args[0]; });
    ui.on("setColor", [this](Ui::Args args) { color = args[0]; });
    ui.on("setSpeed", [this](Ui::Args args) { speed = args[0]; });
    ui.on("setOpen", [this](Ui::Args args) { isOpen = args[0]; });
  }

  void frame() {
    ui.update();

    // ui.pointer is the mouse or a finger, where the UI is not in the way
    angle += speed * GetFrameTime() + ui.pointer.drag.x;
    camera.fovy = Clamp(camera.fovy + ui.pointer.wheel * 0.05f, 20, 90);
    if (ui.pointer.isClicked) {
      const Ray ray = GetScreenToWorldRay(ui.pointer.position, camera);
      if (GetRayCollisionSphere(ray, {0, 0, 0}, 1).hit)
        isOpen = !isOpen;
    }

    // what the UI knows
    ui.setState({{"name", name}, {"color", color}, {"speed", speed}, {"isOpen", isOpen}, {"fps", GetFPS()}});

    BeginDrawing();
    ClearBackground(GetColor(0x222034ff));
    BeginMode3D(camera);
    rlPushMatrix();
    rlRotatef(angle, 0, 1, 0);
    DrawCube({0, 0, 0}, 1.5f, 1.5f, 1.5f, hexColor(color));
    DrawCubeWires({0, 0, 0}, 1.5f, 1.5f, 1.5f, WHITE);
    rlPopMatrix();
    EndMode3D();
    ui.draw(camera);
    EndDrawing();
  }
};

int main() {
  return run<Game>("raylib + bureau", 1280, 720);
}
