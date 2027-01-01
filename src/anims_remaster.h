// Fichier généré par tools/gen_anims_remaster.py - NE PAS MODIFIER À LA MAIN
// Thème « Remaster » : images colorisées de anims_originals_color/ (AOC_<NOM>) qui
// remplacent, à l'affichage, les images des animations A_<NOM> de anims.h (même taille
// 36 x 30, mêmes FrameId, mêmes durées). Une image sans version AOC reste monochrome.
#pragma once
#include <stdint.h>
#include "anims.h"

#define RMST_PALETTE_SIZE 17
#define RMST_FRAME_COUNT 330
#define RMST_FRAME_BYTES 1080   // 1 octet (indice de palette) par pixel
#define RMST_NONE 0xFFFF
#define RMST_COL_WHITE 0   // pixel éteint (transparent quand l'image est superposée)
#define RMST_COL_BLACK 1   // pixel allumé : couleur « allumé » du thème (COL_PIX_ON)

// Animations reprises de l'Original (aucun dossier AOC_<NOM>) :
//   A_START (5 images)
//   A_STATUS (5 images)
//   A_SETTINGS (3 images)
//   A_SETTINGSREL (2 images)
//   A_SETTINGSDIFF (6 images)
//   A_GIFT (5 images)
//   A_GAME (9 images)
//   A_GAME_ROULETTE1_SEVEN (3 images)
//   A_GAME_ROULETTE1_FLOWER (3 images)
//   A_GAME_ROULETTE1_PIKA (3 images)
//   A_GAME_ROULETTE1_FISH (3 images)
//   A_GAME_ROULETTE2_SEVEN (3 images)
//   A_GAME_ROULETTE2_FLOWER (3 images)
//   A_GAME_ROULETTE2_PIKA (3 images)
//   A_GAME_ROULETTE2_FISH (3 images)
//   A_GAME_ROULETTE3_SEVEN (3 images)
//   A_GAME_ROULETTE3_FLOWER (3 images)
//   A_GAME_ROULETTE3_PIKA (3 images)
//   A_GAME_ROULETTE3_FISH (3 images)
//   A_WATTS_UNIT (10 images)
//   A_WATTS_DEC (10 images)
//   A_WATTS_CENT (10 images)
//   A_WATTS_MIL (10 images)
//   A_GIVENWATTS_UNIT (10 images)
//   A_GIVENWATTS_DEC (10 images)
//   A_GIVENWATTS_CENT (10 images)
//   A_CLOCK (2 images)
//   A_CLOCK_HOURS (13 images)
//   A_CLOCK_MINUTESDECEN (6 images)
//   A_CLOCK_MINUTESUNIT (10 images)
//   A_CLOCK_AMPM (2 images)
//   A_TOTALSTEPS_UNIT (10 images)
//   A_TOTALSTEPS_DEC (10 images)
//   A_TOTALSTEPS_CENT (10 images)
//   A_TOTALSTEPS_MIL (10 images)
//   A_TOTALSTEPS_MILDEC (10 images)
//   A_TOTALSTEPS_MILCENT (10 images)
//   A_SETTINGSBACKUP (3 images)
//   A_FINALSCREEN (3 images)
//   A_RECORD (2 images)
//   A_RECORD_UNIT (10 images)
//   A_RECORD_DEC (10 images)
//   A_RECORD_CENT (10 images)
//   A_RECORD_MIL (10 images)
//   A_RECORD_MILDEC (10 images)

extern const uint16_t RMST_PALETTE[RMST_PALETTE_SIZE];
extern const uint8_t RMST_FRAMES[RMST_FRAME_COUNT][RMST_FRAME_BYTES];
extern const uint16_t RMST_OF_FRAME[ANIM_FRAME_COUNT];

// Image Remaster de l'image frameId de anims.h, nullptr s'il n'y en a pas.
static inline const uint8_t* remasterFrame(uint16_t frameId) {
  if (frameId >= ANIM_FRAME_COUNT || RMST_OF_FRAME[frameId] == RMST_NONE) return nullptr;
  return RMST_FRAMES[RMST_OF_FRAME[frameId]];
}
