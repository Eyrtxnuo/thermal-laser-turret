#include "esp32-hal-rgb-led.h"
#include "neopixel.h"

inline int _ctoo(unsigned char c, int b){//calcola valore corretto in base alla luminosità
    return (int)(c*(b/255.0f));
}
inline int ctoo(unsigned char c){//wrapper
    return _ctoo(c, RGB_BRIGHTNESS);
}


void setNEOColor(unsigned char r,unsigned char g,unsigned char b){
  rgbLedWrite(RGB_BUILTIN,ctoo(r),ctoo(g),ctoo(b));
}

