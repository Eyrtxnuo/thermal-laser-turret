#include "neopixel.h"

inline int _ctoo(unsigned char c, int b){//light component to output value
    return (int)(c*(b/255.0));
}
inline int ctoo(unsigned char c){//wrapper
    return _ctoo(c, RGB_BRIGHTNESS);
}


void setNEOColor(unsigned char r,unsigned char g,unsigned char b){
  neopixelWrite(RGB_BUILTIN,ctoo(r),ctoo(g),ctoo(b));
}

