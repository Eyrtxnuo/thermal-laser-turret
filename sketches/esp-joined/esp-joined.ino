#if defined(USB_PID) && (USB_PID == 0x822B)
#pragma message "Compiling for ESP32-S3-Zero"
#define ESPS3
#else
#pragma message "Compiling for ESP32-C3-Supermini (default)"
#define ESPC3
#define LED_BUILTIN 8
#endif

#include <Wire.h>
#include <Adafruit_MLX90640.h>
#include <ESPAsyncWebServer.h>
#include <ElegantOTA.h>

#define RXD2 4  //useless unused, at least for now 
#define TXD2 7
#define BUZZER_PIN 2
#define LASER_PIN 3
#define SDA 6
#define SCL 9


#include "environment.h"
#include "webpage.h"
#include "aiming.h"
#include "wlsetup.h"
#ifdef ESPS3
#include "neopixel.h"
#endif

Adafruit_MLX90640 mlx;
float frame[IMG_W * IMG_H];
float blurred[IMG_W * IMG_H];
#define FIXED_TRESHOLD_OFFSET 5  // gradi sopra il treshold per considerare un pixel come potenziale target



AsyncWebServer server(80);  //exactly like the normal <WebServer.h> but doesn't need server.handleClient();
static AsyncWebSocketMessageHandler wsHandler;
static AsyncWebSocket ws("/ws", wsHandler.eventHandler()); // registrazione socket a ws://[esp ip]/ws
const uint8_t wsMsgHeader[] = {0x7f};  // esempio di header
const uint8_t wsMsgTypeFrame = 0x01; // esempio di tipo messaggio
const uint8_t wsMsgTypeTelemetry = 0x02; // esempio di tipo messaggio

static uint8_t wsFrameHeader[sizeof(wsMsgHeader) + sizeof(wsMsgTypeFrame)]; //calcola all'avvio gli header per i tipi di messaggio
static uint8_t wsTelemetryHeader[sizeof(wsMsgHeader) + sizeof(wsMsgTypeTelemetry)];

#define WS_FRAME_HEADER_SIZE (sizeof(wsFrameHeader))
#define WS_FRAME_HEADER_SHORTS (WS_FRAME_HEADER_SIZE + sizeof(short) - 1) / sizeof(short)


bool autoaim = true;
bool sendMap = false; // se true invia mimage, altrimenti dimage

float background_treshold; //initialized to the calculated treshold of first image.


char applyChecksum(char msg) {
  //Checksum: first 2 bits (most valuable) set to have even bits and odd bits parity
  bool evenParity = 0;
  bool oddParity = 0;
  for (int b = 0; b < 6; b++) {  //skip the 2 most significant bits, they will be overridden by checksum
    char bit = (msg >> b) & 1;   //get bit at place b
    if (b % 2 == 0) {
      evenParity ^= bit;  // invert if bit = 1 (even bits)
    } else {
      oddParity ^= bit;  // same but odd
    }
  }
  msg |= 64 * evenParity;  //bit 2^6 set as evenParity
  msg |= 128 * oddParity;  //bit 2^7 set as oddParity
  return msg;
}

void sendCmdAim(char msg) {
  Serial1.print(applyChecksum(msg));
}

String telemetryString(){
  return String(temperatureRead()) + ";" + ((WiFi.RSSI() == 0) ? "AP" : String(WiFi.RSSI()) + " dBm") + ";" + (autoaim ? "ON" : "OFF") + ";" + String(esp_get_free_heap_size()) + ";" + String(esp_reset_reason()) + ";" + String(heap_caps_get_largest_free_block(0)) + ";";
}

