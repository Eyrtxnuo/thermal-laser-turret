# Thermal laser turret

## Obiettivo
Costruire un macchinario in grado di rilevare impronte termiche nella sua visuale, mirare un puntatore laser verso l'oggetto caldo, e simulare dei colpi con lampeggiamenti del laser ed effetti audio da un buzzer.

## Scelta componenti

### Controllori
- esp32: necessaria una scheda con buone performance di esecuzione per la gestione di una videocamera termica e lo studio dell'immagine, utile anche il supporto al WiFi per il debug senza seriale collegata e un'eventuale controllo remoto. (Utilizzata ora: ESP32-S3 Zero)
- Arduino Uno: ho deciso di utilizzare una seconda scheda, solo per il controllo dei motori servo perchè i gpio nativi a 5V dell'arduino combaciano con la tensione di alimentazione dei servo. (anche perchè la scheda scelta inizialmente, la ESP32-C3 aveva mancanza di gpio e incorreva in rallentamenti).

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

### Componenti principali
- Sensore termico: MLX90640, sensore termico 32x24, FOV 110x75 deg. 
Scelto perchè bilanciato in risoluzione/prezzo.
- Puntatore laser: KY-008, molto economico e integra un sistema di alimentazione e controllo divisi (pin: 5V,GND,Segnale). Abbastanza potente per essere visibile di giorno, ma non pericoloso.
- Motori: Servo 5V MG995: classici servo con buona potenza, 5V.

### Altre scelte
- La comunicazione tra esp32 e Arduino avviene attraverso un Logic Level Translator perchè le board hanno tensioni di funzionamento diverse.
- La comunicazione avviene tramite UART (Seriale) a 9600 baud, su arduino tramite i pin 0 e 1, su esp tramite Serial1 (software serial, RX: GPIO 4, TX: GPIO 7). Su ESP la serial default è mantenuta per utilizzo di debug.
- Il buzzer scelto è di tipo passivo, necessario per poter riprodurre diverse frequenze per gli effetti audio.
- Il buzzer per gli effetti audio viene gestito tramite transistor 2n2222 per permettere un volume più alto che quello ottenibile dai GPIO (che richiedono una resistenza più alta per limitare i mA).
- Per semplificare la struttura per la mira, mi sto basando su un kit arduino per braccio robotico, smontato e ricostruito per essere usato come torretta.
- Per abbassare la temperatura del chip ho deciso di applicare un mini heatsink all'ESP32, e montare una ventola di 25mm nella struttura.
- L'elettronica è divisa in 3 schede:
   - Scheda con ESP, Buzzer e Logic Level Translator nel corpo della torretta
   - Arduino con shield per controllare i servo sopra l'altra scheda
   - Scheda con puntatore laser e telecamera sulla struttura di mira.
- Le schede sono collegate:
   - Arduino --> ESP: 3 cavetti: GND, 5V, UART(solo TX da Arduino è collegato).
   - ESP --> Board mira: collegamento tramite connettore RJ45 e cavo ethernet(usato come 8 cavi, non protocollo ethernet).
     <details><summary>Collegamenti pin RJ45 </summary>
        <ul> 1: <b>GND</b> </ul>
        <ul> 2: <b>5V</b> </ul>
        <ul> 3: <b>3V3</b> </ul>
        <ul> 4: <b>GPIO3</b> (shiftato a 5V) per controllo laser </ul>
        <ul> 5: non collegato </ul>
        <ul> 6: non collegato </ul>
        <ul> 7: <b>GPIO9</b>: pin SCL (collegato in pullUp a 3V3 con 5.1KOhm)
        <ul> 8: <b>GPIO6</b>: pin SDA (collegato in pullUp a 3V3 con 5.1KOhm) </ul>
</details>

 <details><summary>Schema dei collegamenti elettrici</summary>

 I numeri dei GPIO dovrebbero essere finali, essendo stampati su PCB  (possono ancora avvenire modifiche manuali).
 ![schema connessioni](images/connections.png)
</details>


## Comunicazione tra schede

La comunicazione si basa sull'invio da parte dell'esp32 di "pacchetti" formati da un singolo byte, l'Arduino tratterà ogni byte ricevuto come un messaggio.
Il movimento è definito come offset dalla posizione corrente.

Il formato del messaggio è:

bits: 0 1 2 3 4 5 6 7 

- bit 0 e 1: usati per checksum   (bit 0 per checksum bit pari, bit 1 per checksum bit dispari)
- bit 2,3,4: movimento verticale 
- bit 5,6,7: movimento orizzontale

Il movimento (3 bit) è definito come segue:
- 000: no movimento
- 111: reset a posizione iniziale
- 001-011: movimento "positivo" di 1-3 posizioni
- 100-110: movimento "negativo" di 1-3 posizioni

Arduino non invia mai messaggi.

Esempi: 
- messaggio 00 000 000: non fa nulla
- messaggio 11 111 111: resetta a default la mira (home)
- messaggio 10 001 101: movimento +1 verticale (in alto), -2 orizzontale (sinistra)

Il checksum è necessario per limitare messaggi casuali inviati dall'esp durante l'avvio.

## Algoritmo di mira

La mira si basa sul rilevamento dell'area più calda dell'immagine, e inviare la direzione di movimento dal centro alla scheda arduino.

il rilevamento del bersaglio è calcolato su una versione sfocata dell'immagine, per rimuovere outliers.

L'immagine è sfocata tramite l'applicazione di un filtro con matrice di convoluzione 5x5, e viene poi cercato il pixel con il valore più alto.