// Thème VColor : correspondance entre les images d'origine (anims.h, FrameId F_*) des
// animations de Pikachu et les animations couleur (anims_color.h, AnimColorId AC_*).
// Le comportement (séquences, durées, minuteurs, conditions) reste celui du thème Color :
// seul le rendu change, chaque image d'origine étant remplacée par l'animation couleur
// équivalente, jouée en boucle avec ses propres durées (animColorDurationOf()).
#pragma once
#include <stdint.h>

namespace vcolor {
static constexpr uint8_t NONE = 0xFF;   // pas d'équivalent : image d'origine affichée
// Animation couleur (AC_*) pour l'image d'origine frameId, ou NONE.
// still : image fixe (still() de pet.cpp) plutôt qu'une image d'une séquence en cours.
uint8_t animFor(uint16_t frameId, bool still);
// Animation du rallumage (pet.cpp) : thème VTest, et thème Color après des pas (tirée au hasard
// avec ComeHere) : Wave images 1 à 2 en boucle pendant le déplacement de la droite (hors écran)
// vers le centre, puis images 3 à 5 une fois.
// Animation virtuelle (anims_color.h est généré) : identifiant hors de la table ANIMS_COLOR,
// images prises dans sourceOf(AC_WalkWakeScreen) = AC_WAVE.
static constexpr uint8_t AC_WalkWakeScreen = 0xFE;
// Animation couleur réelle (AC_*) dont ac utilise les images (ac lui-même s'il est réel).
uint8_t sourceOf(uint8_t ac);
// Plage d'images [first, last] (indices 0-based de sourceOf(AC_WalkWakeScreen)) : pendant le
// déplacement (arrived = false) ou une fois au centre (arrived = true).
bool walWakeRange(bool arrived, uint8_t& first, uint8_t& last);
}
