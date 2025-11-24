#include "logger.h"
#include "environment.h"
#include <esp_now.h>

#define MAX_HEADER_SIZE 25
#define MAX_LOG_MESSAGE_SIZE 8192

AsyncWebSocket *websocket = nullptr;
uint8_t *header[MAX_HEADER_SIZE]; // max header size
int hlen = 0;

void logger(logLevel level, const String message)
{

  String prefix;
  switch (level)
  {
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
  if (Serial)
    Serial.println(fullMsg);

  /// WebSocket /////////////////////////
  if (websocket != nullptr && websocket->count() > 0)
  {
    static char logBuf[MAX_LOG_MESSAGE_SIZE];                                            // buffer statico per evitare frammentazione heap
    memcpy(logBuf, header, hlen);                                                        // copia l'header
    int msgLen = min(fullMsg.length(), (unsigned int)(MAX_LOG_MESSAGE_SIZE - hlen - 1)); // calcola la lunghezza del messaggio da copiare, lascia spazio per il terminatore null
    memcpy(logBuf + hlen, fullMsg.c_str(), msgLen);                                      // copia il messaggio
    logBuf[hlen + msgLen] = '\0';                                                        // aggiunge il terminatore null

    websocket->binaryAll((uint8_t *)logBuf, hlen + msgLen + 1); // broadcast
  }

  /// ESP-NOW ///////////////////////////
#if defined(ESPNOW_ENABLED) && defined(ESPNOW_LOG_RECEIVER) && defined(ESPNOW_LOG_ENABLED) && ESPNOW_ENABLED && ESPNOW_LOG_ENABLED
  if (level != LOG_VERBOSE)
  {
    uint8_t ESPNOW_RECEIVER[6] = {ESPNOW_LOG_RECEIVER};
    // uint8_t ESPNOW_RECEIVER[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    esp_now_send(ESPNOW_RECEIVER, (uint8_t *)fullMsg.c_str(), fullMsg.length() + 1); // +1 per il terminatore null
                                                                                     // ignoro l'errore di invio, impossibile gestire.
  }
#endif
  ///////////////////////////////////////
}

void registerWs(AsyncWebSocket *ws, uint8_t *header_array, int header_len)
{
  if (header_len > MAX_HEADER_SIZE)
  {
    header_len = MAX_HEADER_SIZE; // Truncate if header is too large
  }
  websocket = ws;
  hlen = header_len;
  memcpy(header, header_array, header_len * sizeof(uint8_t));
}
