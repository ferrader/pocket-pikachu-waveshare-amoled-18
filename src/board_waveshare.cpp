// Couche matérielle Waveshare ESP32-S3-Touch-AMOLED-1.8 (voir board_waveshare.h).
// Petits pilotes I2C écrits à la main pour limiter les dépendances :
// TCA9554 (extenseur), FT3168 (tactile), AXP2101 (batterie), QMI8658 (IMU),
// PCF85063 (RTC), ES8311 (codec audio). Chaque périphérique absent est simplement
// désactivé (xxxEnabled() == false) : le programme continue de tourner.
#include "board_waveshare.h"
#include <Arduino.h>
#include "config.h"
#include <Wire.h>
#include <ESP_I2S.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace board {
namespace {

// ------------------------------------------------------------------ I2C
bool i2cProbe(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}
bool i2cWrite(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}
bool i2cRead(uint8_t addr, uint8_t reg, uint8_t* buf, size_t n) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, (uint8_t)n) != n) return false;
  for (size_t i = 0; i < n; ++i) buf[i] = Wire.read();
  return true;
}
int i2cRead8(uint8_t addr, uint8_t reg) {
  uint8_t v;
  return i2cRead(addr, reg, &v, 1) ? v : -1;
}

// ------------------------------------------------------------------ TCA9554
// [H] P0, P1, P2 en sortie : resets / alimentation écran et tactile (exemples Waveshare).
void expanderInit() {
  if (!i2cProbe(WS_ADDR_TCA9554)) { Serial.println("[board] TCA9554 absent"); return; }
  int cfg = i2cRead8(WS_ADDR_TCA9554, 0x03);
  int out = i2cRead8(WS_ADDR_TCA9554, 0x01);
  if (cfg < 0 || out < 0) return;
  i2cWrite(WS_ADDR_TCA9554, 0x01, out & ~0x07);   // P0..P2 bas (reset)
  i2cWrite(WS_ADDR_TCA9554, 0x03, cfg & ~0x07);   // P0..P2 en sortie
  delay(20);
  i2cWrite(WS_ADDR_TCA9554, 0x01, (out & ~0x07) | 0x07);   // P0..P2 haut
  delay(50);
}

// ------------------------------------------------------------------ Écran
Arduino_DataBus* bus = nullptr;
Arduino_OLED* panel = nullptr;
Arduino_Canvas* canvas = nullptr;
bool lcdOk = false;
int dirtyY0 = WS_LCD_H, dirtyY1 = -1;   // lignes natives modifiées [y0, y1]

void dirtyNativeRows(int y0, int y1) {
  if (y0 < 0) y0 = 0;
  if (y1 > WS_LCD_H - 1) y1 = WS_LCD_H - 1;
  if (y1 < y0) return;
  if (y0 < dirtyY0) dirtyY0 = y0;
  if (y1 > dirtyY1) dirtyY1 = y1;
}

// ------------------------------------------------------------------ Tactile FT3168
bool tpOk = false;
uint8_t rot = 0;

// ------------------------------------------------------------------ AXP2101
bool pmuOk = false;

// ------------------------------------------------------------------ QMI8658
bool imuOk = false;
uint8_t imuAddr = WS_ADDR_QMI8658;
constexpr float IMU_LSB_PER_G = 4096.0f;   // échelle ±8 g

