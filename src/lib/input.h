// Mouse, touch, keys, gamepads and the clipboard, from raylib to the UI.
#pragma once

#include <raylib.h>

#include <map>
#include <mutex>
#include <string>

#include "bureau/ui.h"
#include "window.h"

class Input {
 public:
  /** The window must be open. */
  Input();
  /** Sends the UI what happened since the last frame. */
  void send(bureau::Ui& ui, const Screen& screen);
  /** The cursor that the UI asks for. */
  void showCursor(const bureau::Ui::Frame& frame);
  /** What a paste puts in, from any thread. */
  std::string pasted();
  /** Puts text on the clipboard, in the game's loop. */
  static void copy(const std::string& text);

 private:
  /** Returns whether there are fingers on the screen, which raylib makes a mouse of too. */
  bool sendTouches(bureau::Ui& ui, const Screen& screen);
  void sendMouse(bureau::Ui& ui, const Screen& screen);
  void sendKeys(bureau::Ui& ui);
  void sendGamepads(bureau::Ui& ui);

  std::map<int, Vector2> fingers_;  // by their ids, in points
  bool wasTouched_ = false;
  Vector2 mouse_ = {-1, -1};
  bool wasInWindow_ = false;
  MouseCursor cursor_ = MOUSE_CURSOR_DEFAULT;
  std::string gamepads_ = "[]";
  std::mutex mutex_;  // guards pasted_
  std::string pasted_;
};
