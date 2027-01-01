// The sounds that the UI's controls make (src/lib/stage.tsx asks for them). They are made here, so there are no files.
#pragma once

#include <raylib.h>

#include <map>
#include <string>

class Sounds {
 public:
  Sounds();
  ~Sounds();
  Sounds(const Sounds&) = delete;
  Sounds& operator=(const Sounds&) = delete;

  /** One of Bureau's names: select, click, open, cancel or deny. */
  void play(const std::string& name);

 private:
  std::map<std::string, Sound> sounds_;
};
