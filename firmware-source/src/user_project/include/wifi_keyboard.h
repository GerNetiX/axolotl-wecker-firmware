#pragma once
#include <cstddef>
#include <cstring>
#include <cstdint>

namespace WifiKeyboard {
enum class Page { lower, upper, symbols, extra };
inline const char* key(Page page, size_t index) {
  static const char* const keys[4][30] = {
    {"q","w","e","r","t","z","u","i","o","p", "a","s","d","f","g","h","j","k","l","ä", "y","x","c","v","b","n","m","ö","ü","ß"},
    {"Q","W","E","R","T","Z","U","I","O","P", "A","S","D","F","G","H","J","K","L","Ä", "Y","X","C","V","B","N","M","Ö","Ü","ß"},
    {"1","2","3","4","5","6","7","8","9","0", "!","\"","#","$","%","&","'","(",")","*", "+",",","-",".","/",":",";","<","=",">"},
    {"?","@","[","\\","]","^","_","`","{","|", "}","~","€","§","°","ä","ö","ü","ß","ß", "Ä","Ö","Ü","-","_","@","#","%","&","+"},
  };
  return index < 30 ? keys[static_cast<size_t>(page)][index] : "";
}
inline void wipe(char* data, size_t size) { volatile char* p = data; while (size--) *p++ = 0; }
inline bool append(char* data, size_t capacity, const char* key) {
  const size_t size = std::strlen(data), extra = std::strlen(key);
  if (size + extra >= capacity) return false;
  std::memcpy(data + size, key, extra + 1); return true;
}
inline void erase(char* data) {
  size_t size = std::strlen(data); if (!size) return;
  --size; while (size && (static_cast<uint8_t>(data[size]) & 0xC0) == 0x80) --size;
  wipe(data + size, std::strlen(data + size));
}
inline size_t characters(const char* data) {
  size_t count = 0;
  for (const auto* p = reinterpret_cast<const uint8_t*>(data); *p; ++p) if ((*p & 0xC0) != 0x80) ++count;
  return count;
}
// Copy only complete UTF-8 characters; never split an SSID or password glyph.
inline void tail(const char* data, size_t maxCharacters, char* target, size_t capacity) {
  size_t count = characters(data);
  while (count > maxCharacters && *data) {
    ++data; while ((*data & 0xC0) == 0x80) ++data; --count;
  }
  const size_t size = std::strlen(data);
  if (size >= capacity) { target[0] = 0; return; }
  std::memcpy(target, data, size + 1);
}
}
