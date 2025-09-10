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
#include <WiFi.h>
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
#ifdef ESPS3
#include "neopixel.h"
#endif

Adafruit_MLX90640 mlx;
float frame[IMG_W * IMG_H];
float blurred[IMG_W * IMG_H];
#define FIXED_TRESHOLD_OFFSET 5  // gradi sopra il treshold per considerare un pixel come potenziale target


#ifdef AP_SSID
const char *ssid = AP_SSID;
#else
const char *ssid = "LaserTurret";
#endif
#ifdef AP_PASS
const char *password = AP_PASS;
#else
const char *password = "1234567890";
#endif

AsyncWebServer server(80);  //exactly like the normal <WebServer.h> but doesn't need server.handleClient();
bool autoaim = true;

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
    vTaskDelay(1000 / portTICK_PERIOD_MS);  //8ms for 25 steps
  }
}


void setup() {
  //memset(cnvrtImg, 0, sizeof(cnvrtImg)); //test to remove artifacts in cnvrtImg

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


  WiFi.mode(WIFI_AP_STA);
  //*  //Modalità AP
  WiFi.softAP(ssid, password);
  Serial.println("[AP] Created new Wifi with SSID: '" + String(ssid) + "' and password: '" + String(password) + "'");
  IPAddress ip = WiFi.softAPIP();
  Serial.print("[AP] Server IP address: ");
  Serial.println(ip);
  //*/
  //Modalità client WiFi

#if defined(STA_ENABLED) && (STA_ENABLED == 1)
  WiFi.begin(STA_SSID, STA_PASS);
  Serial.print("Connecting to WiFi: ");
  Serial.println(STA_SSID);
  // Try to connect for up to 20 seconds, then give up
  unsigned long staStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - staStart < 20000) {
    delay(500);
    Serial.print(".");
    o = !o;
#ifdef RGB_BUILTIN
    setNEOColor(o ? 255 : 0, o ? 136 : 0, o ? 68 : 0);  // orange/off blink
#else
    digitalWrite(LED_BUILTIN, o ? HIGH : LOW);  // LED off/on
#endif
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\n[STA] WiFi connection timed out. Aborting...");
  } else {
    Serial.println("\n[STA] WiFi connected. IP: " + WiFi.localIP().toString());
  }

#endif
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

    for (int i = 0; i < IMG_W * IMG_H; i++) {
      cnvrtImg[i] = (short)((frame[i] * 128) - 19457);  //save a fixed point. 7 bit representing fractional,offset - 19457 to make the range -104 to 408 (-103.992188 to 408.00000)
    }
    request->send(200, "application/octet-stream", (const uint8_t*)cnvrtImg, sizeof(cnvrtImg));
  });
  server.on("/mimage", HTTP_GET, [](AsyncWebServerRequest *request) {  // send mapping of pixel status. 0 = background, 1 = foreground, 2 = targeted, 3 = target ma background
    static byte mapImg[IMG_W * IMG_H+ 2]; //first 2 bytes are reserved to send the current treshold

    for (int i = 0; i < IMG_W * IMG_H; i++) {
      mapImg[i+2] = (frame[i]>background_treshold+FIXED_TRESHOLD_OFFSET)?1:0; 
    }
    tempP max = getMaxPoint(frame);//target
    if(max.temp>background_treshold+FIXED_TRESHOLD_OFFSET){
      mapImg[max.y*IMG_W + max.x] = 2; //target
    }else{
      mapImg[max.y*IMG_W + max.x] = 3; //target background
    }
    *((short*)&mapImg[0]) = (short)((background_treshold * 128) - 19457);  //salva il treshold nel formato numerico di /dimage, nelle posizioni 0 e 1 dell'array (trasforma il puntatore ad array di byte in puntatore a short per scrivere in cella 0 che nell'array di byte sono le celle 1 e 2)
    request->send(200, "application/octet-stream", (const uint8_t*)mapImg, sizeof(mapImg));
  });


  server.on("/btn", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("x") && request->hasParam("y")) {
      int x = request->getParam("x")->value().toInt();  //ottieni parametri GET
      int y = request->getParam("y")->value().toInt();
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

      request->send(200, "text/plain", "OK");
    } else {
      request->send(200, "text/plain", "send xy delatas");
    }
  });

  server.on("/home/x", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendCmdAim(7);  //xx000111
    request->send(200, "text/plain", "OK");
  });
  server.on("/home/y", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendCmdAim(56);  //xx111000
    request->send(200, "text/plain", "OK");
  });
  server.on("/home", HTTP_GET, [](AsyncWebServerRequest *request) {
    sendCmdAim(63);  //xx111111
    request->send(200, "text/plain", "OK");
  });
  server.on("/telemetry", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/plain", String(temperatureRead()) + ";" + ((WiFi.RSSI() == 0) ? "AP" : String(WiFi.RSSI()) + " dBm") + ";" + (autoaim ? "ON" : "OFF") + ";" + String(esp_get_free_heap_size()) + ";" + String(esp_reset_reason()) + ";");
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
      String body = "";
      for (size_t i = 0; i < len; i++) {
        body += (char)data[i];
      }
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


  ElegantOTA.begin(&server);  // Start ElegantOTA, registers routes on server
  server.begin();             //Start server
  Serial.println("HTTP server started");

  xTaskCreate(
    elegantOTALoop,  // funzione
    "OTAloop",       // nome
    4096,            // stack size
    NULL,
    1,  // priorità (0 = idle, 1 = bassa, 2+ = alta)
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

  if (!mlx.begin(0x33, &Wire)) {
    Serial.println("MLX90640 not found! (Stopped)");
    while (1) {
      delay(879);  //avoid freeloops
    };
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