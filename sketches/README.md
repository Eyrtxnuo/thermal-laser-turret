# Divisione del codice

Il codice del progetto é diviso in 3 sezioni principali:
    - arduino_base
    - esp_joined
    - ElegantOTA_modded

### arduino_base 
È lo sketch dell'arduino, che gestisce i servomotori.
Alla ricezione di caratteri sulla seriale, ne verifica il checksum, scompone il messaggio, e aggiorna la posizione da raggiungere.
Inoltre, stimando un delay tra i messaggi di 128ms, rallenta la rotazione per cercare di completarla intorno alla ricezione del prossimo payload.


### esp_joined
Sketch dell'esp che gestisce termocamera, buzzer, e laser.
Tramite direttive condizionali per il preprocessore il codice è valido sia per ESP32-S3 Zero che per ESP32-C3 Super Mini (C3 è limitato).
Vengono sfruttate le funzionalità di FreeRTOS per avere più task in esecuzione in contemporanea:
 - void loop(): il loop default è usato per la lettura dei frame dalla termocamera e l'elaborazione dell'immagine per la mira (e per avviare i task del buzzer).
 - effetti buzzer*: il task viene avviato dal loop ogni volta che serve un effetto di sparo (solo se non sta già andando) e termina quando l'effetto finisce
 - WebServer: il server http ESPAsyncWebServer attiva un task per gestire le richieste senza dover aspettare i delay della termocamera e non interferire con i timing del loop.
 - ElegantOTA loop: un task aggiuntivo è necessario per il loop di ElegantOTA: l'interfaccia web è integrata nel server web, ma il sistema di reboot richiede un polling per capire se è necessario riavviare. Il task viene eseguito una volta al secondo con bassa priorità.

La configurazione del wifi (STA, AP e ESPNOW) è configurabile tramite creazione del file environment.h, un esesmpio del file è environment.h.example.

### ElegantOTA_modded
Un'implementazione modificata del progetto open source [ElegantOTA](https://github.com/ayushsharma82/ElegantOTA)(v3.1.7).
Usato per l'update dello script senza dover smontare il corpo della torretta. (non è possibile l'aggiornamento tramite usb perchè l'alimentazione tornerebbe nell'arduino, alimentando anche i servo e mandando in brownout la scheda per il sovraccarico della porta usb)
Le modifiche sono aggiornamenti visivi, e l'aggiunta di un tasto di reboot.
La cartella è una libreria per ArduinoIDE necessaria per la compilazione dello sketch esp_joined.


### [+] Telecomando
In aggiunta c'è anche il codice per un telecomando wireless ESP-NOW nella cartella telecomando/
Il telecomando è formato da ESP32 c3 e da un joystick 5D.
All'avvio il telecomando disattiva la automira della torretta.
Il telecomando puo: muovere la torretta, sparare, riattivare/disattivare la automira.