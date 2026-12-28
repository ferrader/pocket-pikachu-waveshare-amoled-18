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
}
