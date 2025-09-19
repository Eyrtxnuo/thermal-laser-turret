/**
 * Setup della parte Wireless della scheda.
 */

#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include "neopixel.h"

typedef struct espnow_message {
    byte cmdType;
    union{
        byte movement; // type = 1 movimento
        byte fire; // type = 2  stato spari
        bool autoaim; //type = 3 stato autoaim
    };
} espnow_message;

void setupWireless();

void ESPNOW_onDataReceived(std::function<void(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len)> callable);
    