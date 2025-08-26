#include <Servo.h>

#define BAUDRATE 9600
#define DEFAULT_HORIZONTAL 90
#define DEFAULT_VERTICAL 90

#define VER_SPEED 5 // size of steps 
#define HOR_SPEED 1 // size of steps 

bool checksumValidity(char);

Servo base;
Servo shoulder;

int step_base = DEFAULT_HORIZONTAL;
int step_shoulder = DEFAULT_VERTICAL;


void setup() {

  base.attach(11, 500, 1950);       // max and min to set the range of the servo
  shoulder.attach(10, 1500, 2000);  // i think these are outside the acceptable range and default are used.

  base.write(step_base);   // Set initial position to default
  shoulder.write(step_shoulder);

  Serial.begin(BAUDRATE);  // Start serial communication
  while (!Serial);  // Wait for serial port to connect
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if(!checksumValidity(c)){
      Serial.println("Checksum fail!");
      while (Serial.available()) Serial.read(); //flush on error (avoid messages sent in unstable state)
      return;
    }

    /** binary format of message:
    *   0   0   0   0   0   0   0   0
    *   |   |   \_______/   |       |
    *    \_/     vertical    \_____/ 
    *  even/odd parity      horizontal
    * 
    * vertical and horizontal: 000: no move - 001-110: change coordinate - 111: reset
    */
    int hor = (c)&7;
    int ver = (c >> 3) & 7;
    switch (hor) {
      case 0:
        break;
      case 7:
        step_base = DEFAULT_HORIZONTAL;  //reset to default
        break;
      default:
        int norm = hor - 3;
        if (norm <= 0) norm--;  //changed from 1,2,3,4,5,6 to -3,-2,-1,1,2,3
        step_base -= norm * HOR_SPEED;  //inverted, idkw
    }
    switch (ver) {
      case 0:
        break;
      case 7:
        step_shoulder = DEFAULT_VERTICAL;  //reset to default
        break;
      default:
        int norm = ver - 3;
        if (norm <= 0) norm--;  //changed from 1,2,3,4,5,6 to -3,-2,-1,1,2,3
        step_shoulder += norm * VER_SPEED;
    }

    ////////VALUE CLAMPING////////////
    if (step_base > 180) {
      step_base = 180;
    } else if (step_base < 0) {
      step_base = 0;
    }
    if (step_shoulder > 180) {
      step_shoulder = 180;
    } else if (step_shoulder < 0) {
      step_shoulder = 0;
    }
    ///////////////////////////////////
 
    ////Set the positions
    base.write(step_base);
    shoulder.write(map(step_shoulder, 0, 180, 40, 165));  //mapped for limiting correctly the range to the phisical world (non spaccarsi spingendo il servo dove non può andare)
    //map è necessario perchè non è possibile limitare il range tramite i timing di servo.attach 
  }
}


bool checksumValidity(char msg) {
  bool evenParity = 0;
  bool oddParity = 0;
  for (int b = 0; b < 8; b++) {
    char bit = (msg >> b) & 1;  //get bit at place b
    if (b % 2 == 0) {
      evenParity ^= bit;  // invert if bit = 1 (even bits)
    } else {
      oddParity ^= bit;  // same but odd bits
    }
  }
  return !(evenParity || oddParity);  // msg valid if both parities are at 0
}