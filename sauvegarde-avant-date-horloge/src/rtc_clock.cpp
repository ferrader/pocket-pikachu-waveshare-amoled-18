#include "rtc_clock.h"
#include <Arduino.h>
#include <time.h>
#include "board_waveshare.h"

namespace rtc {
namespace {
uint32_t cachedEpoch = 0, cachedAt = 0;
bool invalid = false;

uint32_t toEpoch(const board::DateTime& dt) {
  struct tm t = {};
  t.tm_year = dt.year - 1900;
  t.tm_mon = dt.month - 1;
  t.tm_mday = dt.day;
  t.tm_hour = dt.hours;
  t.tm_min = dt.minutes;
  t.tm_sec = dt.seconds;
  return (uint32_t)mktime(&t);   // TZ non défini -> UTC = heure locale du RTC
}

void readRtc() {
  board::DateTime dt;
  if (board::rtcEnabled() && board::rtcGet(dt) && dt.year >= 2024 && dt.year < 2100) {
    cachedEpoch = toEpoch(dt);
  } else {
    invalid = true;
    if (cachedEpoch == 0) {   // valeur par défaut : 2026-01-01 12:00
      board::DateTime def = {2026, 1, 1, 4, 12, 0, 0};
      board::rtcSet(def);
      cachedEpoch = toEpoch(def);
    } else {
      // RTC absent / illisible : l'heure continue d'avancer avec millis()
      cachedEpoch += (millis() - cachedAt) / 1000;
      cachedAt += ((millis() - cachedAt) / 1000) * 1000;
      return;
    }
  }
  cachedAt = millis();
}
}  // namespace

void begin() { readRtc(); }
bool wasInvalid() { return invalid; }

void loop() {
  if (millis() - cachedAt >= 1000) readRtc();
}

uint32_t epoch() { return cachedEpoch + (millis() - cachedAt) / 1000; }
uint8_t hour() { return (epoch() / 3600) % 24; }
uint8_t minute() { return (epoch() / 60) % 60; }
uint32_t day() { return epoch() / 86400; }

void setTime(uint8_t h, uint8_t m) {
  time_t e = epoch();
  struct tm t;
  gmtime_r(&e, &t);
  board::DateTime dt;
  dt.year = t.tm_year + 1900;
  dt.month = t.tm_mon + 1;
  dt.day = t.tm_mday;
  dt.weekDay = t.tm_wday;
  dt.hours = h;
  dt.minutes = m;
  dt.seconds = 0;
  board::rtcSet(dt);
  invalid = false;
  cachedEpoch = toEpoch(dt);
  cachedAt = millis();
}
}  // namespace rtc