void btnHandler(int x, int y) { // handler dei bottoni web, x e y da 0 a 6, non -3 a 3 (0 = -3, 3 = 0, 6 = +3)
  if (x > 6) x = 6;
  if (x < 0) x = 0;
  if (x == 3) {
    x = 0;
  } else if (x < 3) {
    x++;
  }
  if (y > 6) y = 6;
  if (y < 0) y = 0;
  if (y == 3) {
    y = 0;
  } else if (y < 3) {
    y++;
  }
  /** create binary format :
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
    vTaskDelay(8 / portTICK_PERIOD_MS);  //8ms for 25 steps
  }
  ledcWriteTone(BUZZER_PIN, 0);
  ledcWrite(BUZZER_PIN, 40);
}

void fire() {
  playRandomBlaster();
}

TaskHandle_t FireSFXHandle = NULL;
void fireTask(void *param) {
  fire();

  digitalWrite(LASER_PIN, LOW);  // turn the laser off/on
  TaskHandle_t *handle = (TaskHandle_t *)param;
  *handle = NULL;  //set handle to NULL
  vTaskDelete(NULL);
}

void elegantOTALoop(void *param) {
  while (true) {
    ElegantOTA.loop();
    vTaskDelay(1000 / portTICK_PERIOD_MS); //~1s
  }
}

void websocketTelemetryDistribution(void *param) {
  static char telemetryBuf[256]; //buffer statico per non allocare ogni volta
  while (true) {// sempre attivo
    if(ws.count() > 0){ 
      String tel = telemetryString();
      if (tel.length() + sizeof(wsTelemetryHeader) < sizeof(telemetryBuf)) {
        memcpy(telemetryBuf, wsTelemetryHeader, sizeof(wsTelemetryHeader));
        memcpy(telemetryBuf + sizeof(wsTelemetryHeader), tel.c_str(), tel.length());
        ws.binaryAll(telemetryBuf, sizeof(wsTelemetryHeader) + tel.length());  // broadcast the telemetry to all connected clients
      } else {
        Serial.println("Telemetry buffer overflow"); 
      }
    }
    vTaskDelay(1500 / portTICK_PERIOD_MS);  //~500ms
  }
}

void wsMessageHandler(AsyncWebSocket *server, AsyncWebSocketClient *client, const uint8_t *data, size_t len) {
  /**Todo: gestire i messaggi in arrivo
   Da gestire: 
    - On/Off Autoaim
    - Comandi di movimento
    - scambio tipo immagine (dimage, mimage)
   */
  if (len < 3) return; // messaggio troppo corto
  if (data[0] != 0x7f) return; // header non valido
  uint8_t msgType = data[1]; // tipo di messaggio: 1 = autoaim, 2 = movimento, 3 = tipo immagine
  switch (msgType) {
    case 1: // autoaim
      if (data[2] == 1) {
        autoaim = true;
        Serial.println("[AA] Enabled (WS)");
      } else if (data[2] == '0') {
        autoaim = false;
        Serial.println("[AA] Disabled (WS)");
      } //invalid values are ignored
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
      } //invalid values are ignored
      break;
    default://invalid commands are ignored
      break;
  }
}

void setup() {

  pinMode(LASER_PIN, OUTPUT);
  ledcAttach(BUZZER_PIN, 2000, 8);  // Set up the PWM pin
#ifdef RGB_BUILTIN
  pinMode(RGB_BUILTIN, OUTPUT);
  setNEOColor(0, 255, 255);  // turn the LED azul?
#else
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);              // turn the LED off
#endif

  ///////////SERIAL+WIFI INIT ////////////
  Serial.begin(115200);

  bool o = false;  //variabile per il blinking del led
  unsigned long start = millis();
  while (!Serial && millis() - start < 500) {  // wait max 0.5 sec, else no serial for you (no serial if powered on 5v pin)
    delay(50);
    o = !o;
#ifdef RGB_BUILTIN
    setNEOColor(o ? 70 : 0, o ? 0 : 0, o ? 178 : 0);  // turn the LED blue/off
#else
    digitalWrite(LED_BUILTIN, o ? HIGH : LOW);  // turn the LED off/on
#endif

  }  //Wait for user to open terminal
  Serial.println("Begin!");


  Serial1.begin(9600, SERIAL_8N1, RXD2, TXD2);  //This is needed but cannot respond (only tx is really connected)
  //no delay needed since wifi needs time

///WL SETUP
  ESPNOW_onDataReceived([](const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) {
      Serial.println("[ESP-NOW] Data received");
      // TODO
  });
  setupWireless();
