#include "logger.h"
#include "environment.h"
#include <esp_now.h>

void logger(logLevel level, const String message) {
    
    String prefix;
    switch (level) {
        case LOG_ERROR:
        prefix = "[ERROR] ";
        break;
        case LOG_WARN:
        prefix = "[WARN] ";
        break;
        case LOG_INFO:
        prefix = "[INFO] ";
        break;
        case LOG_DEBUG:
        prefix = "[DEBUG] ";
        break;
        case LOG_VERBOSE:
        prefix = "[VERBOSE] ";
        break;
        default:
        prefix = "";
        break;
    }
    String fullMsg = prefix + message;
    /// Seriale ///////////////////////////
    Serial.println(fullMsg);
    /// WebSocket /////////////////////////
    // TODO
    
#ifdef ESPNOW_ENABLED
    /// ESP-NOW ///////////////////////////
    
    uint8_t ESPNOW_RECEIVER[6] = {ESPNOW_LOG_RECEIVER};
    //uint8_t ESPNOW_RECEIVER[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    esp_now_send(ESPNOW_RECEIVER, (uint8_t *)fullMsg.c_str(), fullMsg.length()+1); // +1 per il terminatore null
    // ignoro l'errore di invio, cosa faccio, ricorsione infinita?
    ///////////////////////////////////////

#endif
}


