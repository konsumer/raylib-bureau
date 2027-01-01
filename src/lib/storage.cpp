#include "storage.h"

#include <raylib.h>

#include <cstdlib>
#include <filesystem>
#include <nlohmann/json.hpp>

#include "bureau/bridge.h"
#include "window.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace jsi = facebook::jsi;

namespace {

#ifdef __EMSCRIPTEN__

std::string readSettings() {
  char* text = static_cast<char*>(EM_ASM_PTR({return stringToNewUTF8(localStorage.getItem(UTF8ToString($0)) || "")}, windowTitle().c_str()));
  std::string settings = text;
  std::free(text);
  return settings;
}

void writeSettings(const std::string& text) {
  EM_ASM({localStorage.setItem(UTF8ToString($0), UTF8ToString($1))}, windowTitle().c_str(), text.c_str());
}

#else

std::string settingsPath() {
  namespace fs = std::filesystem;
  const auto env = [](const char* name) {
    const char* value = std::getenv(name);
    return fs::path(value ? value : "");
  };
#if defined(__ANDROID__)
  return "settings.json";  // raylib puts it in the app's own folder
#else
#if defined(_WIN32)
  const fs::path folder = env("APPDATA");
#elif defined(__APPLE__)
  const fs::path folder = env("HOME") / "Library/Application Support";
#else
  const fs::path folder = env("XDG_CONFIG_HOME").empty() ? env("HOME") / ".config" : env("XDG_CONFIG_HOME");
#endif
  std::error_code ignored;  // what can't be made can't be written to, and raylib says so
  fs::create_directories(folder / windowTitle(), ignored);
  return (folder / windowTitle() / "settings.json").string();
#endif
}

std::string readSettings() {
#ifndef __ANDROID__
  if (!FileExists(settingsPath().c_str()))
    return "";
#endif
  char* text = LoadFileText(settingsPath().c_str());
  std::string settings = text ? text : "";
  UnloadFileText(text);
  return settings;
}

void writeSettings(const std::string& text) { SaveFileText(settingsPath().c_str(), text.c_str()); }

#endif

}  // namespace

Storage::Storage() {
  const auto saved = nlohmann::json::parse(readSettings(), nullptr, false);
  if (!saved.is_object())
    return;
  for (const auto& [key, value] : saved.items()) {
    if (value.is_string())
      values_[key] = value.get<std::string>();
  }
}

void Storage::save() {
  std::string text;
  {
    const std::lock_guard lock(mutex_);
    if (!isChanged_)
      return;
    isChanged_ = false;
    text = bureau::bridge::jsonText(values_);
  }
  writeSettings(text);
}

void Storage::install(jsi::Runtime& js, jsi::Object& native) {
  using bureau::bridge::define;
  using bureau::bridge::stringArg;
  define(js, native, "storageGet", [this](jsi::Runtime& js, const jsi::Value&, const jsi::Value* args, size_t count) {
    const std::lock_guard lock(mutex_);
    const auto found = values_.find(stringArg(js, args, count, 0));
    return found == values_.end() ? jsi::Value::null() : bureau::bridge::jsString(js, found->second);
  });
  define(js, native, "storageSet", [this](jsi::Runtime& js, const jsi::Value&, const jsi::Value* args, size_t count) {
    const std::lock_guard lock(mutex_);
    values_[stringArg(js, args, count, 0)] = stringArg(js, args, count, 1);
    isChanged_ = true;
    return jsi::Value::undefined();
  });
  define(js, native, "storageRemove", [this](jsi::Runtime& js, const jsi::Value&, const jsi::Value* args, size_t count) {
    const std::lock_guard lock(mutex_);
    isChanged_ = values_.erase(stringArg(js, args, count, 0)) > 0 || isChanged_;
    return jsi::Value::undefined();
  });
}
