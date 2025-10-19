#pragma once
/**
  Struct e funzioni per l'elaborazione dell'immagine e la mira.
*/
#include <Arduino.h>

#define IMG_W 32
#define IMG_H 24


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
tempP getMaxPoint(float* frame);

// funzione map, utilizza operazioni a virgola mobile per ottenere un range uniforme utilizzando round. (con map(...) si ottiene un comportamento di floor)
inline int _mymap(double s, double a1, double a2, double b1, double b2);

/* mappa le coordinate dei pixel in -3 a 3*/
movement calcOffsets(tempP max);

/* dallo struct movement al formato del messaggio (senza checksum)*/
char offsetToMsg(movement m);

#define KER_W 5
#define KER_H 5
const float kernel[KER_W][KER_H] = {
    { 2.0f, 2.0f, 2.0f, 2.0f, 2.0f },
    { 2.0f, 3.0f, 3.0f, 3.0f, 2.0f },
    { 2.0f, 3.0f, 3.0f, 3.0f, 2.0f },
    { 2.0f, 3.0f, 3.0f, 3.0f, 2.0f },
    { 2.0f, 2.0f, 2.0f, 2.0f, 2.0f },
  };

inline int kerTot(const float kernel[KER_W][KER_H], int w, int h, int sx, int sy);
void applyBlur(float* frame, float* blurred);

void calcFixedFrame(float* frame, short* compressed); 
void calcMapFrame(float* frame, byte* map, float treshold); 


float frameTreshold(float* frame);


/////// QuickSelect code //////////////////////
void swap(float* a, float* b);

void threeWayPartition(float arr[], int l, int r, int& equal_start, int& equal_end);

float kthSmallest(float arr[], int l, int r, int k);
