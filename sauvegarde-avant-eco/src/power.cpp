#include "power.h"
#include <Arduino.h>
#include "board_waveshare.h"
#include "config.h"

namespace power {
namespace {
bool lowPower = false;
uint32_t lastInputAt = 0;     // dernière lecture des entrées (millis)
uint32_t soundEndAt = 0;      // fin prévue du dernier bip (millis)
}

void begin() {
  // FT3168 configuré en mode « polling » par board::begin() : sa broche INT (GPIO21)
  // reste basse tant qu'un doigt est posé. La lire ne coûte qu'un accès registre, sans
  // I2C : on s'en sert pour ne rater aucun appui pendant la veille.
  setLowPower(false);
}

void setLowPower(bool low) {
  if (low == lowPower) return;
  // 80 MHz : plus basse fréquence où le bus APB reste à 80 MHz (I2C, UART, SPI/QSPI
  // gardent leurs horloges). setCpuFrequencyMhz() recale aussi le tick FreeRTOS.
  if (setCpuFrequencyMhz(low ? CPU_MHZ_SLEEP : CPU_MHZ_ACTIVE)) lowPower = low;
}

bool isLowPower() { return lowPower; }

bool inputDue(bool screenAsleep) {
  const uint32_t now = millis();
  if (!screenAsleep) { lastInputAt = now; return true; }   // cadence normale : chaque tour
  // Doigt posé (INT basse) ou BOOT appuyé : lecture immédiate et à chaque tour.
  if (board::touchIntActive() || board::bootPressed()) { lastInputAt = now; return true; }
  if (now - lastInputAt >= INPUT_SLEEP_POLL_MS) { lastInputAt = now; return true; }
  return false;
}

void tone(uint16_t freq, uint32_t ms) {
  if (!board::audioEnabled()) return;
  board::audioAmpOn();          // l'ampli est coupé entre les bips (économie)
  board::audioTone(freq, ms);
  soundEndAt = millis() + ms;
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
}  // namespace power
