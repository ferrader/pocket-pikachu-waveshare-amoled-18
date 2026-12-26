#pragma once
// ============================================================================
// Couche matérielle : Waveshare ESP32-S3-Touch-AMOLED-1.8
// ----------------------------------------------------------------------------
// TOUT ce qui dépend de la carte est regroupé ici (broches, adresses I2C, choix
// du contrôleur d'écran) et dans board_waveshare.cpp. Le reste du programme
// (pet.cpp, display.cpp, input.cpp...) n'appelle que les fonctions board::*.
//
// Sources du brochage :
//  [V] = vérifié dans la variante Arduino installée
//        (framework-arduinoespressif32/variants/waveshare_esp32_s3_touch_amoled_18)
//  [H] = HYPOTHÈSE (schéma / exemples Waveshare de mémoire, non trouvés sur le disque)
//        -> à confirmer sur la vraie carte / le schéma Waveshare.
// ============================================================================
#include <stdint.h>
#include <Arduino_GFX_Library.h>

// ---- Écran AMOLED 1,8" 368 x 448, QSPI ----
// Contrôleur : la variante Arduino indique SH8601 ; les révisions récentes de la carte
// utiliseraient un CO5300 (compatible au niveau des commandes). Choisir ici :
//   1 = CO5300, 0 = SH8601. Si l'écran reste noir ou décalé, essayer l'autre valeur.
#ifndef WS_USE_CO5300
#define WS_USE_CO5300 1
#endif
#define WS_LCD_W        368          // [H] résolution 368 x 448 (portrait)
#define WS_LCD_H        448
#define WS_LCD_COL_OFF  0            // [H] décalage de colonne éventuel (CO5300)
#define WS_PIN_LCD_CS   12           // [V]
#define WS_PIN_LCD_SCK  11           // [V]
#define WS_PIN_LCD_D0   4            // [V]
#define WS_PIN_LCD_D1   5            // [V]
#define WS_PIN_LCD_D2   6            // [V]
#define WS_PIN_LCD_D3   7            // [V]
// Reset écran / tactile : pas de GPIO direct, ils passent par l'extenseur TCA9554 [H]

// ---- Bus I2C partagé (tactile, PMU, IMU, RTC, extenseur, codec) ----
// Variante Arduino : SDA=14 / SCL=15. Sur la carte testée, aucun périphérique n'a répondu
// avec ces valeurs : board::begin() essaie aussi l'ordre inverse (voir i2cStart()).
#define WS_PIN_SDA      14           // [V] variante Arduino, mais doute (inversion ?)
#define WS_PIN_SCL      15           // [V] variante Arduino, mais doute (inversion ?)
#define WS_I2C_HZ       400000

#define WS_ADDR_TCA9554 0x20         // [H] extenseur d'E/S (P0..P2 = resets écran / tactile)
#define WS_ADDR_FT3168  0x38         // [H] tactile (registres compatibles FT6x36)
#define WS_ADDR_AXP2101 0x34         // [H] gestion d'alimentation / batterie
#define WS_ADDR_QMI8658 0x6B         // [H] IMU (0x6A essayé en secours)
#define WS_ADDR_PCF85063 0x51        // [H] RTC (utilisé par rtc_clock.cpp)
#define WS_ADDR_ES8311  0x18         // [H] codec audio

#define WS_PIN_TP_INT   21           // [V] INT du tactile (bas tant qu'un doigt est posé)

// ---- Bouton physique ----
// BOOT (GPIO0) est le seul bouton lisible directement. Le bouton PWR est géré par
// l'AXP2101 et n'est pas utilisé ici.
#define WS_PIN_BTN_BOOT 0            // [V] standard ESP32-S3

