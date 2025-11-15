# Thermal laser turret

[[https://gitlab.di.unimi.it/mattia.bossi/thermal-laser-turret/-/raw/main/images/turret.jpg]]



## Obiettivo
Costruire un macchinario in grado di rilevare impronte termiche nella sua visuale, mirare con un puntatore laser l'oggetto caldo, e simulare dei colpi con lampeggiamenti del laser ed effetti audio da un buzzer.



## Scelta componenti

### Controllori
- esp32: necessaria una scheda con buone performance di esecuzione per la gestione di una videocamera termica e lo studio dell'immagine, utile anche il supporto al WiFi per il debug senza seriale collegata e un'eventuale controllo remoto. (Utilizzata ora: ESP32-S3 Zero)
- Arduino Uno: ho deciso di utilizzare una seconda scheda, solo per il controllo dei motori servo perchè i gpio nativi a 5V dell'arduino combaciano con la tensione di alimentazione dei servo. (anche perchè la scheda scelta inizialmente, la ESP32-C3 aveva mancanza di gpio [affidabili](https://www.espboards.dev/esp32/esp32-c3-super-mini/#board-pinout)).

 <details><summary>Info aggiuntive Boards</summary>
Esp32: la board su cui sto lavorando è la ESP32-S3 Zero, l'unica scheda senza problemi, e con abbastanza potenza per gestire tutti i task.  

Board testate: 
- Esp32-WROOM32: comunicazione con Arduino funzionante, server web ok, la scheda ha smesso di funzionare e non ho un sostituto.
- Esp32-S3 full size: non rileva il sensore termico su I2C, dopo vari tentativi sono passato a ESP32-C3
- ESP32-C3 SuperMini: comunicazione Arduino, server web, I2C sensore, puntatore laser e buzzer tutti funzionanti, ma la mancanza di un secondo core non permette di generare effetti del buzzer con continui cambi della frequenza senza rallentamenti (ho anche rilevato problemi di booting della scheda con la telecamera collegata).
- ESP32-S3 Zero: funziona esattamente come l'ESP-C3 usando gli stessi GPIO e con minime modifiche al codice, e non ha i problemi di boot.

Arduino:
Arduino Uno R3 + [Shield Arduino controllo Servo RC](https://futuranet.it/prodotto/shield-arduino-controllo-servo-rc/).
</details>


## Algoritmo di mira

La mira si basa sul rilevamento dell'area più calda dell'immagine, e inviare la direzione di movimento dal centro alla scheda arduino.

il rilevamento del bersaglio è calcolato su una versione sfocata dell'immagine, per rimuovere outliers.

L'immagine è sfocata tramite l'applicazione di un filtro con matrice di convoluzione 5x5, e viene poi cercato il pixel con il valore più alto.