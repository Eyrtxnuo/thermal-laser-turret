/**
  Struct e funzioni per l'elaborazione dell'immagine e la mira.
*/

// struct che identifica un pixel dell'immagine (coordinate e temperatura)
typedef struct tempP {
  int temp;
  int x, y;
} tempP;

// struct per rappresentare l'offset di movimento (da -3 a 3, non nel formato del messaggio)
typedef struct movement {
  int hor, ver;
} movement;


/** ottenere il punto più caldo della immagine (tempP) */
tempP getMaxPoint(float* frame) {
  tempP max = {
    INT_MIN, -1, -1
  };

  for (int i = 0; i < IMG_H; i++) {
    for (int j = 0; j < IMG_W; j++) {
      if (frame[i * IMG_W + j] > max.temp) {
        max.temp = frame[i * IMG_W + j];
        max.x = j;
        max.y = i;
      }
    }
  }
  return max;
}

// funzione map, utilizza operazioni a virgola mobile per ottenere un range uniforme utilizzando round. (con map(...) si ottiene un comportamento di floor)
inline int _mymap(double s, double a1, double a2, double b1, double b2) {
  return round((b1 + (s - a1) * (b2 - b1) / (a2 - a1)));
}

/* mappa le coordinate dei pixel in -3 a 3*/
movement calcOffsets(tempP max) {
  movement m;
  m.hor = _mymap(max.x, 0, IMG_W - 1, -3, 3);
  m.ver = _mymap(max.y, IMG_H - 1, 0, -3, 3);  // invertito perchè righe in alto (y bassi) devono alzare la mira (output positivi).
  return m;
}

/* dallo struct movement al formato del messaggio (senza checksum)*/
char offsetToMsg(movement m) {
  char c = 0;
  if (m.hor < 0) {
    m.hor = 3 - m.hor;  // mappatura dei negativi
  }
  if (m.ver < 0) {
    m.ver = 3 - m.ver;  //anche qui
  }
  c |= (m.hor & 7);          // trasponi primi 3 bit da hor a c.  7 -> 00000111
  c |= ((m.ver << 3) & 56);  //  primi 3 bit da hor in 6°,5°,4° bit in c.
  return c;                  //c: 00xxxyyy;  checksum calcolato all'invio.
}

#define KER_W 5
#define KER_H 5
inline int kerTot(const float kernel[KER_W][KER_H], int w, int h, int sx, int sy) {
  float a = 0;
  for (int x = sx; x < w; x++) {
    for (int y = sy; y < h; y++) {
      a += kernel[x][y];
    }
  }
  return a;
}

void applyBlur(float* frame, float* blurred) {
  const float kernel[KER_W][KER_H] = {
    { 2.0f, 2.0f, 2.0f, 2.0f, 2.0f },
    { 2.0f, 3.0f, 3.0f, 3.0f, 2.0f },
    { 2.0f, 3.0f, 3.0f, 3.0f, 2.0f },
    { 2.0f, 3.0f, 3.0f, 3.0f, 2.0f },
    { 2.0f, 2.0f, 2.0f, 2.0f, 2.0f },
  };
  //float tot = kerTot(kernel, KER_W, KER_H, 0, 0);
  for (int i = 0; i < IMG_H; i++) {
    for (int j = 0; j < IMG_W; j++) {
      int hOffs = floor(KER_W / 2.0f);  // offset per centrare il kernel sul pixel
      int vOffs = floor(KER_H / 2.0f);  // kernel con dimensioni pari saranno disallineati verso l'alto/sinistra.
      float sum = 0;
      
      int kervst = max(0, -(i-vOffs)); // calcola se c'è da skippare qualche parte del kernel (ai lati)
      int kerven = min(KER_H, KER_H + (IMG_H - (i+(KER_H-vOffs))))-1; // verticalmente e orizzontalmente

      int kerhst = max(0, -(j-hOffs)); // prima trova l'inizio
      int kerhen = min(KER_W, KER_W + (IMG_W - (j+(KER_W-hOffs))))-1; // e poi la fine

      float tot = kerTot(kernel, kerhen+1, kerven+1, kerhst, kervst); // somma del rettangolo tra gli end e start (peso del pezzo del kernel effettivamente usato)

      for (int ki = kervst; ki <= kerven; ki++) {
        for (int kj = kerhst; kj <= kerhen; kj++) {
          sum += frame[(i+ki-vOffs)*IMG_W + (j+kj-hOffs)] * kernel[ki][kj];
        }
      }
      
      // Serial.println("Khst: " +String(kerhst) + " Khen: " +String(kerhen) + " Kvst: " +String(kervst) + " Kven: " +String(kerven));
      // Serial.println("Sum: " +String(sum) + "; tot: " + String(tot));
      // delay(1000);
      blurred[i * IMG_W + j] = sum / tot; //normalizza in base al kernel 
    }
  }

}