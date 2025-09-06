Il codice del progetto é diviso in 3 sezioni:
    - arduino_base
    - esp_joined
    - ElegantOTA_modded

## arduino_base 
È lo sketch dell'arduino, che gestisce i servomotori.
Alla ricezione di caratteri sulla seriale, ne verifica il checksum, scompone il messaggio, e aggiorna la posizione da raggiungere.
Inoltre, stimando un delay tra i messaggi di 128ms, rallenta la rotazione per cercare di completarla intorno alla ricezione del prossimo payload.


## esp_joined
Sketch dell'esp che gestisce termocamera, buzzer, e laser.
Tramite direttive condizionali per il preprocessore il codice è valido sia per ESP32-S3 Zero che per ESP32-C3 Super Mini (C3 è limitato).
Vengono sfruttate le funzionalità di FreeRTOS per avere più task in esecuzione in contemporanea:
 - void loop(): 
 - effetti buzzer*:
 - ElegantOTA loop:
