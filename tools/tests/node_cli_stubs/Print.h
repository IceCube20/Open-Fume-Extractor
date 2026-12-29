#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t* bytes, size_t count) { for (size_t i=0;i<count;++i) write(bytes[i]); return count; }
  size_t write(const char* text) { return write(reinterpret_cast<const uint8_t*>(text),strlen(text)); }
  void println(const char* text) { write(text); write("\n"); }
  void println() { write("\n"); }
  void printf(const char* format, ...) { char text[512]; va_list args; va_start(args,format); vsnprintf(text,sizeof(text),format,args); va_end(args); write(text); }
};
