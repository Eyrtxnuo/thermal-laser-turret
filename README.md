# Thermal laser turret

## Obiettivo
Costruire un macchinario in grado di rilevare impronte termiche nella sua visuale, mirare un puntatore laser verso l'oggetto caldo, e simulare dei colpi con accensioni del laser ed effetti audio da un buzzer.

## Scelta componenti

### Controllori
- esp32: necessaria una scheda con buone performance di esecuzione per la gestione di una videocamera termica e lo studio dell'immagine, utile anche il supporto al WiFi per il debug senza seriale collegata e un'eventuale controllo remoto. (Utilizzata ora: ESP32-C3 SuperMini)
- Arduino Uno: ho deciso di utilizzare una seconda scheda, solo per il controllo dei motori servo perchè i gpio nativi a 5V dell'arduino combaciano con la tensione di alimentazione dei servo. (nel caso della scheda ESP32-C3 anche per mancanza di gpio ed evitare rallentamenti).

 <details><summary>Info aggiuntive Boards</summary>
Esp32: la board su cui sto lavorando è la ESP32-C3 SuperMini, l'unica scheda che non mi ha dato problemi con nessun componente del progetto.  

Board testate: 
- Esp32-WROOM32: comunicazione con Arduino funzionante, server web ok, la scheda ha smesso di funzionare e non ho un sostituto.
- Esp32-S3: non rileva il sensore termico su I2C, dopo vari tentativi sono passato a ESP32-C3
- ESP32-C3 SuperMini: comunicazione Arduino, server web, I2C sensore, puntatore laser e buzzer tutti funzionanti.

Arduino:
Arduino Uno R3 + [Shield Arduino controllo Servo RC](https://futuranet.it/prodotto/shield-arduino-controllo-servo-rc/).
</details>

### Componenti principali
- Sensore termico: MLX90640, sensore termico 32x24, FOV 110x75 deg. 
Scelto perchè bilanciato in risoluzione/prezzo.
- Puntatore laser: KY-008, molto economico e integra un sistema di alimentazione e controllo divisi (pin: 5V,GND,Segnale). Abbastanza potente per essere visibile di giorno, ma non pericoloso.
- Motori: Servo 5V MG995: classici servo con buona potenza.


