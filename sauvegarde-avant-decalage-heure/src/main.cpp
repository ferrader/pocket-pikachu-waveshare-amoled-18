// Pocket Pikachu pour Waveshare ESP32-S3-Touch-AMOLED-1.8 - boucle principale non bloquante.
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

// Console série (115200) pour tester sans marcher :
//   s        : un pas          w : 25 pas espacés de 300 ms (marche)
//   a b c    : zones A/B/C     A B C : appuis longs
//   t1830    : règle l'heure à 18:30
//   d        : état courant    r : RESET (comme le bouton reset)
static uint16_t simSteps = 0;
static uint32_t simNext = 0;

static void serialConsole() {
  static char line[16];
  static uint8_t len = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch != '\n' && ch != '\r') { if (len < sizeof(line) - 1) line[len++] = ch; continue; }
    line[len] = 0;
    if (len == 0) continue;
    switch (line[0]) {
      case 's': pet::onStep(); break;
      case 'w': simSteps = 25; break;
      case 'a': input::inject(Ev::A); break;
      case 'b': input::inject(Ev::B); break;
      case 'c': input::inject(Ev::C); break;
      case 'A': input::inject(Ev::A_LONG); break;
      case 'B': input::inject(Ev::B_LONG); break;
      case 'C': input::inject(Ev::C_LONG); break;
      case 'r': input::inject(Ev::RESET); break;
      case 't':
        if (len == 5) {
          int h = (line[1] - '0') * 10 + (line[2] - '0'), m = (line[3] - '0') * 10 + (line[4] - '0');
          if (h >= 0 && h < 24 && m >= 0 && m < 60) rtc::setTime(h, m);
        }
        break;
      case 'd': {
        auto& d = storage::d;
        Serial.printf("[%02u:%02u] %s steps=%ld total=%ld watts=%ld friend=%ld r150=%d r300=%d r450=%d\n",
                      rtc::hour(), rtc::minute(), pet::statusName(), (long)d.steps, (long)d.totalSteps,
                      (long)d.watts, (long)d.friendship, d.reach150, d.reach300, d.reach450);
        Serial.printf("eco=%d cpu=%luMHz dim=%d asleep=%d lightSleep=%lu (%lu ms) uptime=%lu ms\n",
                      d.eco, (unsigned long)getCpuFrequencyMhz(), lcd::isDimmed(), lcd::isAsleep(),
                      (unsigned long)power::lightSleepCount(), (unsigned long)power::lightSleepMs(),
                      (unsigned long)millis());
        break;
      }
    }
    len = 0;
  }
}

void setup() {
  Serial.begin(115200);       // USB CDC natif (ARDUINO_USB_CDC_ON_BOOT=1)
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 1500) delay(10);   // laisse le temps au port de s'ouvrir
  board::begin();             // I2C, écran AMOLED, tactile, PMU, IMU, RTC, audio
  board::audioSetVolume(SPEAKER_VOLUME);
  lcd::begin();
  storage::begin();
  lcd::setDarkTheme(storage::d.darkTheme);   // thème choisi (page THEME) : pas de flash vert au démarrage
  rtc::begin();
  pedometer::begin();
  input::begin();
  power::begin();   // V7 : CPU à 240 MHz, repère la broche INT du tactile
  Serial.printf("Pocket Pikachu Waveshare AMOLED 1.8 - IMU:%d RTC invalide:%d init:%d\n",
                pedometer::available(), rtc::wasInvalid(), storage::d.initDone);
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
  serialConsole();

  // Entrées lues une seule fois par tour, puis au plus UN évènement
  // traité par tour : pas de boucle qui pourrait ne jamais se terminer. La file interne
  // (8 places) se vide au fil des tours suivants.
  if (readInputs) input::update();
  // V8 : activité = doigt posé, BOOT appuyé, évènement en file (console série comprise).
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
  if (simSteps && (int32_t)(millis() - simNext) >= 0) { simSteps--; simNext = millis() + 300; pet::onStep(); }

  pet::loop();        // alarme vérifiée ici à chaque tour, écran allumé ou non
  storage::loop();
  power::loop();      // V7 : coupe l'ampli après SPK_IDLE_OFF_MS de silence

  // V8 (ÉCO) : écran allumé sans contact depuis ECO_DIM_AFTER_MS -> luminosité réduite.
  if (eco && !lcd::isAsleep() && !lcd::isDimmed() && millis() - lastActivity >= ECO_DIM_AFTER_MS)
    lcd::setDimmed(true);

  // V7 : 80 MHz tant que l'écran est en veille, 240 MHz sinon (le réveil remonte déjà
  // la fréquence dans lcd::setBacklight(true), avant tout redessin ou bip).
  // V8 (ÉCO) : 80 MHz aussi pendant l'assombrissement (personne n'interagit) ; animations
  // et bips continuent (QSPI, I2C et I2S gardent leurs horloges APB).
  power::setLowPower(lcd::isAsleep() || (eco && lcd::isDimmed()));

  // Pause de fin de boucle : V7 delay(1) ; ÉCO : delay(ECO_LOOP_MS) écran allumé, light sleep
  // écran éteint quand rien n'est en cours (pas simulés, console, appui, alarme).
  // V9 : écran allumé aussi (ECO_LIGHT_SLEEP_SCREEN_ON, vérifié dans power::idle()).
  const bool lightSleepOk = !pet::isRinging() && !input::busy() &&
                            simSteps == 0 && !Serial.available();
  power::idle(eco, lightSleepOk, lcd::isAsleep());
}