// ------------------------------------------------------------------ PCF85063
bool rtcOk = false;
bool rtcOs = false;   // drapeau OS (0x04 bit 7) vu à la dernière lecture I2C réussie
uint8_t bcd2bin(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
uint8_t bin2bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

// ------------------------------------------------------------------ Audio ES8311 + I2S
I2SClass i2s;
bool audioOk = false;
bool ampOn = false;
volatile uint16_t toneFreq = 0;
volatile uint32_t toneEndAt = 0;     // millis()
volatile bool toneActive = false;
volatile uint8_t volume = 128;
TaskHandle_t audioTask = nullptr;
// Lecture d'échantillons PCM 8 bits non signés (sonnerie de l'alarme), prioritaire sur le bip.
const uint8_t* volatile pcmData = nullptr;
volatile uint32_t pcmLen = 0;
volatile uint16_t pcmRate = 0;       // Hz, <= WS_AUDIO_RATE
volatile bool pcmLoop = false;
volatile bool pcmActive = false;
volatile bool pcmRestart = false;    // repartir du début (nouvel appel à audioPlayPcm)

bool es8311Init() {
  if (!i2cProbe(WS_ADDR_ES8311)) return false;
  const uint8_t A = WS_ADDR_ES8311;
  // Séquence inspirée du pilote es8311 d'ESP-ADF : esclave I2S, MCLK = 256 x fs
  // (fs = 16 kHz -> MCLK 4,096 MHz), mots de 16 bits, format I2S, DAC seul.
  i2cWrite(A, 0x00, 0x1F); delay(20);     // reset
  i2cWrite(A, 0x00, 0x00);
  i2cWrite(A, 0x01, 0x30);
  i2cWrite(A, 0x02, 0x00);                // pre_div = 1, pre_multi = x1
  i2cWrite(A, 0x03, 0x10);                // fs_mode simple vitesse, adc_osr
  i2cWrite(A, 0x16, 0x24);
  i2cWrite(A, 0x04, 0x10);                // dac_osr
  i2cWrite(A, 0x05, 0x00);                // adc_div = dac_div = 1
  i2cWrite(A, 0x06, 0x03);                // bclk_div (ignoré en esclave)
  i2cWrite(A, 0x07, 0x00);                // LRCK = MCLK / 256
  i2cWrite(A, 0x08, 0xFF);
  i2cWrite(A, 0x0B, 0x00);
  i2cWrite(A, 0x0C, 0x00);
  i2cWrite(A, 0x10, 0x1F);
  i2cWrite(A, 0x11, 0x7F);
  i2cWrite(A, 0x00, 0x80);                // mise en marche, mode esclave
  i2cWrite(A, 0x01, 0x3F);                // horloges actives, MCLK depuis la broche
  i2cWrite(A, 0x09, 0x0C);                // SDP entrée DAC : I2S 16 bits
  i2cWrite(A, 0x0A, 0x0C);                // SDP sortie ADC : I2S 16 bits
  i2cWrite(A, 0x13, 0x10);
  i2cWrite(A, 0x1B, 0x0A);
  i2cWrite(A, 0x1C, 0x6A);
  i2cWrite(A, 0x17, 0xBF);
  i2cWrite(A, 0x0E, 0x02);
  i2cWrite(A, 0x12, 0x00);                // DAC alimenté
  i2cWrite(A, 0x14, 0x1A);
  i2cWrite(A, 0x0D, 0x01);
  i2cWrite(A, 0x15, 0x40);
  i2cWrite(A, 0x37, 0x08);
  i2cWrite(A, 0x45, 0x00);
  i2cWrite(A, 0x32, 0xBF);                // volume DAC 0 dB (le volume est logiciel)
  i2cWrite(A, 0x31, 0x00);                // DAC non muet
  return true;
}

// Optimisation batterie (AUDIO_CODEC_SUSPEND) : veille / réveil du codec entre les bips.
// Séquences es8311_suspend() / es8311_start() d'ESP-ADF, valeurs de réveil = celles de
// es8311Init() ci-dessus. Appelées uniquement depuis loop() (aucune autre tâche n'utilise l'I2C).
bool codecAwake = true;
void codecSuspend() {
  if (!codecAwake) return;
  const uint8_t A = WS_ADDR_ES8311;
  i2cWrite(A, 0x32, 0x00);                // volume DAC au minimum
  i2cWrite(A, 0x17, 0x00);
  i2cWrite(A, 0x0E, 0xFF);                // modulateurs / références coupés
  i2cWrite(A, 0x12, 0x02);                // DAC hors tension
  i2cWrite(A, 0x14, 0x00);
  i2cWrite(A, 0x0D, 0xFA);                // alimentation analogique coupée
  i2cWrite(A, 0x15, 0x00);
  i2cWrite(A, 0x37, 0x08);
  i2cWrite(A, 0x45, 0x01);
  codecAwake = false;
}
void codecResume() {
  if (codecAwake) return;
  const uint8_t A = WS_ADDR_ES8311;
  i2cWrite(A, 0x17, 0xBF);
  i2cWrite(A, 0x0E, 0x02);
  i2cWrite(A, 0x12, 0x00);                // DAC alimenté
  i2cWrite(A, 0x14, 0x1A);
  i2cWrite(A, 0x0D, 0x01);                // alimentation analogique
  i2cWrite(A, 0x15, 0x40);
  i2cWrite(A, 0x37, 0x08);
  i2cWrite(A, 0x45, 0x00);
  i2cWrite(A, 0x32, 0xBF);                // volume DAC 0 dB (le volume est logiciel)
  codecAwake = true;
}

// Tâche audio : génère un signal carré tant qu'un bip est en cours. Hors bip, elle
// dort (l'I2S envoie des zéros tout seul grâce à auto_clear).
void audioTaskFn(void*) {
  constexpr int FRAMES = 128;             // 8 ms à 16 kHz
  static int16_t buf[FRAMES * 2];
  uint32_t phase = 0;
  uint32_t pcmIdx = 0, pcmFrac = 0;       // position dans pcmData (+ fraction en 1/WS_AUDIO_RATE)
  for (;;) {
    if (!toneActive && !pcmActive) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); phase = 0; continue; }
    if (pcmActive) {
      // Rééchantillonnage pcmRate -> WS_AUDIO_RATE par répétition (8 kHz : chaque échantillon
      // joué 2 fois). Amplitude : (x - 128) x volume, crête ALARM_PCM_PEAK à volume 255.
      if (pcmRestart) { pcmRestart = false; pcmIdx = 0; pcmFrac = 0; }
      const uint8_t* data = pcmData;
      const uint32_t len = pcmLen, rate = pcmRate;
      const int32_t gain = (int32_t)volume * ALARM_PCM_PEAK / 255;
      bool ended = false;
      for (int i = 0; i < FRAMES; ++i) {
        int16_t s = 0;
        if (!ended) {
          s = (int16_t)(((int32_t)data[pcmIdx] - 128) * gain / 128);
          pcmFrac += rate;
          while (pcmFrac >= WS_AUDIO_RATE) {
            pcmFrac -= WS_AUDIO_RATE;
            if (++pcmIdx >= len) { pcmIdx = 0; if (!pcmLoop) ended = true; }
          }
        }
        buf[2 * i] = buf[2 * i + 1] = s;
      }
      if (ended) pcmActive = false;
      i2s.write((const uint8_t*)buf, sizeof(buf));
      continue;
    }
    if ((int32_t)(millis() - toneEndAt) >= 0 || toneFreq == 0) {
      toneActive = false;
      memset(buf, 0, sizeof(buf));
      i2s.write((const uint8_t*)buf, sizeof(buf));   // pousse un peu de silence
      continue;
    }
    const int16_t amp = (int16_t)((uint32_t)volume * 12000 / 255);
    const uint32_t half = WS_AUDIO_RATE / (2 * toneFreq);
    for (int i = 0; i < FRAMES; ++i) {
      int16_t s = ((phase / (half ? half : 1)) & 1) ? -amp : amp;
      buf[2 * i] = buf[2 * i + 1] = s;
      ++phase;
    }
    i2s.write((const uint8_t*)buf, sizeof(buf));
  }
}
// Scan du bus I2C : renvoie le nombre d'adresses qui répondent.
int i2cScan() {
  int n = 0;
  for (uint8_t a = 0x08; a < 0x78; ++a) {
    if (i2cProbe(a)) ++n;
  }
  return n;
}