///END WL SETUP
  //*/



  ////////////WEB SERVER INIT /////////////////
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", html);  //html in webpage.h
  });


  server.on("/image", HTTP_GET, [](AsyncWebServerRequest *request) {
    String dbufs = "";
    for (int i = 0; i < IMG_H; i++) {
      for (int j = 0; j < IMG_W; j++) {
        dbufs += String(frame[i * IMG_W + j]) + '\t';
      }
      //dbufs += '';
    }
    request->send(200, "text/plain", dbufs);
  });
  server.on("/rawimage", HTTP_GET, [](AsyncWebServerRequest *request) { // send raw float array as binary buffer
    request->send(200, "application/octet-stream", (const uint8_t*)frame, sizeof(frame));
  });
  server.on("/dimage", HTTP_GET, [](AsyncWebServerRequest *request) {  // send fixed point precision (7 bits fractional) as binary buffer.  the numbers are shorts (Int16) with a scale factor of 128 and offset -19457
    static short cnvrtImg[IMG_W * IMG_H]; // static to not fill the stack
    calcFixedFrame(frame, cnvrtImg); // convert the frame to fixed point format
    request->send(200, "application/octet-stream", (const uint8_t*)cnvrtImg, sizeof(cnvrtImg));
  });
  server.on("/mimage", HTTP_GET, [](AsyncWebServerRequest *request) {  // send mapping of pixel status. 0 = background, 1 = foreground, 2 = targeted, 3 = target ma background
    static byte mapImg[IMG_W * IMG_H+ 2]; //first 2 bytes are reserved to send the current treshold
    calcMapFrame(frame, mapImg, background_treshold+FIXED_TRESHOLD_OFFSET); // mappa stato pixel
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
    [](AsyncWebServerRequest *request) {},                                                       // called before body end
    NULL,                                                                                        // This is the onUpload handler, not needed for raw body.
    [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {  // onBody handler, when body is complete
      
      // Convert binary data to a String.
      String body((char*)data, len);
      
      body.trim();
      if (body.equalsIgnoreCase("ON")) {
        autoaim = true;
        Serial.println("[AA] Enabled");
        request->send(200, "text/plain", "OK, autoaim enabled");
      }else if (body.equalsIgnoreCase("OFF")){
        autoaim = false;
        Serial.println("[AA] Disabled");
        request->send(200, "text/plain", "OK, autoaim disabled");
      }else{
        request->send(200, "text/plain", "ERR, invalid value");
      }
    });

  // WebSocket events, gestisco solo mesages, non frammenti, non ci sono messaggi che si avvicinano al MTU di 1500 byte (il corpo dovrebbe essere max 1436 byte per evitare frammentazione IP)
  // onConnect, onDisconnect e onError non necessitano codice specifico, vengono gestiti internamente dal server web. per mandare i messaggi ai client uso ws.binaryAll(...);
  wsHandler.onMessage(wsMessageHandler);


//// Precalcolo gli header per i tipi di messaggio del websocket   ////
memcpy(wsTelemetryHeader, wsMsgHeader, sizeof(wsMsgHeader));
memcpy(wsTelemetryHeader + sizeof(wsMsgHeader), &wsMsgTypeTelemetry, sizeof(wsMsgTypeTelemetry));
memcpy(wsFrameHeader, wsMsgHeader, sizeof(wsMsgHeader));
memcpy(wsFrameHeader + sizeof(wsMsgHeader), &wsMsgTypeFrame, sizeof(wsMsgTypeFrame));
///////////////////////////////////////////////////////////////////////
  
  server.addHandler(&ws);     // Register WebSocket handler
  ElegantOTA.begin(&server);  // Start ElegantOTA, registers routes on server
  server.begin();             //Start server
  Serial.println("HTTP server started");

  xTaskCreate(
    elegantOTALoop,  // funzione
    "OTAloop",       // nome
    4096,            // stack size
    NULL,
    0,  // priorità (0 = idle, 1 = bassa, 2+ = alta)
    NULL);
    xTaskCreate(
    websocketTelemetryDistribution,  // funzione
    "WebSocketTelemetry",       // nome
    4096,            // stack size (calcolare meglio se serve più o meno)
    NULL,
    0,  // priorità (0 = idle, 1 = bassa, 2+ = alta)
    NULL);
#ifdef RGB_BUILTIN
  setNEOColor(221, 0, 255);  // turn the LED violet on web server on
#else
  digitalWrite(LED_BUILTIN, LOW);               //led on
#endif

  //////////MLX90640 INIT /////////////////
  // Pins: SDA=6, SCL=9
  Wire.begin(SDA, SCL);
  Wire.setClock(400000);  // Fast Mode

  if (!mlx.begin(0x33, &Wire)) {  // se non è possibile contattare la termocamera, non eseguire il loop.
    //Rimangono attivi il server web, il task elegantOTAloop, e le comunicazioni wifi/espnow.
    Serial.println("MLX90640 not found! (loop() Stopped)");
    vTaskDelete(NULL);  //elimina il setup() e ne blocca l'esecuzione, bloccando di conseguenza anche il loop()
    while (1) {delay(10);} // evita che ritardi o problemi strani continuino l'esecuzione 
  }
  //configurazione parametri camera
  mlx.setMode(MLX90640_CHESS);
  mlx.setResolution(MLX90640_ADC_16BIT);
  mlx.setRefreshRate(MLX90640_16_HZ);

  Serial.println("MLX90640 ready ✅");
  
  if (mlx.getFrame(frame) != 0) {
    Serial.println("Failed to get init frame.");
    background_treshold = 27; //standard value
    #ifdef RGB_BUILTIN
      setNEOColor(255, 255, 0);  //LED yellow on, warning.
    #endif
  } else{
    background_treshold = frameTreshold(frame);
    #ifdef RGB_BUILTIN
      setNEOColor(0, 255, 0);  //LED green on all ok.
    #endif
  }

}


void loop() {
  // int temp = temperatureRead();
  // Serial.println("CTemp: " + String(temp) +"; TJunction: " +String(125-temp));
  
  digitalWrite(LASER_PIN, HIGH);  // turn the laser off/on (ON)
  if (mlx.getFrame(frame) != 0) {
    Serial.println("Failed to get frame 😓");
    return;
  }

  Serial.println("Frame");

  ////////FRAME ELABORATION//////////

    
  applyBlur(frame, blurred);
  background_treshold = ((1 - 0.08)*background_treshold)  + (0.08*frameTreshold(frame));
  if(autoaim){
    auto point = getMaxPoint(frame);//target
    if (point.temp > background_treshold+FIXED_TRESHOLD_OFFSET) {  // fire only at hot points, no fire if max temp is low. //TODO: dinamic temp threshold
      auto ofs = calcOffsets(point);
      sendCmdAim(offsetToMsg(ofs));
    }

    ///////////////////////////////////

    digitalWrite(LASER_PIN, LOW);  // turn the laser off/on (OFF)
  }

  if(heap_caps_get_largest_free_block(0)<60000 ){
    Serial.println("WARNING: Not a lot of contiguous free heap, skipping ws broadcast");
  }else{
    if(ws.count() > 0){ // solo se c'è almeno un client connesso
      static short cnvrtImg[IMG_W * IMG_H + WS_FRAME_HEADER_SHORTS + 1]; // header (allineato a short) + frame type (short) + immagine convertita
      static byte mapImg[IMG_W * IMG_H + 2 + (WS_FRAME_HEADER_SHORTS + 1)*sizeof(short)]; // header (allineato a short) + frame type (short) + 2 byte treshold + mappa
      if(!sendMap){
        //frame termico
        calcFixedFrame(frame, cnvrtImg + WS_FRAME_HEADER_SHORTS + 1); // convert the frame to fixed point format

        memcpy(cnvrtImg, wsFrameHeader, sizeof(wsFrameHeader)); // copia l'header all'inizio del buffer
        cnvrtImg[WS_FRAME_HEADER_SHORTS] = (short)1; // copia il tipo di messaggio subito dopo l'header, allineato a short: 1 = frame termico, 2 = mappa pixel
        ws.binaryAll((uint8_t*)cnvrtImg, sizeof(cnvrtImg));  //broadcast the frame to all connected clients
      }else{
        // mappa
        calcMapFrame(frame, mapImg + (WS_FRAME_HEADER_SHORTS + 1)*sizeof(short), background_treshold+FIXED_TRESHOLD_OFFSET); // mappa stato pixel

        memcpy(mapImg, wsFrameHeader, sizeof(wsFrameHeader)); // copia l'header all'inizio del buffer
        *((short*)&mapImg[WS_FRAME_HEADER_SHORTS*2]) = (short)2; // copia il tipo di messaggio subito dopo l'header, allineato a short: 1 = frame termico, 2 = mappa pixel
        ws.binaryAll((uint8_t*)mapImg, sizeof(mapImg));  //broadcast the map to all connected clients
      }
    }
  }

  // //fire();
  // //audio LAGS WHEN WEB STREAMING
  // if (FireSFXHandle == NULL) {  //avoid multiple tasks at the same time
  //   xTaskCreate(
  //     fireTask,        // funzione
  //     "PlaySFX",  // nome
  //     2048,            // stack size
  //     &FireSFXHandle,  // passo l'handle così viene settato a null prima di cancellare la task
  //     2,               // priorità (0 = idle, 1 = bassa, 2+ = alta)
  //     &FireSFXHandle   // handle opzionale
  //   );
  // }
}