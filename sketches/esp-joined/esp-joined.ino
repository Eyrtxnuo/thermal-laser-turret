#include <Arduino.h>

#if defined(USB_PID) && (USB_PID == 0x822B) 
#pragma message "Compiling for ESP32-S3-Zero"
#define ESPS3
#else
#pragma message "Compiling for ESP32-C3-Supermini (default)"
#define ESPC3
#define LED_BUILTIN 8
#endif

#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_MLX90640.h>
#include <ESPAsyncWebServer.h>
#include <ElegantOTA.h>

#define RXD2 4 //non in uso
#define TXD2 7
#define BUZZER_PIN 2
#define LASER_PIN 3
#define SDA 6
#define SCL 9


#include "environment.h"
#include "webpage.h"
#include "aiming.h"
#include "wlsetup.h"
#include "logger.h"
#ifdef ESPS3  // solo ESP32-S3 ha il neopixel
#include "neopixel.h"
#endif

Adafruit_MLX90640 mlx;
float frame[IMG_W * IMG_H];
float blurred[IMG_W * IMG_H];
#define FIXED_TRESHOLD_OFFSET 2  // gradi sopra il treshold per considerare un pixel come potenziale target



AsyncWebServer server(80);  //esattamente come il normale <WebServer.h> ma non ha bisogno di server.handleClient(); nel loop
static AsyncWebSocketMessageHandler wsHandler;
static AsyncWebSocket ws("/ws", wsHandler.eventHandler()); // registrazione socket a ws://[esp ip]/ws
const uint8_t wsMsgHeader[] = {0x7f};  // header fisso per tutti i messaggi websocket
const uint8_t wsMsgTypeFrame = 0x01; // identificatore per i messaggi di tipo frame
const uint8_t wsMsgTypeTelemetry = 0x02; // identificatore per i messaggi di tipo telemetry
const uint8_t wsMsgTypeLog = 0x03; // identificatore per i messaggi di tipo telemetry

static uint8_t wsFrameHeader[sizeof(wsMsgHeader) + sizeof(wsMsgTypeFrame)]; // gli header per i tipi di messaggio sono calcolati a setup (header fisso (byte) + tipo messaggio (byte))
static uint8_t wsTelemetryHeader[sizeof(wsMsgHeader) + sizeof(wsMsgTypeTelemetry)];
static uint8_t wsLogHeader[sizeof(wsMsgHeader) + sizeof(wsMsgTypeLog)];

#define WS_FRAME_HEADER_SIZE (sizeof(wsFrameHeader))
#define WS_FRAME_HEADER_SHORTS (WS_FRAME_HEADER_SIZE + sizeof(short) - 1) / sizeof(short) // calocolo il numero di short necessari per contenere l'header (allineato a short)


volatile bool autoaim = true; // se true, l'autoaim è attivo
volatile bool firing = false; // se true, spara.
volatile unsigned short enumeratedFiring = 0; // fa ancora n spari, se 0 verifica firing.
volatile bool sendMap = false; // se true invia mimage, altrimenti dimage

float background_treshold; //treshold calcolato di 70° percentile dei pixel (media temporale dei percentili dei frame).


char applyChecksum(char msg) {
  //Checksum: i primi 2 bit (most valuable) sono da impostare per assicurare la parità pari e dispari dei restanti 6 bit.
  bool evenParity = 0;
  bool oddParity = 0;
  for (int b = 0; b < 6; b++) {  // considero solo i primi 6 bit, non quelli che devo compilare
    char bit = (msg >> b) & 1;   //ottengo il bit in posizione b
    if (b % 2 == 0) {
      evenParity ^= bit;  // inversione se il bit è 1.
    } else {
      oddParity ^= bit;  // inversione se il bit è 1.
    }
  }
  msg |= 64 * evenParity;  //bit 2^6 imposto come calcolata la parità pari
  msg |= 128 * oddParity;  //bit 2^7 imposto come calcolata la parità dispari
  return msg;
}

void sendCmdAim(char msg) {
  if(msg == 0) return; // messaggio nullo, non inviare.
  Serial1.flush();
  Serial1.print(applyChecksum(msg)); // invio il comando con checksum sulla seriale1 (ad Arduino)
}

