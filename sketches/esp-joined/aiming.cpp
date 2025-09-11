#include "aiming.h"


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


void calcFixedFrame(float* frame, short* converted){ // calcola la conversione in fixed point 7 bit frazionali, offset -19457, e sovrascrive l'array converted, non tocca frame.
  for (int i = 0; i < IMG_W * IMG_H; i++) {
      converted[i] = (short)((frame[i] * 128) - 19457);  //save a fixed point. 7 bit representing fractional,offset - 19457 to make the range -104 to 408 (-103.992188 to 408.00000)
  }
}

void calcMapFrame(float* frame, byte* map, float treshold){
  
    for (int i = 0; i < IMG_W * IMG_H; i++) {
      mapImg[i+2] = (frame[i]>treshold)?1:0; // 0 = background, 1 = foreground
    }
    tempP max = getMaxPoint(frame);//target
    if(max.temp>treshold){ // sovrascrivi il target nell'immagine mappata
      mapImg[max.y*IMG_W + max.x] = 2; //target
    }else{
      mapImg[max.y*IMG_W + max.x] = 3; //target background
    }
    *((short*)&mapImg[0]) = (short)((treshold * 128) - 19457);  //salva il treshold nel formato numerico di /dimage, nelle posizioni 0 e 1 dell'array (trasforma il puntatore ad array di byte in puntatore a short per scrivere in cella 0 che nell'array di byte sono le celle 1 e 2)
    
}




float frameTreshold(float* frame) {
  static float w_mediana[IMG_W * IMG_H];  // spazio memoria di lavoro per la mediana, (non usare la mediana in più thread, o cambiare e usare malloc/free)
  memcpy(w_mediana, frame, sizeof(float) * IMG_W * IMG_H); //copia in area di lavoro, il calcolo fa un riordinamento parziale.
  return kthSmallest(w_mediana, 0, (IMG_W * IMG_H) -1, ((IMG_W * IMG_H) * 0.7) + 1); // calcola la mediana (k-esimo elemento più piccolo, k = 70% dell'array)
}



/////// QuickSelect code //////////////////////
void swap(float* a, float* b) {
    float temp = *a;
    *a = *b;
    *b = temp;
}

// Partitions the array into three parts:
// < pivot, == pivot, > pivot
void threeWayPartition(float arr[], int l, int r, int& equal_start, int& equal_end) {
    if (l > r) return;
    int pivot_index = r;
    float pivot = arr[pivot_index];
    int i = l - 1; // All elements before i are less than pivot
    int k = l;     // All elements before k are equal to pivot
    int j = r;     // All elements after j are greater than pivot
    while (k < j) {
        if (arr[k] < pivot) {
            i++;
            swap(&arr[i], &arr[k]);
            k++;
        } else if (arr[k] == pivot) {
            k++;
        } else { // arr[k] > pivot
            j--;
            swap(&arr[k], &arr[j]);
        }
    }
    swap(&arr[k], &arr[r]);
    equal_start = i + 1;
    equal_end = k;
}

float kthSmallest(float arr[], int l, int r, int k) {
    // If k is not valid, return a sentinel value
    if (k < 1 || k > r - l + 1) {
        return -1.0; 
    }
    int equal_start, equal_end;
    // Partition the array around a pivot
    threeWayPartition(arr, l, r, equal_start, equal_end);
    // Check which partition k-th element is in
    if (k - 1 >= equal_start - l && k - 1 <= equal_end - l) {
        return arr[equal_start];
    }
    // If k is in the "less than" partition
    else if (k - 1 < equal_start - l) {
        return kthSmallest(arr, l, equal_start - 1, k);
    }
    // If k is in the "greater than" partition
    else {
        return kthSmallest(arr, equal_end + 1, r, k - (equal_end - l + 1));
    }
}

