// Horloge du jeu : RTC PCF85063 de la carte Waveshare, via la bibliothèque RTC_NXP_Arduino
// (teddokano, classe PCF85063A, même carte de registres que le PCF85063 de la carte).
//
// Utilisation de la bibliothèque :
//  - ping()            : présence du RTC sur le bus I2C ;
//  - set(struct tm*)   : écriture de l'heure (STOP levé pendant l'écriture, jour de la
//                        semaine calculé par la bibliothèque, drapeau OS effacé) ;
//  - reg_r() / reg_w() : accès registres (I2C_device), qui renvoient un compte rendu.
// time() de la bibliothèque n'est PAS utilisée pour la lecture : elle ne masque pas le
// drapeau OS (bit 7 des secondes) et ne signale pas les échecs I2C (elle convertirait alors
// un tampon non initialisé). La lecture se fait donc en une rafale de 7 registres avec
// reg_r(), contrôlée, comme dans le correctif RTC précédent.
//
// Le bus I2C (Wire, broches détectées automatiquement) est démarré par board::begin(),
// appelé avant rtc::begin().
#include "rtc_clock.h"
#include <Arduino.h>
#include <Wire.h>
#include <time.h>
#include <RTC_NXP.h>
#include "board_waveshare.h"   // WS_ADDR_PCF85063