String telemetryString(){ // formato: temp;wifiStatus;aimStatus;heapUsed;resetReason;maxContiguousHeap
  return String(temperatureRead()) + ";" + ((WiFi.RSSI() == 0) ? "AP" : String(WiFi.RSSI()) + " dBm") + ";" + (autoaim ? "ON" : "OFF") + ";" + String(esp_get_free_heap_size()) + ";" + String(esp_reset_reason()) + ";" + String(heap_caps_get_largest_free_block(0)) + ";";
}

void btnHandler(int x, int y) { // handler dei bottoni web, x e y da 0 a 6, non -3 a 3 (0 = -3, 3 = 0, 6 = +3)
  if (x > 6) x = 6;
  if (x < 0) x = 0;
  x = 6 - x; //inversione asse orizzontale (0 a sinistra, 6 a destra)
  if (x == 3) {
    x = 0;
  } else if (x < 3) {
    x = 6 - x;
  }else{
    x -= 3;
  }
  if (y > 6) y = 6;
  if (y < 0) y = 0;
  y = 6 - y; //inversione asse verticale (0 in alto, 6 in basso)
  if (y == 3) {
    y = 0;
  } else if (y < 3) {
    y = 6 - y;
  }else{
    y -= 3;
  }
  /** binary format :
      0   0   y   y   y   x   x   x
    x = 3 --> 000
    x < 3 --> -1
  */
  char pkt = 00000000;
  pkt += x;
  pkt += (y << 3);

  sendCmdAim(pkt);
}

#define STEPS 25
void playRandomBlaster() {
  int startFreq = random(800, 1500);
  int endFreq = random(300, 500);
  int step = (startFreq - endFreq) / STEPS;

  for (int freq = startFreq; freq >= endFreq; freq -= step) {
    ledcWriteTone(BUZZER_PIN, freq);
    ledcWrite(BUZZER_PIN, 40);
    vTaskDelay(8 / portTICK_PERIOD_MS);  //8ms per 25 steps
  }
  ledcWriteTone(BUZZER_PIN, 0);
  //ledcWrite(BUZZER_PIN, 40);// quando è frquenza 0, ledcWrite setta a una frequenza di default.
}

void fire() {
  playRandomBlaster();
}

TaskHandle_t FireSFXHandle = NULL;
void fireTask(void *param) {
  while (true) {
    if (enumeratedFiring-->0 || firing) {
      digitalWrite(LASER_PIN, HIGH);  // laser on
      fire();
      digitalWrite(LASER_PIN, LOW);  // laser off
    }
    if(enumeratedFiring == (unsigned short)-1) enumeratedFiring = 0; // all'underflow riporta subito a zero.
    vTaskDelay(50 / portTICK_PERIOD_MS);  //controlla ogni 50ms
  }
}

void elegantOTALoop(void *param) {//task e non loop() per rendere indipendente il loop OTA dal loop principale (non gira se MLX non risponde)
  while (true) {
    ElegantOTA.loop();
    vTaskDelay(1000 / portTICK_PERIOD_MS); //~1s
  }
}

void websocketTelemetryDistribution(void *param) { // task e non loop() per rendere indipendente la trasmissione della telemetria dal loop principale (non gira se MLX non risponde)
  static char telemetryBuf[256]; //buffer statico per evitare frammentazione heap
  while (true) {// sempre attivo
    if(ws.count() > 0){ // solo se c'è almeno un client connesso
      String tel = telemetryString();
      if (tel.length() + sizeof(wsTelemetryHeader) < sizeof(telemetryBuf)) {
        memcpy(telemetryBuf, wsTelemetryHeader, sizeof(wsTelemetryHeader));
        memcpy(telemetryBuf + sizeof(wsTelemetryHeader), tel.c_str(), tel.length()); // aggiungere header e stringa al buffer. (non serve sovrascrivere il resto del buffer, binaryAll usa la lunghezza specificata)
        ws.binaryAll(telemetryBuf, sizeof(wsTelemetryHeader) + tel.length());  // manda a tutti i client connessi
      } else {
        logger(LOG_WARN, "[WS] Telemetry buffer overflow");// non dovrebbe mai succedere 256 byte sono esagerati (la stringa è +- 28 caratteri)
      }
    }
    vTaskDelay(1500 / portTICK_PERIOD_MS);  //~1500ms
  }
}

