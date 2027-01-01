// Settings that outlive the game: Bureau's `platform.storage`, in a JSON file, or localStorage on the web.
#pragma once

#include <jsi/jsi.h>

#include <map>
#include <mutex>
#include <string>

class Storage {
 public:
  Storage();
  /** Once a frame, in the game's loop: writes what changed. */
  void save();
  /** Adds storageGet, storageSet and storageRemove, on the UI's thread. */
  void install(facebook::jsi::Runtime& js, facebook::jsi::Object& native);

 private:
  std::mutex mutex_;
  std::map<std::string, std::string> values_;
  bool isChanged_ = false;
};
