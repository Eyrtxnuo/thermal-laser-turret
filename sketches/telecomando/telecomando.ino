#include <WiFi.h>
#include "esp_wifi.h"
#include "esp_now.h"


/* Definizioni PIN input */
const int pin_up = 0;
const int pin_down = 10;
const int pin_left = 3;
const int pin_right = 1;
const int pin_fire = 4;
/* Autoaim è usato come toggle, non come hold button, richiede debounce */
const int pin_autoaim = 9; // bottone builtin BOOT (ESP32 C3 SuperMini), toggle per l'autoaim


const int commandUpdateDelay = 18; // tempo di attesa tra il polling e l'invio di nuovi comandi (ms)
unsigned long lastCommandUpdate = 0; //timestamp


/* Debounce variables (from https://docs.arduino.cc/built-in-examples/digital/Debounce/)*/
bool aimState = true;        // the current state of the output pin
int buttonState;            // the current reading from the input pin
int lastButtonState = LOW;  // the previous reading from the input pin

// the following variables are unsigned longs because the time, measured in
// milliseconds, will quickly become a bigger number than can be stored in an int.
unsigned long lastDebounceTime = 0;  // the last time the output pin was toggled
unsigned long debounceDelay = 50;    // the debounce time; increase if the output flickers


uint8_t BOARD_MAC_ADDRESS[] = {0x72, 0xE3, 0x14, 0xCE, 0x90, 0x82}; // MAC override per rendere il telecomando sempre riconoscibile.

// SSID della rete WiFi, usata per individuare il canale WiFi corretto
const char *WIFI_SSID = "LaserTurret";

// MAC address della board ricevente (DA CAMBIARE)
uint8_t ESP_NOW_RECEIVER[] = {0xb4, 0x3a, 0x45, 0xb0, 0x5d, 0xc0};



// definizione del messaggio ESP-NOW.
typedef struct espnow_message {
    byte cmdType;
    union{
        byte movement; // type = 1 movimento (formato come arduino<--esp https://gitlab.di.unimi.it/mattia.bossi/thermal-laser-turret/-/wikis/Comunicazioni-e-formati-dei-messaggi#arduino----esp32)
        byte fire; // type = 2  stato spari
        bool autoaim; //type = 3 stato autoaim
    };
} espnow_message;

// Identifica il canale WiFi della rete della torretta, per mandare i messaggi ESP-NOW sul canale corretto
int32_t getWiFiChannel(const char *ssid) {
    int32_t n = WiFi.scanNetworks(); //ritorna il numero di reti trovate
    if (n) {
        for (uint8_t i = 0; i < n; i++) {
            // cerca la rete con l'SSID specificato
            if (!strcmp(ssid, WiFi.SSID(i).c_str())) {
                return WiFi.channel(i);
            }
        }
    }
    // rete non trovata, ritorna 0.
    return 0;
}

void initWiFi() {
    // Imposta la modalità WiFi (abilita scheda di rete)
    WiFi.mode(WIFI_MODE_STA);
    
    // acquisisce il canale usato dalla WIFI
    int32_t channel = getWiFiChannel(WIFI_SSID);
    if (channel == 0) {
        Serial.printf("SSID '%s' not found. Using default channel 1\n", WIFI_SSID);
        // canale default se la rete non è trovata: 1 (il canale default di ESP-NOW, e del WIFI AP)
        channel = 1;
    }else{
        Serial.printf("SSID: %s\n", WIFI_SSID);
    }

    // promiscuous mode necessaria per impostare il canale
    esp_wifi_set_promiscuous(true);
    // Imposta il canale WiFi
    esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
    // esci da promiscuous mode
    esp_wifi_set_promiscuous(false);
    
    Serial.printf("Channel: %u\n", WiFi.channel());
}

// imposta espnow e aggiunge il peer
void initEspNow() {
    
    // struttura dati ESP-NOW
    esp_now_peer_info_t peerInfo;

    // inizializza ESP-NOW
    if (esp_now_init() != ESP_OK) {
        Serial.println("ESP NOW failed to initialize");
        // ferma l'esecuzione se l'inizializzazione fallisce
        while (1);
    }
    
    // compila le informazioni del peer
    memcpy(peerInfo.peer_addr, ESP_NOW_RECEIVER, 6);
    peerInfo.ifidx   =  WIFI_IF_STA;
    peerInfo.encrypt = false;
    
    // aggiungi peer.
    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        Serial.println("ESP NOW pairing failure");
        // ferma al fallimento
        while (1);
    }

    // registra il callback di ricezione (per i log remoti)
    esp_now_register_recv_cb(espnow_onMessage);
}

