/*
  BlinkRGB

  Demonstrates usage of onboard RGB LED on some ESP dev boards.

  Calling digitalWrite(RGB_BUILTIN, HIGH) will use hidden RGB driver.
    
  RGBLedWrite demonstrates controll of each channel:
  void neopixelWrite(uint8_t pin, uint8_t red_val, uint8_t green_val, uint8_t blue_val)

  WARNING: After using digitalWrite to drive RGB LED it will be impossible to drive the same pin
    with normal HIGH/LOW level
*/
/**
File wrapper per la gestione del neopixel onboard.

codice basato dal file BlinkRGB fornito da WaveShare, il progettatore della scheda.
*/

#define RGB_BRIGHTNESS 200 // molto alta, per essere visibile anche con la scheda "nascosta" (0-255)

#ifdef RGB_BUILTIN
#undef RGB_BUILTIN
#endif
#define RGB_BUILTIN 21   //define RGB_BUILTIN a 21 sovrascrivendo eventuale valore da libreria (dal codice di WaveShare)

int _ctoo(unsigned char c, int b){//light component to output value
    return (int)(c*(b/255.0));
}

int ctoo(unsigned char c){//wrapper
    return _ctoo(c, RGB_BRIGHTNESS);
}

void setNEOColor(unsigned char r,unsigned char g,unsigned char b){
  neopixelWrite(RGB_BUILTIN,ctoo(r),ctoo(g),ctoo(b));
}


void setup() {
  // No need to initialize the RGB LED
}

// the loop function runs over and over again forever
void loop() {
  setNEOColor(244, 255, 0);
  delay(1000);
  setNEOColor(0, 255, 244);
  delay(1000);
  setNEOColor(255, 0, 244);
  delay(1000);
}





