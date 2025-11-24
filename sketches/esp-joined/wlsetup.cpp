#include "wlsetup.h"


#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include "neopixel.h"
#include "logger.h"

#include "environment.h"
#if (!defined(AP_ENABLED) && !defined(STA_ENABLED) && !defined(ESPNOW_ENABLED)) || (AP_ENABLED == 0 && STA_ENABLED == 0 && ESPNOW_ENABLED == 0)
#warning "At least one wireless mode should be enabled (AP, STA or ESPNOW). Enabling AP mode by default."       
#define AP_ENABLED 1    
#endif

#if defined(AP_ENABLED) && (AP_ENABLED == 1) //imposta ssid e password, se non configurati imposta valori di default
# ifdef AP_SSID
const char *ssid = AP_SSID;
# else
const char *ssid = "LaserTurret";
# endif
# ifdef AP_PASS
const char *password = AP_PASS;
# else
const char *password = "1234567890";
# endif
#endif

esp_now_peer_info_t peerInfo;



std::function<void(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len)> espnow_onDataRecvCallback = NULL;

const uint8_t ff_ff_ff_ff_ff_ff[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff}; // MAC broadcast address
const uint8_t _espnow_fingerprint[2] = {0x2f, 0xab}; // Random fingerprint, i messaggi che non iniziano con questa sequenza vengono ignorati.
void _espnow_callbackTrampoline(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) { // permette di usare una lambda e std::function come callback, invece che solo funzioni C.
    // è una funzione C che richiama la std::function callback. (se è registrata)
    if(!espnow_onDataRecvCallback) return; // nessuna callback registrata
    if(len < sizeof(_espnow_fingerprint)+1) return; // minimo 2 bit fingerprint + 1 di corpo (ancora da definire)
    if(memcmp(recv_info->des_addr, ff_ff_ff_ff_ff_ff, 6) == 0) return; // pacchetto broadcast, ignorato
    if(memcmp(incomingData, _espnow_fingerprint, sizeof(_espnow_fingerprint)) != 0) return; // il check 2 righe prima verifica che incomingData è almeno sizeof(_espnow_fingerprint).

    espnow_onDataRecvCallback(recv_info, incomingData + sizeof(_espnow_fingerprint), len - sizeof(_espnow_fingerprint)); // se il messaggio è indirizzato alla board(non broadcast) e usa la giusta fingerprint, chiama il callback (senza passare il fingerprint).
}

void setupWireless() {
  bool lb = false;  //variabile per il blinking del led
    
    
  WiFi.mode(WIFI_MODE_APSTA); 
  //////// Modalità AP /////////////////////
#if defined(AP_ENABLED) && (AP_ENABLED == 1)
  WiFi.softAP(ssid, password);
  logger(LOG_INFO,"[AP] Created new Wifi with SSID: '" + String(ssid) + "' and password: '" + String(password) + "'");
  logger(LOG_INFO,"[AP] Server IP address: " + String(WiFi.softAPIP()));
#endif

  //////// Modalità client WiFi /////////////////////
#if defined(STA_ENABLED) && (STA_ENABLED == 1)
  WiFi.begin(STA_SSID, STA_PASS);
  logger(LOG_INFO,"[STA] Connecting to WiFi: " + String(STA_SSID));
  // Prova la connessione per 20 secondi poi smette di aspettare (potrebbe sempre collegarsi in seguito)
  unsigned long staStart = millis();
# if defined(STA_WAIT) && (STA_WAIT > 0)
  while (WiFi.status() != WL_CONNECTED && millis() - staStart < STA_WAIT) {
    delay(500);
    Serial.print("."); // not via logger, not needed
    lb = !lb;
#  ifdef RGB_BUILTIN
    setNEOColor(lb ? 255 : 0, lb ? 136 : 0, lb ? 68 : 0);  // lampeggio aranci/off (però è bianco, non arancio, BOH)
#  else
    digitalWrite(LED_BUILTIN, lb ? HIGH : LOW);  // LED off/on
#  endif
  }
  if (WiFi.status() != WL_CONNECTED) {
    logger(LOG_ERROR,"\n[STA] WiFi connection timed out. Continuing in AP mode only.");
  } else {
    logger(LOG_INFO,"\n[STA] WiFi connected. IP: " + WiFi.localIP().toString());
  }
# else
  logger(LOG_VERBOSE,"[STA] Non blocking connection, connect event wont be logged");
# endif
#endif


    //////// ESPNOW INIT /////////////////////
#if defined(ESPNOW_ENABLED) && (ESPNOW_ENABLED == 1)
    // Inizializza ESP-NOW.
    if (esp_now_init() != ESP_OK) {
        logger(LOG_ERROR,"[ESP-NOW] Initialization failed");
        //while (1);
    }else{
        // Registra il callback di ricezione(funzione trampolino).
        esp_now_register_recv_cb(_espnow_callbackTrampoline);
        logger(LOG_INFO,"[ESP-NOW] Initialized successfully");

        uint8_t ESPNOW_RECEIVER[6] = {ESPNOW_LOG_RECEIVER};
        memcpy(peerInfo.peer_addr, ESPNOW_RECEIVER, 6);
        
        peerInfo.encrypt = false;
        
        // Add peer        
        if (esp_now_add_peer(&peerInfo) != ESP_OK){
          Serial.println("Failed to add peer");
          return;
        }
    }

    

#endif
}

void ESPNOW_onDataReceived(std::function<void(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len)> callable) {
    espnow_onDataRecvCallback = callable;
}