#pragma once
/** Gestione del logging
 * 
 * I log vengono inviati via seriale, via websocket e via ESP-NOW.
 * 
 */

 
#include <Arduino.h>

 enum logLevel {
  LOG_DEFAULT = 0,
  LOG_ERROR = 1,
  LOG_WARN = 2,
  LOG_INFO = 3,
  LOG_DEBUG = 4,
  LOG_VERBOSE = 5
};

void logger(logLevel level, const String message);