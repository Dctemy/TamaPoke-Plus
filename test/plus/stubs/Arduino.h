#pragma once
#include <stdint.h>
#include <stddef.h>
struct String { const char* c_str() const { return ""; } };
inline uint32_t millis() { return 0; }
template <class T> T min(T a, T b) { return a < b ? a : b; }