void wsMessageHandler(AsyncWebSocket *server, AsyncWebSocketClient *client, const uint8_t *data, size_t len) {
  /**Todo: gestire i messaggi in arrivo
   Da gestire: 
    - On/Off Autoaim ✅ (da testare meglio)
    - Comandi di movimento
    - scambio tipo immagine (dimage, mimage) ✅
   */
  if (len < 3) return; // messaggio troppo corto
  if (data[0] != 0x7f) return; // header non valido
  uint8_t msgType = data[1]; // tipo di messaggio: 1 = autoaim, 2 = movimento, 3 = tipo immagine
  switch (msgType) {
    case 1: // autoaim
      if (data[2] == 1) {
        autoaim = true;
        logger(LOG_INFO,"[AA] Enabled (WS)");
      } else if (data[2] == 0) {
        autoaim = false;
        logger(LOG_INFO,"[AA] Disabled (WS)");
      } //valori non validi sono ignorati
      break;
    case 2: // movimento
      // cosè?
      //btnHandler((data[2] >> 0) & 0x07, (data[2] >> 3) & 0x07); // x = bits 0-2, y = bits 3-5
      break;
    case 3: // tipo immagine
      if(data[2] == 2){
        sendMap = true;
      } else if(data[2] == 1){
        sendMap = false;
      } //valori non validi sono ignorati
      break;
    default://comandi non validi sono ignorati
      break;
  }
}

