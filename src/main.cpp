// Pocket Pikachu V2 pour Waveshare ESP32-S3-Touch-AMOLED-1.8 - boucle principale non bloquante.
// (V2 : copie de la V1 Waveshare, comportement identique ; voir CHANGELOG.md)
// (portage de la version M5Stack Core2 V7 ; matériel isolé dans board_waveshare.*)
// Portage personnel de https://github.com/Alberto-rp/Pocket-pikachu-emulator
#include <Arduino.h>
#include "board_waveshare.h"
#include "config.h"
#include "display.h"
#include "input.h"
#include "pedometer.h"
#include "pet.h"
#include "power.h"
#include "rtc_clock.h"
#include "storage.h"
#include "wifi_config.h"

void setup() {
  board::begin();             // I2C, écran AMOLED, tactile, PMU, IMU, audio
  board::audioSetVolume(SPEAKER_VOLUME);
  lcd::begin();
  storage::begin();
  lcd::setDarkTheme(storage::d.darkTheme);   // thème choisi (page THEME) : pas de flash vert au démarrage
  rtc::begin();               // RTC PCF85063 (RTC_NXP_Arduino), après board::begin() (bus I2C)
  pedometer::begin();
  input::begin();
  power::begin();   // V7 : CPU à 240 MHz, repère la broche INT du tactile
  pet::begin(rtc::wasInvalid());
}

static uint32_t lastActivity = 0;   // V8 : dernier contact (doigt / BOOT / évènement)

void loop() {
  const bool eco = storage::d.eco;   // V8 : page ECO des réglages
  // Thème de couleurs choisi dans la page THEME des réglages (Color / Dark), indépendant du
  // mode ÉCO ; bascule immédiate (redessin complet). V9 : podomètre à 50 Hz écran éteint
  // en mode ÉCO (moins de réveils du light sleep).
  lcd::setDarkTheme(storage::d.darkTheme);
  pedometer::setSlow(eco && lcd::isAsleep());
  // V7 : écran en veille, la lecture I2C du tactile n'est faite que toutes les
  // INPUT_SLEEP_POLL_MS, ou tout de suite si un doigt est posé (broche INT du tactile)
  // ou si BOOT est appuyé : aucun appui de réveil n'est perdu.
  // V8 (ÉCO) : écran allumé, lecture toutes les ECO_INPUT_POLL_MS (même règle d'immédiateté).
  const bool readInputs = power::inputDue(lcd::isAsleep(), eco);
  rtc::loop();        // RTC relue chaque seconde, quelle que soit la fréquence CPU

  // Entrées lues une seule fois par tour, puis au plus UN évènement
  // traité par tour : pas de boucle qui pourrait ne jamais se terminer. La file interne
  // (8 places) se vide au fil des tours suivants.
  if (readInputs) input::update();
  // V8 : activité = doigt posé, BOOT appuyé, évènement en file.
  // Écran éteint ou alarme qui sonne : le compteur repart, pour qu'un réveil (appui, alarme,
  // RESET) commence toujours en pleine luminosité. Le contact rétablit la luminosité AVANT
  // de traiter l'évènement, qui est ensuite traité normalement (rien n'est avalé).
  if (input::busy() || lcd::isAsleep() || pet::isRinging()) lastActivity = millis();
  if (lcd::isDimmed() && (!eco || millis() - lastActivity < ECO_DIM_AFTER_MS)) {
    lcd::setDimmed(false);
    power::setLowPower(lcd::isAsleep());
  }
  Ev e = input::poll();
  if (e != Ev::NONE) pet::onEvent(e);
  if (pedometer::poll()) pet::onStep();

  pet::loop();        // alarme vérifiée ici à chaque tour, écran allumé ou non
  storage::loop();
  power::loop();      // V7 : coupe l'ampli après SPK_IDLE_OFF_MS de silence
  wifi_config::loop(); // Wi-Fi selon la présence USB (non bloquant, voir wifi_config.h)
  lcd::setWifi(wifi_config::staConnected());   // icône dessinée au prochain present() si l'état change
  lcd::setWifiAp(wifi_config::apActive());     // icône point d'accès, même zone

  // V8 (ÉCO) : écran allumé sans contact depuis ECO_DIM_AFTER_MS -> luminosité réduite.
  if (eco && !lcd::isAsleep() && !lcd::isDimmed() && millis() - lastActivity >= ECO_DIM_AFTER_MS)
    lcd::setDimmed(true);

  // V7 : 80 MHz tant que l'écran est en veille, 240 MHz sinon (le réveil remonte déjà
  // la fréquence dans lcd::setBacklight(true), avant tout redessin ou bip).
  // V8 (ÉCO) : 80 MHz aussi pendant l'assombrissement (personne n'interagit) ; animations
  // et bips continuent (QSPI, I2C et I2S gardent leurs horloges APB).
  power::setLowPower(lcd::isAsleep() || (eco && lcd::isDimmed()));

  // Pause de fin de boucle : V7 delay(1) ; ÉCO : delay(ECO_LOOP_MS) écran allumé, light sleep
  // écran éteint quand rien n'est en cours (appui, alarme).
  // V9 : écran allumé aussi (ECO_LIGHT_SLEEP_SCREEN_ON, vérifié dans power::idle()).
  const bool lightSleepOk = !pet::isRinging() && !input::busy() &&
                            !wifi_config::active();   // radio allumée : pas de light sleep
  power::idle(eco, lightSleepOk, lcd::isAsleep());
}