namespace rtc {
namespace {
PCF85063A dev(Wire, WS_ADDR_PCF85063);
constexpr uint8_t CTRL1_STOP = 0x20;   // Control_1 bit 5 : horloge arrêtée

bool present = false;      // RTC détecté au démarrage
bool oscStopped = false;   // drapeau OS vu à la dernière lecture I2C réussie

uint32_t cachedEpoch = 0, cachedAt = 0;
bool invalid = false;

uint8_t bcd(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }

uint32_t toEpoch(struct tm t) {
  t.tm_isdst = 0;
  return (uint32_t)mktime(&t);   // TZ non défini -> UTC = heure locale du RTC
}

bool inRange(const struct tm& t) { return t.tm_year + 1900 >= 2024 && t.tm_year + 1900 < 2100; }

// Lecture des registres Seconds..Years en une rafale. false si échec I2C OU drapeau OS levé
// (oscStopped dit lequel).
bool devRead(struct tm& t) {
  oscStopped = false;
  if (!present) return false;
  uint8_t b[7];
  if (dev.reg_r(PCF85063A::Seconds, b, sizeof b) != (int)sizeof b) return false;
  oscStopped = (b[0] & 0x80) != 0;
  if (oscStopped) return false;   // OS : oscillateur arrêté, heure invalide
  t = {};
  t.tm_sec = bcd(b[0] & 0x7F);
  t.tm_min = bcd(b[1] & 0x7F);
  t.tm_hour = bcd(b[2] & 0x3F);
  t.tm_mday = bcd(b[3] & 0x3F);
  t.tm_wday = b[4] & 0x07;
  t.tm_mon = bcd(b[5] & 0x1F) - 1;
  t.tm_year = bcd(b[6]) + 100;
  return true;
}

// Une lecture : true si le RTC a rendu une date plausible (OS non levé, année 2024..2099).
bool tryRead(struct tm& t) { return devRead(t) && inRange(t); }

// Lecture d'un registre de contrôle avec quelques essais.
bool readCtrl1(uint8_t& v, int tries) {
  for (int i = 0; i < tries; ++i) {
    if (i) delay(5);
    if (dev.reg_r(PCF85063A::Control_1, &v, 1) == 1) return true;
  }
  return false;
}

// Écriture vers le RTC avec set() de la bibliothèque, puis contrôle (set() ne renvoie aucun
// compte rendu) : bit STOP bien retombé, Control_1 inchangé par ailleurs.
void writeRtc(const struct tm& in) {
  if (!present) return;
  // set() fait une lecture-modification-écriture de Control_1 sans contrôle : si la lecture
  // échouait, il écrirait 0x00 dans tout le registre. On lit d'abord la valeur à conserver.
  uint8_t c1;
  if (!readCtrl1(c1, 3)) return;
  const uint8_t c1Want = c1 & ~CTRL1_STOP;
  struct tm t = in;
  t.tm_isdst = 0;
  dev.set(&t);   // normalise t (mktime) : t est une copie

  uint8_t c1After = 0;
  const bool c1Read = readCtrl1(c1After, 3);
  if (!c1Read || c1After != c1Want)     // ex. STOP resté à 1 : l'horloge serait arrêtée
    dev.reg_w(PCF85063A::Control_1, c1Want);
}

void readRtc() {
  struct tm t;
  if (tryRead(t)) {
    cachedEpoch = toEpoch(t);
  } else {
    // Échec en cours de fonctionnement : jamais d'écriture ici, l'heure continue
    // d'avancer avec millis() jusqu'à la prochaine lecture réussie.
    invalid = true;
    cachedEpoch += (millis() - cachedAt) / 1000;
    cachedAt += ((millis() - cachedAt) / 1000) * 1000;
    return;
  }
  cachedAt = millis();
}

// Détection du RTC et remise en marche si le bit STOP est resté actif
// (anciennement dans board::begin()).
void detect() {
  // Plusieurs essais (comme le tactile) : un seul NACK ne doit pas désactiver le RTC.
  for (int i = 0; i < 5 && !present; ++i) {
    present = dev.ping();
    if (!present) delay(50);
  }
  if (!present) return;
  uint8_t c1;
  if (readCtrl1(c1, 5) && (c1 & CTRL1_STOP))   // bit STOP : horloge arrêtée -> remise en marche
    dev.reg_w(PCF85063A::Control_1, (uint8_t)(c1 & ~CTRL1_STOP));
}
}  // namespace

// Démarrage : jusqu'à 5 lectures espacées de 50 ms. La valeur par défaut n'est écrite que
// si le RTC est réellement invalide (OS levé, date hors plage, ou 5 échecs consécutifs).
void begin() {
  detect();
  struct tm t = {};
  bool ok = false;
  for (int i = 0; i < 5 && present; ++i) {
    if (i) delay(50);
    const bool got = devRead(t);
    if (got && inRange(t)) { ok = true; break; }
    if (!got && oscStopped) break;                  // OS levé : inutile d'insister
  }
  if (ok) {
    cachedEpoch = toEpoch(t);
    cachedAt = millis();
    return;
  }
  invalid = true;
  struct tm def = {};   // valeur par défaut : 2026-01-01 12:00 (jeudi)
  def.tm_year = 2026 - 1900;
  def.tm_mon = 0;
  def.tm_mday = 1;
  def.tm_hour = 12;
  writeRtc(def);
  cachedEpoch = toEpoch(def);
  cachedAt = millis();
}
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
  t.tm_hour = h;
  t.tm_min = m;
  t.tm_sec = 0;
  writeRtc(t);
  invalid = false;
  cachedEpoch = toEpoch(t);
  cachedAt = millis();
}

uint8_t daysInMonth(uint16_t year, uint8_t month) {
  static const uint8_t D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) return 31;
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return (month == 2 && leap) ? 29 : D[month - 1];
}

// Même mécanisme que setTime() : struct tm -> RTC (set() de la bibliothèque, qui calcule le
// jour de la semaine), puis cache mis à jour avec toEpoch().
void setDateTime(uint16_t year, uint8_t month, uint8_t day, uint8_t h, uint8_t m) {
  struct tm t = {};
  t.tm_year = year - 1900;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = h;
  t.tm_min = m;
  t.tm_sec = 0;
  writeRtc(t);
  invalid = false;
  cachedEpoch = toEpoch(t);
  cachedAt = millis();
}
}  // namespace rtc
