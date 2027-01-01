#include "sounds.h"

#include <cmath>
#include <vector>

namespace {

/** A short square wave that slides from one pitch to another, and fades. */
Sound blip(float from, float to, float seconds) {
  constexpr int kRate = 22050;
  const int count = static_cast<int>(seconds * kRate);
  std::vector<short> samples(count);
  float phase = 0;
  for (int index = 0; index < count; ++index) {
    const float done = static_cast<float>(index) / count;
    phase += (from + (to - from) * done) / kRate;
    const float fade = (1 - done) * (1 - done);
    samples[index] = static_cast<short>((std::fmod(phase, 1.0f) < 0.5f ? 4000 : -4000) * fade);
  }
  return LoadSoundFromWave({static_cast<unsigned int>(count), kRate, 16, 1, samples.data()});
}

}  // namespace

Sounds::Sounds() {
  sounds_["select"] = blip(660, 880, 0.07f);
  sounds_["click"] = blip(440, 440, 0.03f);
  sounds_["open"] = blip(330, 660, 0.1f);
  sounds_["cancel"] = blip(440, 220, 0.1f);
  sounds_["deny"] = blip(130, 110, 0.15f);
}

Sounds::~Sounds() {
  for (const auto& [name, sound] : sounds_) UnloadSound(sound);
}

void Sounds::play(const std::string& name) {
  const auto found = sounds_.find(name);
  if (found != sounds_.end())
    PlaySound(found->second);
}
