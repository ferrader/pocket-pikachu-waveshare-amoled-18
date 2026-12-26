#include "power.h"
#include <Arduino.h>
#include "board_waveshare.h"
#include "config.h"
#include "pedometer.h"
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <esp_timer.h>

namespace power {
namespace {
bool lowPower = false;
uint32_t lastInputAt = 0;     // dernière lecture des entrées (millis)
uint32_t soundEndAt = 0;      // fin prévue du dernier bip (millis)

// V8 : light sleep
bool wakeGpioOk = false;      // réveil par INT tactile / BOOT configuré
bool vbusCached = true;       // USB présent (relu toutes les ECO_VBUS_CHECK_MS)
uint32_t vbusReadAt = 0;
bool vbusRead = false;
uint32_t lsCount = 0;
uint64_t lsUs = 0;

bool onUsbPower() {
  // Hôte USB actif (trames SOF) : jamais de light sleep (console / téléversement).
  if (HWCDC::isPlugged()) return true;
  const uint32_t now = millis();
  if (!vbusRead || now - vbusReadAt >= ECO_VBUS_CHECK_MS) {
    vbusRead = true;
    vbusReadAt = now;
    vbusCached = board::vbusPresent();
  }
  return vbusCached;
}

bool lightSleep(uint32_t ms) {
  if (esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000ULL) != ESP_OK) return false;
  const int64_t t0 = esp_timer_get_time();
  const bool ok = esp_light_sleep_start() == ESP_OK;
  if (ok) { ++lsCount; lsUs += (uint64_t)(esp_timer_get_time() - t0); }
  return ok;
}
}

void begin() {
  // FT3168 configuré en mode « polling » par board::begin() : sa broche INT (GPIO21)
  // reste basse tant qu'un doigt est posé. La lire ne coûte qu'un accès registre, sans
  // I2C : on s'en sert pour ne rater aucun appui pendant la veille.
  setLowPower(false);
  // V8 : sources de réveil du light sleep (niveau bas : doigt posé / BOOT appuyé). Seul le
  // type d'interruption de la broche change ; aucune ISR n'est activée, digitalRead() inchangé.
  bool ok = gpio_wakeup_enable((gpio_num_t)WS_PIN_BTN_BOOT, GPIO_INTR_LOW_LEVEL) == ESP_OK;
  if (board::touchEnabled())
    ok = ok && gpio_wakeup_enable((gpio_num_t)WS_PIN_TP_INT, GPIO_INTR_LOW_LEVEL) == ESP_OK;
  wakeGpioOk = ok && esp_sleep_enable_gpio_wakeup() == ESP_OK;
}

void setLowPower(bool low) {
  if (low == lowPower) return;
  // 80 MHz : plus basse fréquence où le bus APB reste à 80 MHz (I2C, UART, SPI/QSPI
  // gardent leurs horloges). setCpuFrequencyMhz() recale aussi le tick FreeRTOS.
  if (setCpuFrequencyMhz(low ? CPU_MHZ_SLEEP : CPU_MHZ_ACTIVE)) lowPower = low;
}

bool isLowPower() { return lowPower; }

bool inputDue(bool screenAsleep, bool eco) {
  const uint32_t now = millis();
  if (!screenAsleep && !eco) { lastInputAt = now; return true; }   // V7 : chaque tour
  // Doigt posé (INT basse) ou BOOT appuyé : lecture immédiate et à chaque tour.
  if (board::touchIntActive() || board::bootPressed()) { lastInputAt = now; return true; }
  const uint32_t period = screenAsleep ? INPUT_SLEEP_POLL_MS : ECO_INPUT_POLL_MS;
  if (now - lastInputAt >= period) { lastInputAt = now; return true; }
  return false;
}

void idle(bool eco, bool lightSleepOk, bool screenAsleep) {
  if (!eco) { delay(1); return; }   // V7
  // Pause quand le matériel empêche le light sleep (USB, son, contact) : delay(1) écran éteint
  // comme en V8 (cadence du podomètre et des entrées préservée), delay(ECO_LOOP_MS) écran allumé.
  const uint32_t fallbackMs = screenAsleep ? 1 : ECO_LOOP_MS;
  // V9 : light sleep aussi écran allumé si ECO_LIGHT_SLEEP_SCREEN_ON (l'AMOLED garde son image).
  const bool allowed = ECO_LIGHT_SLEEP && wakeGpioOk && (screenAsleep || ECO_LIGHT_SLEEP_SCREEN_ON);
  if (!lightSleepOk || !allowed) { delay(ECO_LOOP_MS); return; }   // V8
  // Conditions matérielles : son terminé et ampli coupé, aucun contact, sur batterie.
  if (board::audioPlaying() || board::audioAmpIsOn() || board::touchIntActive() ||
      board::bootPressed() || onUsbPower()) {
    delay(fallbackMs);
    return;
  }
  uint32_t ms = pedometer::msUntilNextSample();
  if (ms > ECO_SLEEP_MAX_MS) ms = ECO_SLEEP_MAX_MS;
  if (ms < 2 || !lightSleep(ms)) delay(1);   // trop court pour valoir un light sleep
}

uint32_t lightSleepCount() { return lsCount; }
uint32_t lightSleepMs() { return (uint32_t)(lsUs / 1000ULL); }

void tone(uint16_t freq, uint32_t ms) {
  if (!board::audioEnabled()) return;
  board::audioAmpOn();          // l'ampli est coupé entre les bips (économie)
  board::audioTone(freq, ms);
  soundEndAt = millis() + ms;
}

void playPcm(const uint8_t* data, uint32_t len, uint16_t rate, bool loop) {
  if (!board::audioEnabled()) return;
  board::audioAmpOn();
  board::audioPlayPcm(data, len, rate, loop);
  soundEndAt = millis();   // ampli coupé SPK_IDLE_OFF_MS après la fin (lecture non répétée)
}

void stopSound() { board::audioStop(); }

void loop() {
  // Coupe l'ampli après SPK_IDLE_OFF_MS sans son (évite de le basculer entre deux bips
  // rapprochés et laisse le tampon DMA se vider).
  if (board::audioAmpIsOn() && !board::audioPlaying() &&
      (int32_t)(millis() - soundEndAt) >= (int32_t)SPK_IDLE_OFF_MS) {
    board::audioAmpOff();
  }
}

// ---- État de charge (AXP2101) ----
bool pmuAvailable() { return board::pmuStatus1() >= 0; }

bool isCharging() {
  const int s = board::pmuStatus2();
  return s >= 0 && ((s >> 5) & 0x03) == 0x01;
}

bool isBatteryFull() {
  const int s = board::pmuStatus2();
  return s >= 0 && (s & 0x07) == 0x04;
}

bool isUsbPresent() {
  const int s = board::pmuStatus1();
  return s >= 0 && (s & 0x20);
}

bool isBatteryPresent() {
  const int s = board::pmuStatus1();
  return s >= 0 && (s & 0x08);
}

int batteryLevel() { return board::batteryLevel(); }

}  // namespace power
