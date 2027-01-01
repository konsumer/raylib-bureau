// The window's size, in the UI's points and in pixels.
#pragma once

#include <raylib.h>

#include <string>

// raylib counts in points on a desktop. On a phone it counts in pixels, and so does the web here:
// its canvas is as sharp as the screen is, which raylib does not do by itself.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
#define RAYLIB_USES_PIXELS 1
#else
#define RAYLIB_USES_PIXELS 0
#endif

struct Screen {
  float width = 0;   // points
  float height = 0;  // points
  float scale = 1;   // pixels to a point
  int pixelWidth = 0;
  int pixelHeight = 0;

  bool operator==(const Screen&) const = default;

  /** The screen now. */
  static Screen now();

  /** One of raylib's positions, like the mouse's, in points. */
  Vector2 toPoints(Vector2 position) const;
  /** Points, as raylib counts them. */
  Vector2 fromPoints(Vector2 point) const;
};

/** Opens the window, and the sound. */
void openWindow(const char* title, int width, int height);
void closeWindow();
/** What openWindow() was given. The settings are saved under it. */
const std::string& windowTitle();
/** Once a frame: keeps the web's canvas the size of its page. */
void fitWindow();
