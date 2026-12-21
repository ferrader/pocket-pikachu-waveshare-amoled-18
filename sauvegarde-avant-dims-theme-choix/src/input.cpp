// Entrées Waveshare AMOLED 1,8" : pas de boutons A/B/C physiques.
//  - Écran tactile (FT3168) : tiers gauche = A, centre = B, tiers droit = C.
//    Appui court = clic, appui >= HOLD_MS sans bouger = appui long (une fois, doigt posé),
//    glissé >= FLICK_PX = pas simulé (STEP_SIM, ancien geste « flick »).
//  - Bouton BOOT (GPIO0) : clic = B (valider), appui long = B_LONG.
//  - BOOT + doigt posé sur l'écran maintenus RESET_COMBO_MS = RESET (ancien combo A + C).
#include "input.h"
#include <Arduino.h>
#include "board_waveshare.h"
#include "config.h"

namespace input {
namespace {
Ev q[8];
uint8_t qh = 0, qt = 0;

void push(Ev e) {
  uint8_t n = (qt + 1) & 7;
  if (n == qh) return;   // file pleine
  q[qt] = e;
  qt = n;
}

// Tactile
bool tDown = false, tHoldFired = false, tMoved = false;
int16_t tX0 = 0, tY0 = 0, tX = 0, tY = 0;
uint32_t tStart = 0;

// Bouton BOOT (anti-rebond simple)
bool bDown = false, bHoldFired = false;
uint32_t bStart = 0, bChangeAt = 0;
bool bRaw = false;

// Combo RESET
bool comboActive = false, comboFired = false;
uint32_t comboStart = 0;

Ev zoneEv(int x, bool lng) {
  const int w = board::gfx() ? board::gfx()->width() : WS_LCD_W;
  int zone = x < w / 3 ? 0 : (x < 2 * w / 3 ? 1 : 2);
  if (lng) return zone == 0 ? Ev::A_LONG : zone == 1 ? Ev::B_LONG : Ev::C_LONG;
  return zone == 0 ? Ev::A : zone == 1 ? Ev::B : Ev::C;
}
}  // namespace

void begin() {}

void inject(Ev e) { push(e); }

void update() {
  const uint32_t now = millis();

  // ---- lecture brute ----
  int16_t x, y;
  const bool touching = board::touchRead(x, y);
  const bool raw = board::bootPressed();
  if (raw != bRaw) { bRaw = raw; bChangeAt = now; }
  const bool bootNow = (now - bChangeAt >= 20) ? bRaw : bDown;   // 20 ms d'anti-rebond

  // ---- combo RESET : BOOT + doigt ----
  if (touching && bootNow) {
    if (!comboActive) { comboActive = true; comboStart = now; comboFired = false; }
    if (!comboFired && now - comboStart > RESET_COMBO_MS) { comboFired = true; push(Ev::RESET); }
  } else if (comboActive && !touching && !bootNow) {
    comboActive = false;
    // les appuis en cours sont abandonnés (aucun clic généré au relâchement)
    tHoldFired = true;
    bHoldFired = true;
  }

  // ---- tactile ----
  if (touching) {
    if (!tDown) {
      tDown = true; tHoldFired = comboActive; tMoved = false;
      tX0 = tX = x; tY0 = tY = y; tStart = now;
    } else {
      tX = x; tY = y;
      if (abs(tX - tX0) >= FLICK_PX || abs(tY - tY0) >= FLICK_PX) tMoved = true;
    }
    if (!comboActive && !tHoldFired && !tMoved && now - tStart >= HOLD_MS) {
      tHoldFired = true;
      push(zoneEv(tX0, true));
    }
  } else if (tDown) {
    tDown = false;
    if (!comboActive && !tHoldFired) {
      if (tMoved) push(Ev::STEP_SIM);
      else push(zoneEv(tX0, false));
    }
  }

  // ---- bouton BOOT ----
  if (bootNow && !bDown) {
    bDown = true; bStart = now; bHoldFired = comboActive;
  } else if (bootNow && bDown) {
    if (!comboActive && !bHoldFired && now - bStart >= HOLD_MS) { bHoldFired = true; push(Ev::B_LONG); }
  } else if (!bootNow && bDown) {
    bDown = false;
    if (!comboActive && !bHoldFired) push(Ev::B);
  }
}

bool busy() { return tDown || bDown || bRaw || qh != qt; }

Ev poll() {
  if (qh == qt) return Ev::NONE;
  Ev e = q[qh];
  qh = (qh + 1) & 7;
  return e;
}
}  // namespace input