// legge e stampa il MAC address della board (per debug)
void readMacAddress(){
  uint8_t baseMac[6];
  esp_err_t ret = esp_wifi_get_mac(WIFI_IF_STA, baseMac);
  if (ret == ESP_OK) {
    Serial.printf("%02x:%02x:%02x:%02x:%02x:%02x\n",
                  baseMac[0], baseMac[1], baseMac[2],
                  baseMac[3], baseMac[4], baseMac[5]);
  } else {
    Serial.println("Failed to read MAC address");
  }
}

byte getMovement(){
    bool up = !digitalRead(pin_up);
    bool down = !digitalRead(pin_down);
    bool left = !digitalRead(pin_left);
    bool right = !digitalRead(pin_right);

    if((up && down) || ( left && right)) return 0; // problema hardware?? movimento da un lato all'altro in <5us??

    byte msg = 0;
    // imposto i bit del messaggio, velocità 1.
    if(up){
        msg |= 8;   //xx 001 xxx
    }else if(down){
        msg |= 32;   //xx 100 xxx
    }

    if(left){
        msg |= 1;   //xx xxx 001
    }else if(right){
        msg |= 4;   //xx xxx 100 
    }

    return msg;
}

const uint8_t ff_ff_ff_ff_ff_ff[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff}; // MAC broadcast address, usato per ignorare i messaggi broadcast
    
void espnow_onMessage(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) {
    if(memcmp(recv_info->des_addr, ff_ff_ff_ff_ff_ff, 6) == 0) return; // pacchetto broadcast, ignorato

    Serial.print("[LOG]");
    Serial.println(String((char *)incomingData));
}

void setup() {
    // Configurazione
    pinMode(pin_autoaim, INPUT_PULLUP); // Autoaim button
    pinMode(pin_up, INPUT_PULLUP); // Up
    pinMode(pin_right, INPUT_PULLUP); // Right
    pinMode(pin_left, INPUT_PULLUP); // Left
    pinMode(pin_fire, INPUT_PULLUP); // Pressed
    pinMode(pin_down, INPUT_PULLUP);// Down
    Serial.begin(115200);
    
    unsigned long start = millis();
    while (!Serial && millis() - start < 100) {  // aspetta 0.1 sec max per la seriale
        delay(10);
    } 


    initWiFi();

    // Cambia il MAC address della board, per essere sempre riconoscibile
    esp_err_t err = esp_wifi_set_mac(WIFI_IF_STA, &BOARD_MAC_ADDRESS[0]);
    if (err != ESP_OK) {
        Serial.println("[ERR] MAC address override failed!!");
    }

    initEspNow();

    Serial.println("Wi-Fi and ESP-NOW initialized successfully.");
    Serial.print("ESP32 Board MAC Address: ");
    readMacAddress(); //stampa il MAC address della board
}

void loop() {
    static espnow_message myData;
    unsigned long currentMillis = millis();
    // Command updates
    if (currentMillis - lastCommandUpdate >= commandUpdateDelay) {
        lastCommandUpdate = currentMillis;
        myData.cmdType = 1; // movimento
        myData.movement = getMovement();

        if(!digitalRead(pin_fire) && myData.movement == 0){ // se premo fire, sovrascrivo il messaggio di movimento con il comando di sparo
            
            myData.cmdType = 2; // fire
            myData.fire = 1;
        }


        if(myData.cmdType == 1 && myData.movement == 0) return; // riduco traffico, non invio messaggi di movimento nulli.

        uint8_t sendBuffer[2 + sizeof(myData)];

        // La fingerprint custom
        sendBuffer[0] = 0x2F;
        sendBuffer[1] = 0xAB;

        // copia il messaggio nel buffer
        memcpy(sendBuffer + 2, &myData, sizeof(myData));

        // invia
        esp_err_t result = esp_now_send(ESP_NOW_RECEIVER, sendBuffer, sizeof(sendBuffer));

        if (result != ESP_OK) {
            Serial.println("Error sending the movement command");
        }
    }

    // codice di gestione del debounce per l'autoaim
    int reading = digitalRead(pin_autoaim);
    if (reading != lastButtonState) {
        lastDebounceTime = millis();
    }

    if ((millis() - lastDebounceTime) > debounceDelay) {
        if (reading != buttonState) {
            buttonState = reading;
            if (buttonState == HIGH) {
                aimState = !aimState;
                // Invia comando autoaim
                myData.cmdType = 3; // autoaim
                myData.autoaim = aimState;
                uint8_t sendBuffer[2 + sizeof(myData)];
                sendBuffer[0] = 0x2F;
                sendBuffer[1] = 0xAB;
                memcpy(sendBuffer + 2, &myData, sizeof(myData));
                esp_err_t result = esp_now_send(ESP_NOW_RECEIVER, sendBuffer, sizeof(sendBuffer));
                if (result == ESP_OK) {
                    Serial.println("Autoaim command sent with success");
                } else {
                    Serial.println("Error sending the autoaim command");
                }
            }
        }
    }
    // save the reading. Next time through the loop, it'll be the lastButtonState:
    lastButtonState = reading;
}
