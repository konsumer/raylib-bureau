#include "window.h"

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

static std::string title_;

const std::string& windowTitle() {
  return title_;
}

Screen Screen::now() {
  Screen screen;
  screen.pixelWidth = GetRenderWidth();
  screen.pixelHeight = GetRenderHeight();
#if RAYLIB_USES_PIXELS
  screen.pixelWidth = GetScreenWidth();
  screen.pixelHeight = GetScreenHeight();
  screen.scale = std::max(GetWindowScaleDPI().x, 1.0f);
  screen.width = GetScreenWidth() / screen.scale;
  screen.height = GetScreenHeight() / screen.scale;
#else
  screen.scale = std::max(GetWindowScaleDPI().x, 1.0f);
  screen.width = static_cast<float>(GetScreenWidth());
  screen.height = static_cast<float>(GetScreenHeight());
#endif
  return screen;
}

Vector2 Screen::toPoints(Vector2 position) const {
#if RAYLIB_USES_PIXELS
  return {position.x / scale, position.y / scale};
#else
  return position;
#endif
}

Vector2 Screen::fromPoints(Vector2 point) const {
#if RAYLIB_USES_PIXELS
  return {point.x * scale, point.y * scale};
#else
  return point;
#endif
}

void openWindow(const char* title, int width, int height) {
  title_ = title;
  SetTraceLogLevel(LOG_WARNING);
#if !RAYLIB_USES_PIXELS
  // the files lie beside the game, so its folder can be copied anywhere
  ChangeDirectory(GetApplicationDirectory());
#endif
  unsigned int flags = FLAG_VSYNC_HINT;
#if RAYLIB_USES_PIXELS
  // android gives the whole screen when asked for no size, and fitWindow() sizes the web's
#ifdef __ANDROID__
  width = height = 0;
#endif
#else
  flags |= FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI;
#endif
#ifndef __ANDROID__
  flags |= FLAG_MSAA_4X_HINT;  // raylib opens nothing at all on a phone that can't
#endif
  SetConfigFlags(flags);
  InitWindow(width, height, title);
  SetExitKey(KEY_NULL);  // escape closes things in the UI, not the game
  InitAudioDevice();
  fitWindow();
#if !RAYLIB_USES_PIXELS
  SetWindowMinSize(480, 360);
#endif
}

void closeWindow() {
  CloseAudioDevice();
  CloseWindow();
}

void fitWindow() {
#ifdef __EMSCRIPTEN__
  // src/web/shell.html stretches the canvas over the page
  const float scale = GetWindowScaleDPI().x;
  const int width = static_cast<int>(std::lround(EM_ASM_INT({return window.innerWidth}) * scale));
  const int height = static_cast<int>(std::lround(EM_ASM_INT({return window.innerHeight}) * scale));
  if (width > 0 && height > 0 && (width != GetScreenWidth() || height != GetScreenHeight())) {
    SetWindowSize(width, height);
  }
#endif
}
