#pragma once
#include <stdint.h>

namespace rtc {
void begin();                 // lit le RTC ; renvoie l'heure par défaut si invalide
bool wasInvalid();            // vrai si le RTC n'était pas réglé au démarrage
void loop();                  // rafraîchit le cache (1 lecture I2C / s)
uint32_t epoch();             // secondes depuis 1970 (heure locale)
uint8_t hour();
uint8_t minute();
uint32_t day();               // epoch / 86400
void setTime(uint8_t h, uint8_t m);
}
