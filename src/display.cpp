// Écran « LCD Pocket Pikachu » (grille 36 x 30) dessiné sur l'AMOLED 368 x 448.
// Tout est dessiné dans le tampon de board_waveshare (PSRAM) puis envoyé à l'écran
// par board::flush() (lignes modifiées seulement) à la fin de present().
#include "display.h"
#include <Arduino.h>
#include "anims.h"
#include "anims_color.h"
#include "anims_remaster.h"
#include "board_waveshare.h"
#include "config.h"
#include "power.h"

namespace lcd {
namespace {
uint8_t fb[ANIM_FRAME_BYTES];
uint8_t shown[ANIM_FRAME_BYTES];
// Thème Remaster : couleur de chaque pixel allumé de fb (indice de RMST_PALETTE ; 0 = couleur
// « allumé » du thème, comme le thème Original). Toujours à 0 hors thème Remaster.
static constexpr int NPIX = ANIM_W * ANIM_H;
uint8_t cb[NPIX];
uint8_t cbShown[NPIX];
bool remaster = false;
bool fullRedraw = true;
int8_t menuSel = -1, menuShown = -2;
bool menuAll = false, menuAllShown = false;
int32_t steps = -1, stepsShown = -2;
// Date de l'écran horloge (vide = masquée) ; dateShown = ce qui est réellement à l'écran.
char date[16] = "", dateShown[16] = "";

// Pourcentage de batterie (AXP2101), à côté du compteur de pas.
static constexpr uint32_t BATT_PERIOD_MS = 10000;
static constexpr int BATT_ZONE = 84;     // zone réservée en bout de bande ("100%" = 72 px en taille 3)
int32_t batt = -1, battShown = -2;
uint32_t battReadAt = 0;
bool battRead = false;
static constexpr int STRIP_TEXT_INSET = 1;

// Icône réseau « ((•)) » (station connectée ou point d'accès) : zone réservée en début de
// bande basse (portrait). En point d'accès, texte « AP » à droite de l'icône (police 6 x 8 de
// GFX Library en taille 2 : cellule de 24 x 16 px) : zone élargie à WIFI_ZONE_AP.
static constexpr int WIFI_ZONE = 40;     // x 0..39 de la bande basse (station ou aucune icône)
static constexpr int WIFI_ZONE_AP = 68;  // x 0..67 en point d'accès (texte « AP » à x 43..66)
static constexpr int WIFI_ICON = 24;     // icône 24 x 24 (x 16..39, y 399..422 ; tracé visible y 403..418)
static constexpr int WIFI_ICON_X = 16;   // à distance du coin arrondi de l'AMOLED
static constexpr int WIFI_AP_TEXT_DX = 3; // écart entre l'icône et le texte « AP »
static constexpr int WIFI_AP_TEXT_SIZE = 2; // police 6 x 8 agrandie x2 (glyphes visibles 10 x 14)
bool wifi = false, wifiAp = false;
// Icône affichée : 0 aucune, 1 station, 2 point d'accès (une seule à la fois).
uint8_t wifiIcon() { return wifiAp ? 2 : (wifi ? 1 : 0); }
uint8_t wifiShown = 0;
// Largeur de la zone réservée pour une icône donnée.
int wifiZoneW(uint8_t icon) { return icon == 2 ? WIFI_ZONE_AP : WIFI_ZONE; }

bool wantSleep = false;
bool asleep = false;
uint8_t savedBright = BRIGHT_ON;
bool dimmed = false;              // assombri par le mode ÉCO

// Image couleur du thème VColor (anims_color.h) : colorId = image à afficher (NONE = grille
// 36 x 30 normale), colorShownId = image réellement à l'écran (NONE = grille normale à l'écran).
uint16_t colorId = NONE, colorShownId = NONE;
uint8_t colorW = 0, colorH = 0, colorShownW = 0, colorShownH = 0;
// Position horizontale de l'image couleur (showColorFrameAt()) : COLOR_X_CENTER = centrée
// dans la zone de la grille (showColorFrame()), sinon bord gauche en pixels écran.
constexpr int COLOR_X_CENTER = -32768;
int colorX = COLOR_X_CENTER, colorShownX = COLOR_X_CENTER;

// Palette courante (thème d'origine ou thème sombre AMOLED du mode ÉCO)
bool dark = false;
uint16_t colBg = COL_BG, colOn = COL_PIX_ON, colOff = COL_PIX_OFF;

// Luminosité réellement envoyée à l'écran (allumé) : réglage, ou niveau assombri.
uint8_t effectiveBright() { return (dimmed && savedBright > ECO_DIM_BRIGHT) ? ECO_DIM_BRIGHT : savedBright; }
uint32_t sleptAt = 0;

int scrW = 368, scrH = 448;
int lcdScale = 10, lcdOffX = 4, lcdOffY = 74;
bool portrait = true;
int textSize = STRIP_TEXT_SIZE;   // police 6 x 8 de GFX Library, agrandie

inline Arduino_GFX* G() { return board::gfx(); }

// Rectangle plein + marquage de la zone à renvoyer à l'écran
void fill(int x, int y, int w, int h, uint16_t c) {
  G()->fillRect(x, y, w, h, c);
  board::markDirty(x, y, w, h);
}

void computeLayout() {
  scrW = G()->width();
  scrH = G()->height();
  portrait = scrH > scrW;
  lcdScale = min(scrW / ANIM_W, scrH / ANIM_H);
  lcdOffX = (scrW - ANIM_W * lcdScale) / 2;
  lcdOffY = (scrH - ANIM_H * lcdScale) / 2;
  // En paysage les marges ne font que quelques pixels : texte réduit
  textSize = portrait ? STRIP_TEXT_SIZE : 1;
}

inline bool pixOn(const uint8_t* b, int i) { return b[i >> 3] & (0x80 >> (i & 7)); }

void drawPixel(int i, bool on) {
  // cb[i] != 0 seulement en thème Remaster (pixel d'une image colorisée).
  const uint16_t c = on ? (cb[i] ? RMST_PALETTE[cb[i]] : colOn) : colOff;
  fill(lcdOffX + (i % ANIM_W) * lcdScale, lcdOffY + (i / ANIM_W) * lcdScale,
       lcdScale - 1, lcdScale - 1, c);
}

// Image couleur : pas de pixel (le plus grand qui tient dans la zone de la grille 36 x 30 :
// 9 px pour 40 x 32 en portrait), carré de pas - 1 (espace de 1 px comme drawPixel()),
// image centrée dans la zone de la grille.
int colorPitch(uint8_t w, uint8_t h) {
  const int p = min(ANIM_W * lcdScale / w, ANIM_H * lcdScale / h);
  return p < 2 ? 2 : p;
}
uint16_t colorOf(uint8_t idx) {
  if (VCOLOR_WHITE_AS_OFF && idx == ANIMC_COL_WHITE) return colOff;
  return ANIMC_PALETTE[idx & 0x03];
}
// full : zone de la grille effacée puis tous les pixels dessinés ; sinon seuls les pixels
// dont la couleur diffère de l'image affichée (colorShownId, même taille) sont redessinés.
void drawColor(bool full) {
  const uint8_t* f = animColorFrame(colorId);
  const uint8_t* old = full ? nullptr : animColorFrame(colorShownId);
  if (full) fill(lcdOffX, lcdOffY, ANIM_W * lcdScale, ANIM_H * lcdScale, colBg);
  if (!f || colorW == 0 || colorH == 0) return;
  const int p = colorPitch(colorW, colorH);
  const int ox = colorX == COLOR_X_CENTER ? lcdOffX + (ANIM_W * lcdScale - colorW * p) / 2 : colorX;
  const int oy = lcdOffY + (ANIM_H * lcdScale - colorH * p) / 2;
  // Image déplacée (showColorFrameAt()) : carrés découpés à la zone de la grille.
  const int zl = lcdOffX, zr = lcdOffX + ANIM_W * lcdScale;   // [zl, zr[
  // Image déplacée, redessin complet : quadrillage de fond fixe (carrés éteints aux positions
  // de l'image centrée) sur toute la zone, puis image par-dessus, pixels blancs transparents
  // (ils sont du même gris que le quadrillage) pour ne pas le recouvrir de carrés décalés.
  const bool moved = full && colorX != COLOR_X_CENTER;
  if (moved) {
    const int gx = lcdOffX + (ANIM_W * lcdScale - colorW * p) / 2;
    for (int y = 0; y < colorH; ++y)
      for (int x = 0; x < colorW; ++x) fill(gx + x * p, oy + y * p, p - 1, p - 1, colOff);
  }
  for (int y = 0; y < colorH; ++y)
    for (int x = 0; x < colorW; ++x) {
      const uint8_t idx = animColorIndexAt(f, colorW, x, y);
      if (old && idx == animColorIndexAt(old, colorW, x, y)) continue;
      if (moved && VCOLOR_WHITE_AS_OFF && idx == ANIMC_COL_WHITE) continue;
      const int sx = ox + x * p;
      const int x0 = sx < zl ? zl : sx, x1 = sx + p - 1 > zr ? zr : sx + p - 1;
      if (x1 > x0) fill(x0, oy + y * p, x1 - x0, p - 1, colorOf(idx));
    }
}

// Texte centré sur (cx, cy) dans la police 6 x 8 agrandie
void drawCentered(const String& s, int cx, int cy, uint16_t fg) {
  const int w = s.length() * 6 * textSize, h = 8 * textSize;
  G()->setTextSize(textSize);
  G()->setTextColor(fg, colBg);
  G()->setCursor(cx - w / 2, cy - h / 2);
  G()->print(s);
}

// Pictogrammes agrandis d'un facteur ICON_SCALE (traits épais de ICON_SCALE px)
void hLine(int x0, int x1, int y, uint16_t c) { G()->fillRect(min(x0, x1), y, abs(x1 - x0) + ICON_SCALE, ICON_SCALE, c); }
void vLine(int x, int y0, int y1, uint16_t c) { G()->fillRect(x, min(y0, y1), ICON_SCALE, abs(y1 - y0) + ICON_SCALE, c); }
void circle(int cx, int cy, int r, uint16_t c) {
  for (int t = 0; t < ICON_SCALE; ++t) G()->drawCircle(cx, cy, r * ICON_SCALE - t, c);
}

static constexpr int MENU_ICONS = 4;
void drawMenu() {
  if (portrait) fill(0, 0, scrW, lcdOffY, colBg);
  else          fill(0, 0, lcdOffX, scrH, colBg);
  const int K = ICON_SCALE;
  for (int k = 0; k < MENU_ICONS; ++k) {
    bool on = menuAll || menuSel == k;
    uint16_t c = on ? colOn : colOff;
    int cx, cy;
    if (portrait) { cx = scrW * (2 * k + 1) / (2 * MENU_ICONS); cy = lcdOffY / 2; }
    else          { cx = lcdOffX / 2; cy = scrH * (2 * k + 1) / (2 * MENU_ICONS); }
    if (k == 0) {        // horloge
      circle(cx, cy, 6, c);
      vLine(cx, cy, cy - 4 * K, c);
      hLine(cx, cx + 3 * K, cy, c);
    } else if (k == 1) { // cadeau
      for (int t = 0; t < K; ++t) G()->drawRect(cx - 6 * K + t, cy - 4 * K + t, 13 * K - 2 * t, 10 * K - 2 * t, c);
      vLine(cx, cy - 4 * K, cy + 5 * K, c);
      hLine(cx - 6 * K, cx + 6 * K, cy, c);
      for (int t = 0; t < K; ++t) {
        G()->drawLine(cx + t, cy - 4 * K, cx - 3 * K + t, cy - 7 * K, c);
        G()->drawLine(cx + t, cy - 4 * K, cx + 3 * K + t, cy - 7 * K, c);
      }
    } else if (k == 2) { // jeu (pièces)
      circle(cx - 2 * K, cy + 1 * K, 4, c);
      circle(cx + 2 * K, cy - 2 * K, 4, c);
    } else {             // réglages (engrenage)
      circle(cx, cy, 4, c);
      circle(cx, cy, 1, c);
      G()->fillRect(cx - 1 * K, cy - 6 * K, 3 * K, 2 * K, c);
      G()->fillRect(cx - 1 * K, cy + 5 * K, 3 * K, 2 * K, c);
      G()->fillRect(cx - 6 * K, cy - 1 * K, 2 * K, 3 * K, c);
      G()->fillRect(cx + 5 * K, cy - 1 * K, 2 * K, 3 * K, c);
      G()->fillRect(cx - 5 * K, cy - 5 * K, 2 * K, 2 * K, c);
      G()->fillRect(cx + 4 * K, cy - 5 * K, 2 * K, 2 * K, c);
      G()->fillRect(cx - 5 * K, cy + 4 * K, 2 * K, 2 * K, c);
      G()->fillRect(cx + 4 * K, cy + 4 * K, 2 * K, 2 * K, c);
    }
  }
}

// Bande basse (portrait) ou marge droite (paysage) : compteur de pas
void drawSteps() {
  if (portrait) {
    int y0 = lcdOffY + ANIM_H * lcdScale;
    // Le début de la bande suit la zone réservée à l'icône réellement affichée (wifiShown) :
    // le texte « AP » n'est jamais effacé ; drawWifi() redessine sa zone juste après si elle change.
    const int zw = wifiZoneW(wifiShown);
    fill(zw, y0, scrW - BATT_ZONE - zw, scrH - y0, colBg);
    if (steps < 0) return;
    drawCentered(String(steps), scrW / 2 - STRIP_TEXT_INSET, y0 + (scrH - y0) / 2, colOn);
    return;
  }
  int x0 = lcdOffX + ANIM_W * lcdScale;
  fill(x0, 0, scrW - x0, scrH - BATT_ZONE, colBg);
  if (steps < 0) return;
  drawCentered(String(steps), x0 + (scrW - x0) / 2, scrH / 2, colOn);
}

// Bas à gauche (portrait), centrée verticalement dans la bande basse comme le compteur de pas.
// Paysage : pas de place libre (marge gauche occupée par le menu), icône non dessinée.
void drawWifi() {
  if (!portrait) return;
  const int y0 = lcdOffY + ANIM_H * lcdScale;
  const uint8_t icon = wifiIcon();
  // Efface la plus large des deux zones (ancienne / nouvelle) : pas de reste du texte « AP ».
  fill(0, y0, max(wifiZoneW(icon), wifiZoneW(wifiShown)), scrH - y0, colBg);
  if (icon == 0) return;
  const int x = WIFI_ICON_X, yt = y0 + (scrH - y0) / 2 - WIFI_ICON / 2;   // coin haut gauche
  // Station et point d'accès : « ((•)) », point central et deux arcs de chaque côté (±45°).
  // Coordonnées doublées depuis le centre de l'icône (X, Y impairs, ±(WIFI_ICON-1)) ; rayons
  // proportionnels à la demi-taille R = WIFI_ICON / 2, comparés en 16e de R (r2 x 256 vs (k x N)²).
  for (int j = 0; j < WIFI_ICON; ++j)
    for (int i = 0; i < WIFI_ICON; ++i) {
      const int X = 2 * i + 1 - WIFI_ICON, Y = 2 * j + 1 - WIFI_ICON;
      const int32_t r2 = 256 * (X * X + Y * Y), N = WIFI_ICON;
      const bool side = abs(Y) <= abs(X);
      const bool on = r2 <= (4 * N) * (4 * N) ||                                    // point : 0,25 R
                      (side && r2 >= (8 * N) * (8 * N) && r2 <= (11 * N) * (11 * N)) ||   // 0,5..0,69 R
                      (side && r2 >= (13 * N) * (13 * N) && r2 <= (16 * N) * (16 * N));   // 0,81..1 R
      if (on) G()->drawPixel(x + i, yt + j, colOn);            // zone déjà marquée par fill()
    }
  if (icon != 2) return;
  // « AP » : police 6 x 8 taille 2 ; les 7 lignes visibles du glyphe (14 px) centrées en hauteur
  // sur l'icône (24 px) : lettres à y 404..417, cellule (fond) à y 404..419.
  G()->setTextSize(WIFI_AP_TEXT_SIZE);
  G()->setTextColor(colOn, colBg);
  G()->setCursor(x + WIFI_ICON + WIFI_AP_TEXT_DX,
                 yt + (WIFI_ICON - 7 * WIFI_AP_TEXT_SIZE) / 2);   // (43, 404)
  G()->print("AP");
}

void drawBattery() {
  int x, y, w, h, cx, cy;
  if (portrait) {
    int y0 = lcdOffY + ANIM_H * lcdScale;
    x = scrW - BATT_ZONE; y = y0; w = BATT_ZONE; h = scrH - y0;
    cx = scrW - BATT_ZONE / 2 - STRIP_TEXT_INSET; cy = y0 + h / 2;
  } else {
    int x0 = lcdOffX + ANIM_W * lcdScale;
    x = x0; y = scrH - BATT_ZONE; w = scrW - x0; h = BATT_ZONE;
    cx = x0 + w / 2; cy = scrH - BATT_ZONE / 2;
  }
  fill(x, y, w, h, colBg);
  if (batt >= 0) drawCentered(String(batt) + "%", cx, cy, colOn);
}

// Zone de la date : DATE_ROWS premières lignes de la grille (libres sur l'écran horloge).
// Même rendu que les chiffres de l'heure : glyphes 4 x 5 lus dans les images d'origine des
// minutes (A_CLOCK_MINUTESUNIT, colonnes 17-20, lignes 5-9), « / » de 2 x 5 dans le même
// style. « jj/mm/aa » = 6 x 4 + 2 x 2 + 7 écarts = 35 colonnes <= 36 : la date est posée
// directement sur la grille, cellules de même taille et même position que celles de l'heure
// (lcdScale), allumées en colOn, éteintes en fantôme colOff, exactement comme drawPixel().
// Si le texte ne tenait pas (paysage, format plus long), taille de pixel réduite et centrée.
static constexpr int DIGIT_X0 = 17, DIGIT_Y0 = 5, DIGIT_W = 4, DIGIT_H = 5;
static constexpr int SLASH_W = 2;
static constexpr uint8_t SLASH[DIGIT_H] = {1, 1, 3, 2, 2};   // .# .# ## #. #.
int dateCharW(char c) { return c == '/' ? SLASH_W : DIGIT_W; }
bool dateCharPix(char c, int x, int y) {
  if (c == '/') return SLASH[y] & (1 << (SLASH_W - 1 - x));
  if (c < '0' || c > '9') return false;
  const uint8_t* f = animFrame(animFrameIdOf(A_CLOCK_MINUTESUNIT, c - '0'));
  return f && pixOn(f, (DIGIT_Y0 + y) * ANIM_W + DIGIT_X0 + x);
}
// Pixel (col, row) du texte de la date : false hors texte (écarts et marges).
bool datePix(int col, int row) {
  for (const char* p = date; *p; ++p) {
    const int cw = dateCharW(*p);
    if (col < cw) return dateCharPix(*p, col, row);
    col -= cw;
    if (col == 0) return false;   // colonne d'écart
    --col;
  }
  return false;
}
void drawDate() {
  const int x = lcdOffX, y = lcdOffY, w = ANIM_W * lcdScale, h = DATE_ROWS * lcdScale;
  fill(x, y, w, h, colBg);   // efface toute la zone (pas de résidu)
  const int n = strlen(date);
  int cols = n > 0 ? n - 1 : 0;                  // une colonne vide entre deux caractères
  for (int k = 0; k < n; ++k) cols += dateCharW(date[k]);
  if (cols == 0) return;
  if (cols <= ANIM_W) {
    // Taille de l'heure : toute la bande redessinée cellule par cellule, alignée sur la grille.
    const int col0 = (ANIM_W - cols) / 2;
    for (int r = 0; r < DATE_ROWS; ++r)
      for (int c = 0; c < ANIM_W; ++c) {
        const bool on = r < DIGIT_H && c >= col0 && datePix(c - col0, r);
        fill(x + c * lcdScale, y + r * lcdScale, lcdScale - 1, lcdScale - 1, on ? colOn : colOff);
      }
    return;
  }
  int ps = min(w / cols, h / DIGIT_H);   // repli : pixels plus petits, centrés
  if (ps < 2) ps = 2;
  const int ox = x + (w - cols * ps) / 2, oy = y + (h - DIGIT_H * ps) / 2;
  for (int c = 0; c < cols; ++c)
    for (int r = 0; r < DIGIT_H; ++r)
      fill(ox + c * ps, oy + r * ps, ps - 1, ps - 1, datePix(c, r) ? colOn : colOff);
}

void pollBattery() {
  uint32_t now = millis();
  if (battRead && now - battReadAt < BATT_PERIOD_MS) return;
  battRead = true;
  battReadAt = now;
  batt = board::batteryLevel();   // 0..100, -1 si indisponible
}
}  // namespace

void begin() {
  board::setRotation(LCD_ROTATION);
  board::setBrightness(BRIGHT_ON);
  computeLayout();
  fill(0, 0, scrW, scrH, colBg);
  memset(fb, 0, sizeof(fb));
  fullRedraw = true;
}

void clear() { colorId = NONE; memset(fb, 0, sizeof(fb)); memset(cb, 0, sizeof(cb)); }
void fillAll() {
  colorId = NONE;
  memset(fb, 0xFF, sizeof(fb));
  memset(cb, 0, sizeof(cb));
  fb[ANIM_FRAME_BYTES - 1] &= 0xFF << ((ANIM_FRAME_BYTES * 8) - ANIM_W * ANIM_H);
}
void orFrame(uint16_t id) {
  const uint8_t* f = animFrame(id);
  colorId = NONE;   // toute image de la grille remplace l'image couleur
  if (!f) return;
  // Thème Remaster : image colorisée (AOC_<NOM>) à la place de l'image monochrome, superposée
  // de la même façon (pixels blancs = éteints = transparents, les autres allumés en couleur).
  const uint8_t* r = remaster ? remasterFrame(id) : nullptr;
  if (r) {
    for (int i = 0; i < NPIX; ++i) {
      if (r[i] == RMST_COL_WHITE) continue;
      fb[i >> 3] |= (0x80 >> (i & 7));
      cb[i] = r[i] == RMST_COL_BLACK ? 0 : r[i];
    }
    return;
  }
  for (int i = 0; i < ANIM_FRAME_BYTES; ++i) fb[i] |= f[i];
  // Image monochrome superposée : ses pixels allumés reprennent la couleur « allumé ».
  if (remaster)
    for (int i = 0; i < NPIX; ++i)
      if (pixOn(f, i)) cb[i] = 0;
}
void showFrame(uint16_t id) { clear(); orFrame(id); }
void setPixel(int x, int y, bool on) {
  colorId = NONE;
  if (x < 0 || x >= ANIM_W || y < 0 || y >= ANIM_H) return;
  const int i = y * ANIM_W + x;
  cb[i] = 0;   // pixel posé à la main : couleur « allumé » du thème (Remaster)
  if (on) fb[i >> 3] |= (0x80 >> (i & 7));
  else    fb[i >> 3] &= ~(0x80 >> (i & 7));
}

void present() {
  if (asleep) return;   // rien à dessiner écran éteint ; tout est redessiné au réveil
  if (fullRedraw) fill(0, 0, scrW, scrH, colBg);
  if (colorId != NONE) {
    // Thème VColor : image couleur à la place de la grille (date ignorée : jamais affichée
    // en même temps, elle est redessinée au retour de la grille).
    const bool full = fullRedraw || colorShownId == NONE || colorW != colorShownW ||
                      colorH != colorShownH || colorX != colorShownX ||
                      // image déplacée : fond + image entière à chaque changement d'image
                      (colorX != COLOR_X_CENTER && colorId != colorShownId);
    if (full || colorId != colorShownId) drawColor(full);
    colorShownId = colorId;
    colorShownW = colorW;
    colorShownH = colorH;
    colorShownX = colorX;
  } else {
    // Retour de la grille après une image couleur : zone effacée, grille entièrement redessinée.
    const bool gridFull = fullRedraw || colorShownId != NONE;
    if (!fullRedraw && colorShownId != NONE)
      fill(lcdOffX, lcdOffY, ANIM_W * lcdScale, ANIM_H * lcdScale, colBg);
    colorShownId = NONE;
    const bool dateOn = date[0] != 0;
    const bool dateDirty = gridFull || strcmp(date, dateShown) != 0;
    for (int b = 0; b < ANIM_FRAME_BYTES; ++b) {
      // cb / cbShown : toujours nuls hors thème Remaster (comparaison sans effet).
      const int i0 = b * 8, n = NPIX - i0 < 8 ? NPIX - i0 : 8;
      if (!gridFull && fb[b] == shown[b] && memcmp(cb + i0, cbShown + i0, n) == 0) continue;
      for (int k = 0; k < 8; ++k) {
        int i = b * 8 + k;
        if (i >= ANIM_W * ANIM_H) break;
        bool now = pixOn(fb, i);
        const bool cbDiff = cb[i] != cbShown[i];
        cbShown[i] = cb[i];   // comme shown[b] : mis à jour aussi sous la date
        if (dateOn && i < DATE_ROWS * ANIM_W) continue;   // zone occupée par la date
        if (gridFull || now != pixOn(shown, i) || cbDiff) drawPixel(i, now);
      }
      shown[b] = fb[b];
    }
    if (dateDirty) {
      if (dateOn) drawDate();
      else for (int i = 0; i < DATE_ROWS * ANIM_W; ++i) drawPixel(i, pixOn(fb, i));   // date retirée
      strcpy(dateShown, date);
    }
  }
  if (fullRedraw || menuSel != menuShown || menuAll != menuAllShown) {
    drawMenu();
    menuShown = menuSel;
    menuAllShown = menuAll;
  }
  if (fullRedraw || steps != stepsShown) {
    drawSteps();
    stepsShown = steps;
  }
  if (fullRedraw || wifiIcon() != wifiShown) {
    drawWifi();
    wifiShown = wifiIcon();
  }
  pollBattery();
  if (fullRedraw || batt != battShown) {
    drawBattery();
    battShown = batt;
  }
  fullRedraw = false;
  board::flush();       // envoie seulement les lignes modifiées

  if (wantSleep) {
    board::displaySleep();   // luminosité 0 + DISPOFF + SLPIN
    asleep = true;
    sleptAt = millis();
  }
}

void setBacklight(bool on) {
  if (!on) { wantSleep = true; return; }   // extinction effective au prochain present()
  wantSleep = false;
  if (!asleep) return;
  power::setLowPower(false);
  // SH8601 / CO5300 : 120 ms minimum entre SLPIN et SLPOUT
  uint32_t dt = millis() - sleptAt;
  if (dt < 120) delay(120 - dt);
  board::displayWake();               // DISPON + SLPOUT
  dimmed = false;                     // réveil : pleine luminosité choisie
  board::setBrightness(savedBright);
  asleep = false;
  fullRedraw = true;
}
bool isAsleep() { return asleep; }
void showColorFrame(uint16_t id, uint8_t w, uint8_t h) {
  memset(fb, 0, sizeof(fb));   // grille vide derrière l'image couleur
  memset(cb, 0, sizeof(cb));
  colorId = id;
  colorW = w;
  colorH = h;
  colorX = COLOR_X_CENTER;
}
bool colorActive() { return colorId != NONE; }
void showColorFrameAt(uint16_t id, uint8_t w, uint8_t h, int x) {
  showColorFrame(id, w, h);
  colorX = x == COLOR_X_CENTER ? x + 1 : x;   // valeur réservée : décalée d'un pixel
}
int colorFrameWidth(uint8_t w, uint8_t h) { return w * colorPitch(w, h); }
int screenWidth() { return scrW; }
void setMenu(int8_t sel, bool allOn) { menuSel = sel; menuAll = allOn; }
void setSteps(int32_t s) { steps = s; }
void setWifi(bool connected) { wifi = connected; }
void setWifiAp(bool active) { wifiAp = active; }
void setDate(const char* text) {
  if (!text) text = "";
  strncpy(date, text, sizeof(date) - 1);
  date[sizeof(date) - 1] = 0;
}
void setBrightness(uint8_t v) {
  savedBright = v;
  if (!asleep) board::setBrightness(effectiveBright());
}
void setDimmed(bool dim) {
  if (dim == dimmed) return;
  dimmed = dim;
  if (!asleep) board::setBrightness(effectiveBright());   // écran éteint : rien à envoyer
}
bool isDimmed() { return dimmed; }
void setDarkTheme(bool d) {
  if (d == dark) return;
  dark = d;
  colBg  = d ? DARK_BG : COL_BG;
  colOn  = d ? DARK_PIX_ON : COL_PIX_ON;
  colOff = d ? DARK_PIX_OFF : COL_PIX_OFF;
  fullRedraw = true;   // tout l'écran repeint au prochain present() (au réveil si éteint)
}
void setRemaster(bool on) {
  if (on == remaster) return;
  remaster = on;
  // Hors Remaster, cb reste nul (rendu Original strict) ; l'image en cours prend le nouveau
  // rendu à son prochain orFrame() / showFrame().
  memset(cb, 0, sizeof(cb));
  memset(cbShown, 0, sizeof(cbShown));
  fullRedraw = true;
}
}  // namespace lcd