// ---- Audio : codec ES8311 (I2S) + ampli de haut-parleur ----
#define WS_PIN_I2S_MCLK 16           // [H]
#define WS_PIN_I2S_BCLK 9            // [H]
#define WS_PIN_I2S_WS   45           // [H]
#define WS_PIN_I2S_DOUT 8            // [H] ESP32 -> ES8311 (DSDIN)
#define WS_PIN_I2S_DIN  10           // [H] ES8311 -> ESP32 (micro, inutilisé)
#define WS_PIN_PA_EN    46           // [H] activation de l'ampli (niveau haut)
#define WS_AUDIO_RATE   16000

namespace board {

void begin();                  // I2C, resets, écran, tactile, PMU, IMU, audio (RTC : rtc::begin())

// ---- Écran ----
// Toute l'image est dessinée dans un tampon (PSRAM) ; flush() envoie à l'écran les
// lignes marquées modifiées (fenêtres alignées sur 2 px, exigence SH8601 / CO5300).
Arduino_GFX* gfx();            // surface de dessin (coordonnées après rotation)
void setRotation(uint8_t r);
void markDirty(int x, int y, int w, int h);
void markAllDirty();
void flush();
void displaySleep();           // luminosité 0 + DISPOFF/SLPIN
void displayWake();            // SLPOUT/DISPON (la luminosité est remise par l'appelant)
void setBrightness(uint8_t v); // 0..255

// ---- Tactile (coordonnées après rotation) ----
bool touchEnabled();
bool touchRead(int16_t& x, int16_t& y);   // true si un doigt est posé
bool touchIntActive();                    // broche INT basse = doigt posé (sans I2C)

// ---- Bouton BOOT ----
bool bootPressed();

// ---- Batterie (AXP2101) ----
int batteryLevel();            // 0..100, -1 si inconnue / pas de batterie
// V8 : alimentation USB présente (AXP2101, registre 0x00 bit 5 « VBUS good » [H]).
// PMU absent ou illisible : renvoie true (prudence : pas de light sleep).
bool vbusPresent();
// État brut de l'AXP2101 pour power::isCharging() & co. -1 si PMU absent ou lecture I2C ratée.
//  registre 0x00 « PMU status 1 » : bit 5 = VBUS good, bit 3 = batterie présente ;
//  registre 0x01 « PMU status 2 » : bits 6:5 = sens du courant batterie (00 repos, 01 charge,
//  10 décharge), bits 2:0 = état du chargeur (0..3 en charge : tickle / pré-charge / CC / CV,
//  4 = charge terminée, 5 = pas de charge [H]). Source : pilote AXP2101 de M5Unified.
int pmuStatus1();
int pmuStatus2();

// ---- Vibreur : absent sur cette carte (fonction sans effet, renvoie true) ----
bool setVibration(uint8_t level);

// ---- IMU (QMI8658) ----
bool imuEnabled();
bool imuGetAccel(float* ax, float* ay, float* az);   // en g

// ---- RTC (PCF85063) : voir rtc_clock.cpp (bibliothèque RTC_NXP_Arduino, adresse
// WS_ADDR_PCF85063, bus Wire démarré par board::begin()) ----

// ---- Son (ES8311) ----
bool audioEnabled();
void audioSetVolume(uint8_t v);              // 0..255 (amplitude logicielle)
void audioTone(uint16_t freq, uint32_t ms);  // non bloquant (tâche dédiée)
// Lecture non bloquante d'échantillons PCM mono 8 bits non signés (128 = silence) à rate Hz
// (<= WS_AUDIO_RATE), amplitude multipliée par audioSetVolume(). loop : répète jusqu'à
// audioStop(). Remplace le bip en cours (et inversement, audioTone() arrête la lecture).
void audioPlayPcm(const uint8_t* data, uint32_t len, uint16_t rate, bool loop);
bool audioPlaying();                         // bip ou lecture PCM en cours
void audioStop();
void audioAmpOn();                           // allume l'ampli (avant un bip)
void audioAmpOff();                          // coupe l'ampli (économie)
bool audioAmpIsOn();
}  // namespace board
