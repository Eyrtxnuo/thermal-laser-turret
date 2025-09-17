#include <Servo.h>

#define BAUDRATE 9600
#define DEFAULT_HORIZONTAL 90
#define DEFAULT_VERTICAL 90

#define VER_SPEED 6  // size of steps
#define HOR_SPEED 4  // size of steps

bool checksumValidity(char);

Servo base;
Servo shoulder;

int step_base = DEFAULT_HORIZONTAL;
int target_base = step_base;
int last_target_base = target_base;
int step_shoulder = DEFAULT_VERTICAL;
int target_shoulder = step_shoulder;
int last_target_shoulder = target_shoulder;

unsigned long lastMsg = 0;


#define MSG_DELAY 128
#define SERVO_UPDATE_DELAY 20
unsigned long lastLoop = 0;

void setup() {

  base.attach(11);                  // max and min to set the range of the servo
  shoulder.attach(10, 1500, 2000);  // i think these are outside the acceptable range and default are used.

  base.write(step_base);  // Set initial position to default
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
    int hor = (c)&7;         // get last 3 bits as number
    int ver = (c >> 3) & 7;  // get bits 3 to 5 as number
    switch (hor) {           // 0 and 7 are reserved
      case 0:
        break;
      case 7:
        last_target_base = DEFAULT_HORIZONTAL;
        target_base = DEFAULT_HORIZONTAL;  //reset to default
        break;
      default:
        int norm = hor;
        if (norm > 3) norm=-norm+3;            //da 1,2,3,4,5,6 a 1,2,3,-1,-2,-3
        last_target_base = target_base;
        target_base += norm * HOR_SPEED;   //aggiungi valore (da posizione corrente, non target)
    }
    switch (ver) {  // 0 and 7 are reserved
      case 0:
        break;
      case 7:
        last_target_shoulder = DEFAULT_VERTICAL;
        target_shoulder = DEFAULT_VERTICAL;  //reset to default
        break;
      default:
        int norm = ver;
        if (norm > 3) norm=-norm+3;            //da 1,2,3,4,5,6 a 1,2,3,-1,-2,-3
        last_target_shoulder = target_shoulder;
        target_shoulder -= norm * VER_SPEED;   // invertito asse Y.
    }

    ////////VALUE CLAMPING////////////
    if (target_base > 180) {
      target_base = 180;
    } else if (target_base < 0) {
      target_base = 0;
    }
    if (target_shoulder > 180) {
      target_shoulder = 180;
    } else if (target_shoulder < 0) {
      target_shoulder = 0;
    }
    lastMsg = millis();
    ///////////////////////////////////
 
    ////Set the positions
  //  base.write(map(step_base, 0, 180, 0, 110));
  //  shoulder.write(map(step_shoulder, 0, 180, 40, 165));  //mapped for limiting correctly the range to the phisical world (non spaccarsi spingendo il servo dove non può andare)
    //map è necessario perchè non è possibile limitare il range tramite i timing di servo.attach 
  }

  unsigned long currentMillis = millis();
  if (currentMillis - lastLoop >= SERVO_UPDATE_DELAY) { // ogni 20ms aggiorna la posizione del servo
    lastLoop = currentMillis;
    float percent = (float)(currentMillis - lastMsg) / SERVO_UPDATE_DELAY; // percentuale di tempo passato stimato per il prossimo messaggio
    if (percent > 1) percent = 1;  //evita overshoot
    step_base = last_target_base + (target_base - last_target_base) * percent; // movimento parziale
    step_shoulder = last_target_shoulder + (target_shoulder - last_target_shoulder) * percent; 

    base.write(map(step_base, 0, 180, 0, 110));
    shoulder.write(map(step_shoulder, 0, 180, 40, 165));  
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