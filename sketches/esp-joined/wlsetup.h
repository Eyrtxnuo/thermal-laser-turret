/**
 * Setup della parte Wireless della scheda.
 */

#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include "neopixel.h"


void setupWireless();

void ESPNOW_onDataReceived(std::function<void(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len)> callable);
    