void setup() {

  pinMode(LASER_PIN, OUTPUT);
  ledcAttach(BUZZER_PIN, 2000, 8);  // Set PWM pin per il buzzer
#ifdef RGB_BUILTIN
  pinMode(RGB_BUILTIN, OUTPUT);
  setNEOColor(0, 255, 255);  //  LED azzurro
#else
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);   // LED off
#endif

  ///////////SERIAL+WIFI INIT ////////////
  Serial.begin(115200);

  bool o = false;  //variabile per il blinking del led
  unsigned long start = millis();
  while (!Serial && millis() - start < 100) {  // aspetta 0.1 sec max per la seriale (poco perché la scheda montata non è connessa al PC, è tempo perso ad ogni avvio)
    delay(50);
    o = !o;
#ifdef RGB_BUILTIN
    setNEOColor(o ? 70 : 0, o ? 0 : 0, o ? 178 : 0);  // lampeggio LED blu/off
#else
    digitalWrite(LED_BUILTIN, o ? HIGH : LOW);  // lampeggio LED
#endif

  } 
  //logger(LOG_INFO,"Begin!");


  Serial1.begin(9600, SERIAL_8N1, RXD2, TXD2);  //Seriale che comunica con Arduino (Tx connesso, Rx non connesso)
  //no attesa (non serve, e senza Rx l'attesa è infinita)

  /// Wireless SETUP /////////////
  ESPNOW_onDataReceived([](const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) {
      // gestire i dati in arrivo da espnow (TODO)
      if (len != sizeof(espnow_message)) {
        logger(LOG_WARN,"[ESP-NOW] Received data size mismatch!");
        return;
      }
        espnow_message* msg = (espnow_message*)incomingData; // Attenzione: incomingData è il buffer passato dal driver espnow, potrebbe non essere valido dopo l'uscita da questa funzione.
        String log_msg = "[ESP-NOW] Message received, type: " + String(msg->cmdType, HEX) + "; ";
        switch(msg->cmdType){
          case 1: 
            sendCmdAim(msg->movement);
            log_msg += ("Movement: " + String(msg->movement) + " \n");
            break;
          case 2: 
            log_msg += (" Start fire? : " + String(msg->fire) + " \n");
            enumeratedFiring = msg->fire;
            break;            
          case 3: 
            log_msg += ("Autoaim?: " + String(msg->autoaim) + " \n");
            autoaim = msg->autoaim;
            break;
        }
        logger(LOG_DEBUG,log_msg);
  });
  setupWireless();
  ////////////////////////////////



  ////////////WEB SERVER INIT /////////////////

  // static routes
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", html);  //html in webpage.cpp
  });
  server.on("/log", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", serialPage);
  });
  server.on("/utils.js", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/javascript", utilsjs);
  });
  server.on("/style.css", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/css", csspage);
  });
   // Bootstrap compressed files
  server.on("/bs/bootstrap.min.css", HTTP_GET, [](AsyncWebServerRequest *request) {
    #if defined(ASYNCWEBSERVER_VERSION) && ASYNCWEBSERVER_VERSION_MAJOR > 2  // Codice da ElegantOTA
      AsyncWebServerResponse *response = request->beginResponse(200, "text/css", bootstrap_css_gz, sizeof(bootstrap_css_gz));
    #else
      AsyncWebServerResponse *response = request->beginResponse_P(200, "text/css", bootstrap_css_gz, sizeof(bootstrap_css_gz));
    #endif
    response->addHeader("Content-Encoding", "gzip");
    response->addHeader("Cache-Control", "public, max-age=31536000, immutable");
    request->send(response);
  });
  server.on("/bs/bootstrap.bundle.min.js", HTTP_GET, [](AsyncWebServerRequest *request) {
    #if defined(ASYNCWEBSERVER_VERSION) && ASYNCWEBSERVER_VERSION_MAJOR > 2  // Codice da ElegantOTA
      AsyncWebServerResponse *response = request->beginResponse(200, "application/javascript", bootstrap_bundle_js_gz, sizeof(bootstrap_bundle_js_gz));
    #else
      AsyncWebServerResponse *response = request->beginResponse_P(200, "application/javascript", bootstrap_bundle_js_gz, sizeof(bootstrap_bundle_js_gz));
    #endif
    response->addHeader("Content-Encoding", "gzip");
    response->addHeader("Cache-Control", "public, max-age=31536000, immutable");
    request->send(response);
  });


  // dynamic routes
  server.on("/image", HTTP_GET, [](AsyncWebServerRequest *request) {//deprecata, troppi dati e più lenta di /dimage (Rimozione in futuro)
    String dbufs = "";
    for (int i = 0; i < IMG_H; i++) {
      for (int j = 0; j < IMG_W; j++) {
        dbufs += String(frame[i * IMG_W + j]) + '\t';
      }
    }
    request->send(200, "text/plain", dbufs);
  });
  server.on("/rawimage", HTTP_GET, [](AsyncWebServerRequest *request) { // manda l'array grezzo del frame, da usare solo per il debug, deprecato per uso normale
    request->send(200, "application/octet-stream", (const uint8_t*)frame, sizeof(frame));
  });
  server.on("/dimage", HTTP_GET, [](AsyncWebServerRequest *request) {   // manda il frame come elenco di 16bit fixed point precision (7 bits decimali) come buffer binario. da short a fixed point facendo /128 e -19457.
                                                                        // ciò crea un range usabile da -103.992188 a 408.00000 (superiore al range del sensore  che è da -40°C fino a 300°C)
    static short cnvrtImg[IMG_W * IMG_H]; // statico per evitare frammentazione heap e allocazione dinamica
    calcFixedFrame(frame, cnvrtImg); // chiama funzione che converte il frame in fixed point
    request->send(200, "application/octet-stream", (const uint8_t*)cnvrtImg, sizeof(cnvrtImg));
  });
  server.on("/mimage", HTTP_GET, [](AsyncWebServerRequest *request) {  // manda il frame dei significati interni dei pixel. 0 = background, 1 = foreground, 2 = targeted, 3 = target ma background
    static byte mapImg[IMG_W * IMG_H+ 2]; //viene inviato anche il treshold come short nelle prime due posizioni dell'array
    calcMapFrame(frame, mapImg, background_treshold+FIXED_TRESHOLD_OFFSET); // mappa stato pixel (la funzione scrive il treshold nelle prime due posizioni dell'array)
    request->send(200, "application/octet-stream", (const uint8_t*)mapImg, sizeof(mapImg));
  });


  server.on("/btn", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("x") && request->hasParam("y")) {
      int x = request->getParam("x")->value().toInt();  //ottieni parametri GET
      int y = request->getParam("y")->value().toInt();
      btnHandler(x, y);
      request->send(200, "text/plain", "OK");
    } else {
      request->send(200, "text/plain", "send xy delatas");
    }
  });

  server.on("/home/x", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendCmdAim(7);  //xx 000 111
    request->send(200, "text/plain", "OK");
  });
  server.on("/home/y", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendCmdAim(56);  //xx 111 000
    request->send(200, "text/plain", "OK");
  });
  server.on("/home", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendCmdAim(63);  //xx 111 111
    request->send(200, "text/plain", "OK");
  });
  server.on("/telemetry", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/plain", telemetryString());
  });
  server.on("/aim", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/plain", autoaim ? "ON" : "OFF");
  });
  server.on(
    "/aim", HTTP_POST,
    [](AsyncWebServerRequest *request) {},                                                       // callback inizio richiesta, non serve
    NULL,                                                                                        // callback onUpload, non serve
    [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {  // callback onBody (body completo ricevuto)

      // il corpo dovrebbe essere testuale ("ON"/"OFF").
      String body((char*)data, len);

      //attiva/disattiva autoaim
      body.trim();
      if (body.equalsIgnoreCase("ON")) {
        autoaim = true;
        logger(LOG_INFO,"[AA] Enabled");
        request->send(200, "text/plain", "OK, autoaim enabled");
      }else if (body.equalsIgnoreCase("OFF")){
        autoaim = false;
        logger(LOG_INFO,"[AA] Disabled");
        request->send(200, "text/plain", "OK, autoaim disabled");
      }else{
        request->send(200, "text/plain", "ERR, invalid value");
      }
    });

  // WebSocket events, gestisco solo messages, non frammenti, non ci sono messaggi che si avvicinano al MTU di 1500 byte (il corpo dovrebbe essere max 1436 byte per evitare frammentazione IP)
  // onConnect, onDisconnect e onError non necessitano codice specifico, vengono gestiti internamente dal server web. per mandare i messaggi ai client uso ws.binaryAll(...);
  wsHandler.onMessage(wsMessageHandler);


//// Precalcolo gli header per i tipi di messaggio del websocket   ////
memcpy(wsTelemetryHeader, wsMsgHeader, sizeof(wsMsgHeader));
memcpy(wsTelemetryHeader + sizeof(wsMsgHeader), &wsMsgTypeTelemetry, sizeof(wsMsgTypeTelemetry));
memcpy(wsFrameHeader, wsMsgHeader, sizeof(wsMsgHeader));
memcpy(wsFrameHeader + sizeof(wsMsgHeader), &wsMsgTypeFrame, sizeof(wsMsgTypeFrame));
memcpy(wsLogHeader, wsMsgHeader, sizeof(wsMsgHeader));
memcpy(wsLogHeader + sizeof(wsMsgHeader), &wsMsgTypeLog, sizeof(wsMsgTypeLog));
///////////////////////////////////////////////////////////////////////

  server.addHandler(&ws);     // registro gli handler per WebSocket
  ElegantOTA.begin(&server);  // Start ElegantOTA
  server.begin();             //Start server
  registerWs(&ws, wsLogHeader, sizeof(wsLogHeader)); // registra il websocket per il logger
  logger(LOG_INFO,"HTTP server started");

  xTaskCreate(
    elegantOTALoop,  // funzione
    "OTAloop",       // nome
    4096,            // stack size
    NULL,
    0,               // priorità (0 = idle, 1 = bassa, 2+ = alta)
    NULL);

  xTaskCreate(
    websocketTelemetryDistribution,   // funzione
    "WebSocketTelemetry",             // nome
    4096,                             // stack size (calcolare meglio se serve più o meno)
    NULL,
    0,                                // priorità (0 = idle, 1 = bassa, 2+ = alta)
    NULL);                            // handle opzionale

  
  xTaskCreate(
    fireTask,        // funzione
    "PlaySFX",  // nome
    2048,            // stack size (basso, non ci sono chiamate di funzione)
    NULL,  // parametri (NULL)
    1,               // priorità (0 = idle, 1 = bassa, 2+ = alta)
    NULL   // handle opzionale
  );
  
#ifdef RGB_BUILTIN
  setNEOColor(221, 0, 255);  // led viola: web server e wifi attivi
#else
  digitalWrite(LED_BUILTIN, LOW);               //led on
#endif

  //////////MLX90640 INIT /////////////////
  // Pins: SDA=6, SCL=9
  Wire.begin(SDA, SCL);
  Wire.setClock(400000);  // Fast Mode (400kHz)

  if (!mlx.begin(0x33, &Wire)) {  // se non è possibile contattare la termocamera, non eseguire il loop.
    //Rimangono attivi il server web, il task elegantOTAloop, e le comunicazioni wifi/espnow.
    logger(LOG_ERROR,"MLX90640 not found! (loop() Stopped)");
    vTaskDelete(NULL);  //elimina il setup() e ne blocca l'esecuzione, bloccando di conseguenza anche il loop()
    while (1) {delay(10);} // evita che ritardi o problemi strani continuino l'esecuzione (safety loop)
  }
  //configurazione parametri camera
  mlx.setMode(MLX90640_CHESS); // chess o interleaved: chess dovrebbe avere meno artefatti secondo il datasheet
  mlx.setResolution(MLX90640_ADC_16BIT); // 16 bit ADC è stabile, 17 e 18 non li ho testati
  mlx.setRefreshRate(MLX90640_16_HZ); // è già tanto che va a 16Hz, 32 non ci provo neache

  logger(LOG_INFO,"MLX90640 ready ✅");
  
  if (mlx.getFrame(frame) != 0) {
    logger(LOG_WARN,"Failed to get init frame.");
    background_treshold = 27; //valore standard di inizio come fallback
    #ifdef RGB_BUILTIN
      setNEOColor(255, 255, 0);  //LED giallo, warning(possibile instabilità della cam).
    #endif
  } else{
    background_treshold = frameTreshold(frame);
    #ifdef RGB_BUILTIN
      setNEOColor(0, 255, 0);  //LED verde, tutto ok.
    #endif
  }

  digitalWrite(LASER_PIN, HIGH);  // laser on
}


