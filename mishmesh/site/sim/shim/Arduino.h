#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <cmath>
#include <Stream.h>

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define INPUT_PULLDOWN 3
#define F_CPU 16000000UL
#define PROGMEM
#define PGM_P const char*
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_dword(p) (*(const uint32_t*)(p))
#define pgm_read_ptr(p) (*(void* const*)(p))
#define F(s) (s)
#define bitWrite(v, b, on) ((on) ? ((v) |= (1UL << (b))) : ((v) &= ~(1UL << (b))))

using std::isnan;
template <class A, class B> auto max(A a, B b) -> decltype(a + b) { return a > b ? a : b; }
template <class A, class B> auto min(A a, B b) -> decltype(a + b) { return a < b ? a : b; }
typedef uint8_t byte;
typedef bool boolean;

uint32_t millis();
uint32_t micros();
inline void delay(uint32_t) {}
inline void delayMicroseconds(uint32_t) {}
inline void yield() {}

// Active low, as on the boards: a released pin reads HIGH.
extern uint8_t simPins[16];
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int pin) { return pin >= 0 && pin < 16 ? simPins[pin] : HIGH; }
inline int analogRead(int) { return 1023; }

inline void randomSeed(unsigned long s) { srand((unsigned)s); }
inline long random(long hi) { return hi > 0 ? rand() % hi : 0; }
inline long random(long lo, long hi) { return hi > lo ? lo + rand() % (hi - lo) : lo; }

inline char* ltoa(long v, char* buf, int base) {
  sprintf(buf, base == 16 ? "%lx" : "%ld", v);
  return buf;
}
inline char* itoa(int v, char* buf, int base) { return ltoa(v, buf, base); }