// Démarre l'I2C. Le premier essai lancé a montré que RIEN ne répondait avec
// SDA=14 / SCL=15 (valeurs de la variante Arduino) : on essaie aussi l'ordre inverse
// (SDA=15 / SCL=14, celui des exemples Waveshare de mémoire) et on garde celui où des
// périphériques répondent.
void i2cStart() {
  const int pins[2][2] = {{WS_PIN_SDA, WS_PIN_SCL}, {WS_PIN_SCL, WS_PIN_SDA}};
  for (int k = 0; k < 2; ++k) {
    Wire.begin(pins[k][0], pins[k][1], WS_I2C_HZ);
    if (i2cScan() > 0) return;
    Wire.end();
  }
  Wire.begin(WS_PIN_SDA, WS_PIN_SCL, WS_I2C_HZ);   // rien trouvé : valeurs par défaut
  Serial.println("[board] I2C : aucun peripherique, bus ou alimentation a verifier");
}
}  // namespace

// =================================================================== begin
void begin() {
  pinMode(WS_PIN_BTN_BOOT, INPUT_PULLUP);
  pinMode(WS_PIN_TP_INT, INPUT_PULLUP);
  i2cStart();
  expanderInit();

  // Écran
  bus = new Arduino_ESP32QSPI(WS_PIN_LCD_CS, WS_PIN_LCD_SCK, WS_PIN_LCD_D0, WS_PIN_LCD_D1,
                              WS_PIN_LCD_D2, WS_PIN_LCD_D3);
#if WS_USE_CO5300
  panel = new Arduino_CO5300(bus, GFX_NOT_DEFINED, 0, WS_LCD_W, WS_LCD_H, WS_LCD_COL_OFF, 0, 0, 0);
#else
  panel = new Arduino_SH8601(bus, GFX_NOT_DEFINED, 0, WS_LCD_W, WS_LCD_H);
#endif
  canvas = new Arduino_Canvas(WS_LCD_W, WS_LCD_H, panel);
  lcdOk = canvas->begin();
  if (!lcdOk) Serial.println("[board] ecran : echec init (tampon PSRAM ?)");
  else { canvas->fillScreen(0x0000); markAllDirty(); flush(); }

  // Tactile FT3168 : mode « polling » (INT reste basse tant qu'un doigt est posé)
  // Le FT3168 peut mettre ~200 ms à répondre après son reset (TCA9554) : réessais.
  for (int i = 0; i < 10 && !tpOk; ++i) { tpOk = i2cProbe(WS_ADDR_FT3168); if (!tpOk) delay(50); }
  if (tpOk) i2cWrite(WS_ADDR_FT3168, 0xA4, 0x00);
  // V9 : passage automatique en mode « monitor » (balayage lent, basse consommation) quand
  // aucun doigt n'est posé ; retour en mode actif au premier contact (registre G_CTRL [H]).
  if (tpOk && TOUCH_AUTO_MONITOR) {
    i2cWrite(WS_ADDR_FT3168, 0x86, 0x01);
  }

  // AXP2101 : jauge de batterie activée (registre 0x18 bit 3)
  pmuOk = i2cProbe(WS_ADDR_AXP2101);
  if (pmuOk) {
    int r = i2cRead8(WS_ADDR_AXP2101, 0x18);
    if (r >= 0 && !(r & 0x08)) i2cWrite(WS_ADDR_AXP2101, 0x18, r | 0x08);
  }

  // QMI8658 : accéléromètre seul, ±8 g, ~125 Hz
  for (int i = 0; i < 3 && !imuOk; ++i) {
    for (uint8_t a : {(uint8_t)WS_ADDR_QMI8658, (uint8_t)0x6A}) {
      int id = i2cRead8(a, 0x00);
      if (id == 0x05) { imuAddr = a; imuOk = true; break; }
    }
    if (!imuOk) delay(20);
  }
  if (imuOk) {
    i2cWrite(imuAddr, 0x60, 0xB0); delay(30);   // reset logiciel
    i2cWrite(imuAddr, 0x02, 0x40);              // CTRL1 : auto-incrément, petit-boutiste
    i2cWrite(imuAddr, 0x03, 0x26);              // CTRL2 : ±8 g, ODR 125 Hz
    i2cWrite(imuAddr, 0x08, 0x01);              // CTRL7 : accéléromètre actif
    delay(10);
  }

  // PCF85063
  // Plusieurs essais (comme le tactile) : un seul NACK ne doit pas désactiver le RTC.
  for (int i = 0; i < 5 && !rtcOk; ++i) { rtcOk = i2cProbe(WS_ADDR_PCF85063); if (!rtcOk) delay(50); }
  if (!rtcOk) Serial.println("[rtc] PCF85063 absent (5 essais I2C sans reponse)");
  if (rtcOk) {
    int c1 = -1;
    for (int i = 0; i < 5 && c1 < 0; ++i) { c1 = i2cRead8(WS_ADDR_PCF85063, 0x00); if (c1 < 0) delay(50); }
    if (c1 < 0) {
      Serial.println("[rtc] lecture Control_1 (0x00) impossible");
    } else if (c1 & 0x20) {   // bit STOP : horloge arrêtée -> remise en marche
      Serial.printf("[rtc] Control_1=0x%02X : bit STOP actif, remise en marche\n", c1);
      if (!i2cWrite(WS_ADDR_PCF85063, 0x00, c1 & ~0x20))
        Serial.println("[rtc] ERREUR ecriture Control_1 (effacement STOP)");
    }
  }

  // Audio
  pinMode(WS_PIN_PA_EN, OUTPUT);
  digitalWrite(WS_PIN_PA_EN, LOW);
  i2s.setPins(WS_PIN_I2S_BCLK, WS_PIN_I2S_WS, WS_PIN_I2S_DOUT, WS_PIN_I2S_DIN, WS_PIN_I2S_MCLK);
  if (i2s.begin(I2S_MODE_STD, WS_AUDIO_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    audioOk = es8311Init();
    if (audioOk) xTaskCreatePinnedToCore(audioTaskFn, "audio", 3072, nullptr, 3, &audioTask, 0);
    if (audioOk && AUDIO_CODEC_SUSPEND) codecSuspend();   // ampli coupé au démarrage : codec en veille
  }
}

// =================================================================== Écran
Arduino_GFX* gfx() { return canvas; }

void setRotation(uint8_t r) {
  rot = r & 3;
  if (canvas) canvas->setRotation(rot);
  markAllDirty();
}

void markDirty(int x, int y, int w, int h) {
  if (w <= 0 || h <= 0) return;
  switch (rot) {
    case 0: dirtyNativeRows(y, y + h - 1); break;
    case 2: dirtyNativeRows(WS_LCD_H - y - h, WS_LCD_H - 1 - y); break;
    case 1: dirtyNativeRows(x, x + w - 1); break;                       // ligne native = x
    default: dirtyNativeRows(WS_LCD_H - x - w, WS_LCD_H - 1 - x); break; // ligne native = max_x - x
  }
}
void markAllDirty() { dirtyY0 = 0; dirtyY1 = WS_LCD_H - 1; }

void flush() {
  if (!lcdOk || dirtyY1 < dirtyY0) return;
  int y0 = dirtyY0 & ~1;                 // fenêtre alignée : début pair, fin impaire
  int y1 = dirtyY1 | 1;
  if (y1 > WS_LCD_H - 1) y1 = WS_LCD_H - 1;
  uint16_t* fb = canvas->getFramebuffer();
  panel->draw16bitRGBBitmap(0, y0, fb + (int32_t)y0 * WS_LCD_W, WS_LCD_W, y1 - y0 + 1);
  dirtyY0 = WS_LCD_H; dirtyY1 = -1;
}

void displaySleep() {
  if (!lcdOk) return;
  panel->setBrightness(0);
  panel->displayOff();
}
void displayWake() {
  if (!lcdOk) return;
  panel->displayOn();
}
void setBrightness(uint8_t v) { if (lcdOk) panel->setBrightness(v); }

// =================================================================== Tactile
bool touchEnabled() { return tpOk; }
bool touchIntActive() { return tpOk && digitalRead(WS_PIN_TP_INT) == LOW; }

bool touchRead(int16_t& x, int16_t& y) {
  if (!tpOk) return false;
  uint8_t b[5];
  if (!i2cRead(WS_ADDR_FT3168, 0x02, b, 5)) return false;
  if ((b[0] & 0x0F) == 0) return false;
  int nx = ((b[1] & 0x0F) << 8) | b[2];
  int ny = ((b[3] & 0x0F) << 8) | b[4];
  if (nx >= WS_LCD_W || ny >= WS_LCD_H) return false;
  switch (rot) {
    case 0: x = nx; y = ny; break;
    case 1: x = ny; y = WS_LCD_W - 1 - nx; break;
    case 2: x = WS_LCD_W - 1 - nx; y = WS_LCD_H - 1 - ny; break;
    default: x = WS_LCD_H - 1 - ny; y = nx; break;
  }
  return true;
}

// =================================================================== Bouton
bool bootPressed() { return digitalRead(WS_PIN_BTN_BOOT) == LOW; }

// =================================================================== Batterie
int batteryLevel() {
  if (!pmuOk) return -1;
  int st = i2cRead8(WS_ADDR_AXP2101, 0x00);         // bit 3 : batterie présente
  if (st < 0 || !(st & 0x08)) return -1;
  int p = i2cRead8(WS_ADDR_AXP2101, 0xA4);          // pourcentage de la jauge
  return (p >= 0 && p <= 100) ? p : -1;
}

bool vbusPresent() {
  if (!pmuOk) return true;
  int st = i2cRead8(WS_ADDR_AXP2101, 0x00);         // bit 5 : VBUS good
  return st < 0 || (st & 0x20);
}

// =================================================================== Vibreur
bool setVibration(uint8_t) { return true; }   // pas de moteur sur cette carte

// =================================================================== IMU
bool imuEnabled() { return imuOk; }
bool imuGetAccel(float* ax, float* ay, float* az) {
  if (!imuOk) return false;
  uint8_t b[6];
  if (!i2cRead(imuAddr, 0x35, b, 6)) return false;
  *ax = (int16_t)(b[0] | (b[1] << 8)) / IMU_LSB_PER_G;
  *ay = (int16_t)(b[2] | (b[3] << 8)) / IMU_LSB_PER_G;
  *az = (int16_t)(b[4] | (b[5] << 8)) / IMU_LSB_PER_G;
  return true;
}

// =================================================================== RTC
bool rtcEnabled() { return rtcOk; }
bool rtcOscStopped() { return rtcOs; }
bool rtcGet(DateTime& dt) {
  rtcOs = false;
  if (!rtcOk) return false;
  uint8_t b[7];
  if (!i2cRead(WS_ADDR_PCF85063, 0x04, b, 7)) return false;
  rtcOs = (b[0] & 0x80) != 0;
  if (rtcOs) return false;                 // OS : oscillateur arrêté, heure invalide
  dt.seconds = bcd2bin(b[0] & 0x7F);
  dt.minutes = bcd2bin(b[1] & 0x7F);
  dt.hours   = bcd2bin(b[2] & 0x3F);
  dt.day     = bcd2bin(b[3] & 0x3F);
  dt.weekDay = b[4] & 0x07;
  dt.month   = bcd2bin(b[5] & 0x1F);
  dt.year    = 2000 + bcd2bin(b[6]);
  return true;
}
bool rtcSet(const DateTime& dt) {
  if (!rtcOk) return false;
  Wire.beginTransmission(WS_ADDR_PCF85063);
  Wire.write(0x04);
  Wire.write(bin2bcd(dt.seconds) & 0x7F);           // efface aussi le drapeau OS
  Wire.write(bin2bcd(dt.minutes));
  Wire.write(bin2bcd(dt.hours));
  Wire.write(bin2bcd(dt.day));
  Wire.write(dt.weekDay & 0x07);
  Wire.write(bin2bcd(dt.month));
  Wire.write(bin2bcd(dt.year % 100));
  return Wire.endTransmission() == 0;
}

// =================================================================== Son
bool audioEnabled() { return audioOk; }
void audioSetVolume(uint8_t v) { volume = v; }
void audioTone(uint16_t freq, uint32_t ms) {
  if (!audioOk) return;
  pcmActive = false;   // un bip remplace la lecture PCM en cours
  toneFreq = freq;
  toneEndAt = millis() + ms;
  toneActive = true;
  if (audioTask) xTaskNotifyGive(audioTask);
}
void audioPlayPcm(const uint8_t* data, uint32_t len, uint16_t rate, bool loop) {
  if (!audioOk || !data || !len || !rate || rate > WS_AUDIO_RATE) return;
  pcmActive = false;   // la tâche termine son tampon en cours avant de voir les nouveaux paramètres
  toneActive = false;
  pcmData = data;
  pcmLen = len;
  pcmRate = rate;
  pcmLoop = loop;
  pcmRestart = true;
  pcmActive = true;
  if (audioTask) xTaskNotifyGive(audioTask);
}
bool audioPlaying() { return toneActive || pcmActive; }
void audioStop() { toneActive = false; pcmActive = false; }
void audioAmpOn() {
  if (!audioOk || ampOn) return;
  if (AUDIO_CODEC_SUSPEND) codecResume();   // codec réveillé AVANT l'ampli (pas de « pop »)
  digitalWrite(WS_PIN_PA_EN, HIGH);
  ampOn = true;
}
bool audioAmpIsOn() { return ampOn; }
void audioAmpOff() {
  if (ampOn) { digitalWrite(WS_PIN_PA_EN, LOW); ampOn = false; }
  if (audioOk && AUDIO_CODEC_SUSPEND) codecSuspend();   // ampli coupé AVANT le codec
}
}  // namespace board