int fc = 0;
void loop() {
  
  if (mlx.getFrame(frame) != 0) {
    logger(LOG_WARN,"Failed to get frame 😓");
    return;
  }

  //logger(LOG_VERBOSE,"Frame");//overload line

  ////////FRAME ELABORATION//////////

  firing = false;
  //applyBlur(frame, blurred);
  background_treshold = ((1 - 0.08)*background_treshold)  + (0.08*frameTreshold(frame));
  if(autoaim){
    auto point = getMaxPoint(frame);//target
    if (point.temp > background_treshold+FIXED_TRESHOLD_OFFSET) {  // spara solo se il punto più caldo è sopra il treshold di un certo margine(evitare di sparare all'impazzata se non c'è un target)
      auto ofs = calcOffsets(point); // calcola movimenti da effettuare
      // if(fc++ % 2 == 0)
      sendCmdAim(offsetToMsg(ofs)); // trasforma in messaggio e invia

      if(point.x > 6 && point.x < IMG_W-6 && point.y > 6 && point.y < IMG_H-6){ // se il punto è al centro, spara
        firing = true;
      }
    }
  }
  
  ////////////////////////////////////

  //////// WEBSOCKET FRAME DELIVERY //////////
  if(fc++ % 1 == 0){ // possibile regolare la frequenza dei frame ws. 
    if(heap_caps_get_largest_free_block(0)<60000 ){ // se non c'è abbastanza heap contiguo, salta la trasmissione del frame (aspetta che qualcosa si liberi, cerca di evitare frammentazione sotto i 60000 byte)
      logger(LOG_WARN, "Not a lot of contiguous free heap, skipping ws broadcast");
    }else{
      if(ws.count() > 0){ // solo se c'è almeno un client connesso
        static short cnvrtImg[IMG_W * IMG_H + WS_FRAME_HEADER_SHORTS + 1]; // header (allineato a short) + frame type (short) + immagine convertita
        static byte mapImg[IMG_W * IMG_H + 2 + (WS_FRAME_HEADER_SHORTS + 1)*sizeof(short)]; // header (allineato a short) + frame type (short) + 2 byte treshold + mappa
        if(!sendMap){
          //frame termico
          calcFixedFrame(frame, cnvrtImg + WS_FRAME_HEADER_SHORTS + 1); // chiama funzione che converte il frame in fixed point (passo puntatore dopo l'header e il tipo di messaggio)

          memcpy(cnvrtImg, wsFrameHeader, sizeof(wsFrameHeader)); // copia l'header all'inizio del buffer
          cnvrtImg[WS_FRAME_HEADER_SHORTS] = (short)1; // copia il tipo di messaggio subito dopo l'header, allineato a short: 1 = frame termico, 2 = mappa pixel
          ws.binaryAll((uint8_t*)cnvrtImg, sizeof(cnvrtImg));  //broadcast the frame to all connected clients
        }else{
          // mappa
          calcMapFrame(frame, mapImg + (WS_FRAME_HEADER_SHORTS + 1)*sizeof(short), background_treshold+FIXED_TRESHOLD_OFFSET); // mappa stato pixel (passo puntatore dopo l'header e il tipo di messaggio)

          memcpy(mapImg, wsFrameHeader, sizeof(wsFrameHeader)); // copia l'header all'inizio del buffer
          *((short*)&mapImg[WS_FRAME_HEADER_SHORTS*2]) = (short)2; // copia il tipo di messaggio subito dopo l'header, allineato a short: 1 = frame termico, 2 = mappa pixel
          ws.binaryAll((uint8_t*)mapImg, sizeof(mapImg));  //broadcast the map to all connected clients
        }
      }
    }
  }
  ///////////////////////////////////////////

}