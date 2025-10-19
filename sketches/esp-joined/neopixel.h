#pragma once
/**
File wrapper per la gestione del neopixel onboard.

codice basato dal file BlinkRGB fornito da WaveShare, il progettatore della scheda.
*/
#include <Arduino.h>

#define RGB_BRIGHTNESS 255 // molto alta, per essere visibile anche con la scheda "nascosta" (0-255)

#ifdef RGB_BUILTIN
#undef RGB_BUILTIN
#endif
#define RGB_BUILTIN 21   //define RGB_BUILTIN a 21 sovrascrivendo eventuale valore da libreria (dal codice di WaveShare)

inline int _ctoo(unsigned char c, int b);
inline int ctoo(unsigned char c); //wrapper

void setNEOColor(unsigned char r,unsigned char g,unsigned char b);
