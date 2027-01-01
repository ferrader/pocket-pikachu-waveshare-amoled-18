#pragma once
#include <stdint.h>

namespace lcd {
static constexpr uint16_t NONE = 0xFFFF;   // "pas d'image" = écran vide

void begin();
void clear();                         // tous les pixels éteints
void fillAll();                       // tous les pixels allumés (test / reset)
void orFrame(uint16_t frameId);       // superpose une image
void showFrame(uint16_t frameId);     // clear + orFrame
void setPixel(int x, int y, bool on); // pixel (x 0..35, y 0..29) de la grille
void present();                       // redessine uniquement les pixels modifiés
void setBacklight(bool on);           // false : veille (rétroéclairage coupé + LCD en sommeil)
                                      // true  : réveil, luminosité choisie (setBrightness) restaurée
bool isAsleep();                      // vrai quand l'écran est réellement en veille
void setBrightness(uint8_t v);         // 0..255 ; 0 = rétroéclairage coupé (écran noir)
// Mode ÉCO : luminosité réduite à ECO_DIM_BRIGHT (jamais au-dessus du réglage) sans
// toucher au réglage mémorisé ; false la rétablit. Le réveil de veille annule l'assombrissement.
void setDimmed(bool dim);
bool isDimmed();
// Image couleur (thème VColor) : frameId de anims_color.h (FC_*), w x h pixels (40 x 32),
// dessinée à la place de la grille 36 x 30, pas de pixel réduit (9 px pour 40 x 32 en
// portrait), carrés séparés d'un espace de 1 px sur le fond du thème. Remplacée par la
// grille normale dès que clear(), fillAll(), orFrame(), showFrame() ou setPixel() est appelé.
void showColorFrame(uint16_t colorFrameId, uint8_t w, uint8_t h);
bool colorActive();                   // vrai si une image couleur est affichée (ou à afficher)
// Image couleur à une position horizontale variable (animation qui se déplace, thème VTest :
// AC_WalkWakeScreen de pet.cpp) : x = bord gauche de l'image en pixels écran. Même rendu que
// showColorFrame() ; à chaque changement de x, zone de la grille effacée puis image entière
// redessinée (present()), pixels hors de la zone de la grille ignorés.
void showColorFrameAt(uint16_t colorFrameId, uint8_t w, uint8_t h, int x);
int colorFrameWidth(uint8_t w, uint8_t h);   // largeur à l'écran d'une image couleur w x h (px)
int screenWidth();                           // largeur réelle de l'écran (px)
// Thème sombre AMOLED (fond noir). Un changement provoque un redessin complet.
void setDarkTheme(bool dark);
// Thème « Remaster » : thème Original (même palette, mêmes images, même logique) dont les
// images qui ont une version colorisée (anims_remaster.h, AOC_<NOM>) sont dessinées en
// couleur par orFrame() / showFrame() ; les autres restent monochromes. false : rendu
// Original strict. Un changement provoque un redessin complet.
void setRemaster(bool on);
// Indicateurs latéraux (barre de menu et compteur de pas de l'original)
void setMenu(int8_t sel, bool allOn = false);   // -1 = masqué, 0 horloge, 1 cadeau, 2 jeu, 3 réglages
void setSteps(int32_t steps);                   // -1 = masqué
// Icône Wi-Fi (3 barres croissantes) en bas à gauche : true = connecté en mode station.
void setWifi(bool connected);
// Icône point d'accès (« ((•)) ») au même endroit ; prioritaire sur l'icône station.
void setWifiAp(bool active);
// Date affichée au-dessus de l'heure (écran horloge) : texte centré dans les DATE_ROWS
// premières lignes de la grille, aux couleurs du thème. nullptr ou "" = masquée (les
// pixels de la grille sont alors redessinés normalement dans cette zone).
static constexpr int DATE_ROWS = 5;
void setDate(const char* text);
}
