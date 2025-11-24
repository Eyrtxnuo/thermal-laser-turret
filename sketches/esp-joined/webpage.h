#pragma once

#include <Arduino.h>


extern const char *html PROGMEM;
extern const char *utilsjs PROGMEM;
extern const char *csspage PROGMEM;
extern const char *serialPage PROGMEM;

// Bootstrap! (Bootstrap 5.3.8, files bootstrap.min.css e bootstrap.bundle.min.js compressi con gzip e salvati come array di byte)
extern const uint8_t bootstrap_css_gz[32912];  // bootstrap.min.css
extern const uint8_t bootstrap_bundle_js_gz[23743];  // bootstrap.bundle.min.js
// per permettere a bootstrap di stare nella memoria flash i file sono compressi: da 378.382 a 56.655 byte
