// What Hermes needs to know of Unicode, answered by the browser it runs in. Hermes' own file for
// emscripten leaves most of this out, so toUpperCase() would do nothing. tools/hermes.ts turns that off.
#include <emscripten.h>

#include "hermes/Platform/Unicode/PlatformUnicode.h"

// The preprocessor puts a function on one line, so these do need semicolons.
// clang-format off

EM_JS(int, unicode_compare, (const char16_t* left, size_t leftLength, const char16_t* right, size_t rightLength), {
  const read = (at, length) => String.fromCharCode(...Array.from({ length }, (_, i) => HEAPU16[(at >> 1) + i]));
  return read(left, leftLength).localeCompare(read(right, rightLength));
})

// Writes as much of the answer as there is room for, and returns its whole length.
EM_JS(size_t, unicode_change, (const char16_t* text, size_t length, int change, char16_t* out, size_t room), {
  let value = "";
  for (let i = 0; i < length; i++) value += String.fromCharCode(HEAPU16[(text >> 1) + i]);
  const changes = [
    () => value.toLowerCase(),
    () => value.toUpperCase(),
    () => value.toLocaleLowerCase(),
    () => value.toLocaleUpperCase(),
    () => value.normalize("NFC"),
    () => value.normalize("NFD"),
    () => value.normalize("NFKC"),
    () => value.normalize("NFKD")
  ];
  const answer = changes[change]();
  for (let i = 0; i < Math.min(answer.length, room); i++) HEAPU16[(out >> 1) + i] = answer.charCodeAt(i);
  return answer.length;
})

EM_JS(size_t, unicode_date, (double time, int hasDate, int hasTime, char16_t* out, size_t room), {
  const date = new Date(time);
  const answer = hasDate && hasTime ? date.toLocaleString() : hasDate ? date.toLocaleDateString() : date.toLocaleTimeString();
  for (let i = 0; i < Math.min(answer.length, room); i++) HEAPU16[(out >> 1) + i] = answer.charCodeAt(i);
  return answer.length;
})

// clang-format on

namespace hermes::platform_unicode {

namespace {

enum Change { Lower,
              Upper,
              LocaleLower,
              LocaleUpper,
              Nfc };

void change(llvh::SmallVectorImpl<char16_t>& text, int how) {
  const llvh::SmallVector<char16_t, 64> before(text.begin(), text.end());
  const size_t length = unicode_change(before.data(), before.size(), how, text.data(), text.size());
  const bool fits = length <= text.size();
  text.resize(length);
  // ß is SS in capitals
  if (!fits)
    unicode_change(before.data(), before.size(), how, text.data(), text.size());
}

}  // namespace

int localeCompare(llvh::ArrayRef<char16_t> left, llvh::ArrayRef<char16_t> right) {
  return unicode_compare(left.data(), left.size(), right.data(), right.size());
}

void dateFormat(double unixtimeMs, bool formatDate, bool formatTime, llvh::SmallVectorImpl<char16_t>& buf) {
  buf.resize(128);
  const size_t length = unicode_date(unixtimeMs, formatDate, formatTime, buf.data(), buf.size());
  buf.resize(length < buf.size() ? length : buf.size());
}

void convertToCase(llvh::SmallVectorImpl<char16_t>& text, CaseConversion targetCase, bool useCurrentLocale) {
  const bool isUpper = targetCase == CaseConversion::ToUpper;
  change(text, useCurrentLocale ? (isUpper ? LocaleUpper : LocaleLower) : (isUpper ? Upper : Lower));
}

void normalize(llvh::SmallVectorImpl<char16_t>& buf, NormalizationForm form) { change(buf, Nfc + static_cast<int>(form)); }

}  // namespace hermes::platform_unicode
