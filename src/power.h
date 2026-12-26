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
// V8 : eco = true -> écran allumé, lecture toutes les ECO_INPUT_POLL_MS (immédiate si doigt
// posé / BOOT appuyé). eco = false -> comportement V7 (chaque tour écran allumé).
bool inputDue(bool screenAsleep, bool eco = false);

// V8 : pause de fin de loop().
//  - eco = false : delay(1) (V7) ;
//  - eco = true, lightSleepOk = false : delay(ECO_LOOP_MS) ;
//  - eco = true, lightSleepOk = true (écran éteint, rien en cours côté jeu) : light sleep
//    jusqu'au prochain échantillon du podomètre (<= ECO_SLEEP_MAX_MS) si l'appareil est
//    sur batterie (ni VBUS ni hôte USB), aucun son en cours, aucun doigt posé, BOOT relâché.
//    Réveil anticipé par la broche INT du tactile ou par BOOT. Sinon simple delay.
// V9 : screenAsleep indique l'état de l'écran ; écran allumé, le light sleep n'est tenté que si
// ECO_LIGHT_SLEEP_SCREEN_ON (sinon delay(ECO_LOOP_MS) comme en V8).
void idle(bool eco, bool lightSleepOk, bool screenAsleep);

// Statistiques (console série « d ») : nombre de light sleeps et temps total passé dedans.
uint32_t lightSleepCount();
uint32_t lightSleepMs();

// Haut-parleur : allume l'ampli si besoin puis joue le bip (non bloquant).
void tone(uint16_t freq, uint32_t ms);
// Sonnerie : allume l'ampli si besoin puis lit le tampon PCM (non bloquant, voir
// board::audioPlayPcm()).
void playPcm(const uint8_t* data, uint32_t len, uint16_t rate, bool loop);
void stopSound();   // coupe le son en cours (l'ampli sera coupé par loop() ensuite)
void loop();        // coupe l'ampli après SPK_IDLE_OFF_MS de silence

// ---- État de charge (AXP2101, voir board::pmuStatus1/2) ----
// Chaque appel fait une lecture I2C (quelques dizaines de µs) : ne pas appeler à chaque tour.
bool pmuAvailable();     // AXP2101 détecté et lisible
bool isCharging();       // courant batterie entrant (registre 0x01 bits 6:5 = 01)
bool isBatteryFull();    // chargeur dans l'état « charge terminée » (registre 0x01 bits 2:0 = 4)
bool isUsbPresent();     // VBUS présent (registre 0x00 bit 5) ; false si PMU illisible
bool isBatteryPresent(); // batterie détectée (registre 0x00 bit 3) ; false si PMU illisible
// Niveau de la jauge (board::batteryLevel(), registre 0xA4) : 0..100, -1 si PMU illisible
// ou pas de batterie.
int batteryLevel();
}
