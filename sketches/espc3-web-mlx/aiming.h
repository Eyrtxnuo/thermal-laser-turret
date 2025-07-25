/**
  Struct e funzioni per l'elaborazione dell'immagine e la mira.
*/

// struct che identifica un pixel dell'immagine (coordinate e temperatura)
typedef struct tempP {
  int temp;
  int x,y;
} tempP;

// struct per rappresentare l'offset di movimento (da -3 a 3, non nel formato del messaggio)
typedef struct movement {
  int hor, ver;
} movement;


/** ottenere il punto più caldo della immagine (tempP) */
tempP _getMaxPoint(float* frame, int width, int length){
  tempP max = {
    INT_MIN, -1, -1
  };

  for (int i = 0; i < length; i++) {
    for (int j = 0; j < width; j++) {
      if(frame[i * width + j] > max.temp){
        max.temp = frame[i * width + j];
        max.x = j;
        max.y = i;
      }
    }
  }
  return max;
}

// ottenere il punto più caldo della immagine (tempP) {utilizza dimensioni di default}
inline  tempP getMaxPoint(float* frame){
  return _getMaxPoint(frame, 32, 24);
}

// funzione map, utilizza operazioni a virgola mobile per ottenere un range uniforme utilizzando round. (con map(...) si ottiene un comportamento di floor)
inline int _mymap(double s, double a1,double a2,double b1,double b2) {
  return round((b1 + (s-a1)*(b2-b1)/(a2-a1)));
}

/* mappa le coordinate dei pixel in -3 a 3*/
movement calcOffsets(tempP max){
    movement m;
    m.hor = _mymap(max.x, 0, 31, -3, 3);
    m.ver = _mymap(max.y, 0, 23, -3, 3);
    return m;
}

/* dallo struct movement al formato del messaggio (senza checksum)*/
char offsetToMsg(movement m){
  char c = 0;
  if(m.hor < 0){
    m.hor = 3-m.hor;// mappatura dei negativi 
  }
  if(m.ver < 0){
    m.ver = 3-m.ver; //anche qui
  }
  c |= (m.hor & 7); // trasponi primi 3 bit da hor a c.  7 -> 00000111 
  c |= ((m.ver<<3) & 56); //  primi 3 bit da hor in 6°,5°,4° bit in c.
  return c; //c: 00xxxyyy;  checksum calcolato all'invio.
}