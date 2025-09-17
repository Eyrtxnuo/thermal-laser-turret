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
int target_base = DEFAULT_HORIZONTAL;
int step_shoulder = DEFAULT_VERTICAL;
int target_shoulder = DEFAULT_VERTICAL;

int lastError = -100;

#define IN_STEPS 20                      // steps for the position interpolation. (servo updates every 20ms, the value is updated every 3ms, usefull? no)
#define MSG_DELAY 128                     // estimated delay between messages (measured with tests, pretty similar to 8FPS or 125ms (16Hz are 8FPS).
#define TICK_TIME ((int)(((MSG_DELAY*1000L) / IN_STEPS)))  // cycle delay in microseconds, the instructions execution time is meaningless in the delay (~196us exec time)

int curr_step = 0;
int step_size_hor = 0;
int step_size_ver = 0;

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  base.attach(11);                  // max and min to set the range of the servo
  shoulder.attach(10, 1500, 2000);  // i think these are outside the acceptable range and default are used.

  base.write(step_base);  // Set initial position to default
  shoulder.write(step_shoulder);

  Serial.begin(BAUDRATE);  // Start serial communication
  while (!Serial)
    ;  // Wait for serial port to connect
}

static unsigned long lastIL = 0;
void loop() {
  if(lastError+500 < millis() || lastError > millis()){
    digitalWrite(LED_BUILTIN, LOW);
    lastError = -100;
  }


  if (Serial.available() > 0) {
    char c;
    c = Serial.read();
    if (!checksumValidity(c)) {
      digitalWrite(LED_BUILTIN, HIGH);
      lastError = millis();
      Serial.println("Checksum fail!");
      while (Serial.available()) Serial.read();  //flush on error (avoid messages sent in unstable state)
      return;
    }
    curr_step = 0;  // nuova interpolazione quando c'è un nuovo messaggio.
    step_size_hor = 0;
    step_size_ver = 0;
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
        target_base = DEFAULT_HORIZONTAL;  //reset to default
        break;
      default:
        int norm = hor;
        if (norm > 3) norm=-norm+3;            //da 1,2,3,4,5,6 a 1,2,3,-1,-2,-3
        target_base += norm * HOR_SPEED;   //aggiungi valore (da posizione corrente, non target)
    }
    switch (ver) {  // 0 and 7 are reserved
      case 0:
        break;
      case 7:
        target_shoulder = DEFAULT_VERTICAL;  //reset to default
        break;
      default:
        int norm = ver;
        if (norm > 3) norm=-norm+3;            //da 1,2,3,4,5,6 a 1,2,3,-1,-2,-3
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
    ///////////////////////////////////
  }
  ////////INTERPOLATION/////////////////
  if(lastIL + TICK_TIME < micros()){
    lastIL = micros();
    // quando ricevo un nuovo messaggio, ricalcolo gli step size, sempre partendo dalla posizione attuale, non da quella target precedente. {magari rallenta la mira?}
    if (curr_step == 0) {  // se curr_step è 0, significa nuovo messaggio, ricalcolo gli step size
      int hor_offset = target_base - step_base;
      step_size_hor = hor_offset / IN_STEPS;

      int ver_offset = target_shoulder - step_shoulder;
      step_size_ver = ver_offset / IN_STEPS;
    }
    if (curr_step < IN_STEPS) {  // eseguo movimento parziale
      step_base = step_base + step_size_hor;
      step_shoulder = step_shoulder + step_size_ver;
      curr_step++;
    } else {
      step_base = target_base;
      step_shoulder = target_shoulder;
    }
    ////////////////////////////////////
    // imposta posizioni ai servo
    base.write(map(step_base, 0, 180, 0, 110));
    shoulder.write(map(step_shoulder, 0, 180, 40, 165));  //mapped for limiting correctly the range to the phisical world (non spaccarsi spingendo il servo dove non può andare)
    //map() è necessario perchè non è possibile limitare il range tramite i timing di servo.attach
    //delayMicroseconds(TICK_TIME);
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