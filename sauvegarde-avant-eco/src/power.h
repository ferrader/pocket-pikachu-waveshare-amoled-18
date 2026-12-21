#pragma once
#include <stdint.h>

// Économie de batterie (V7) : fréquence du processeur, cadence de lecture des entrées
// et alimentation de l'ampli du haut-parleur. Aucun light sleep / deep sleep : le
// podomètre (échantillonnage IMU à 100 Hz) et la détection de l'alarme tournent
// en permanence dans loop(), exactement comme en V6.
namespace power {
void begin();

// Fréquence CPU. setLowPower(true) : 80 MHz (écran en veille) ; false : 240 MHz.
// À 80 MHz le bus APB reste à 80 MHz : I2C (IMU, RTC, PMU, tactile), UART, QSPI et
// millis() gardent exactement les mêmes horloges.
void setLowPower(bool low);
bool isLowPower();

// Faut-il lire les entrées (input::update()) à ce tour de loop() ?
// Toujours vrai écran allumé ; écran en veille : toutes les INPUT_SLEEP_POLL_MS, ou
// immédiatement si le contrôleur tactile signale un doigt posé (broche INT).
bool inputDue(bool screenAsleep);

// Haut-parleur : allume l'ampli si besoin puis joue le bip (non bloquant).
void tone(uint16_t freq, uint32_t ms);
void stopSound();   // coupe le son en cours (l'ampli sera coupé par loop() ensuite)
void loop();        // coupe l'ampli après SPK_IDLE_OFF_MS de silence
}
