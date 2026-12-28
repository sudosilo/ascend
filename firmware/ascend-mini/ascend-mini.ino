// Ascend Mini
// v8 BLUE PHONE EDIT: the six characters and the red glitch power-downs from Ascend v2.1
// Ascend for the Waveshare ESP32-C6 1.47 inch boards (mini displays).
// Touch board (ESP32-C6-Touch-LCD-1.47): JD9853 screen, AXS5106L touch, QMI8658 6 axis IMU.
// Plain board (ESP32-C6-LCD-1.47): ST7789 screen, BOOT button only.
// The board type is found at boot by looking for the touch chip and IMU on I2C.
// Tilt steers, a tap jumps, holding the tap at the top of a jump floats.
// Touch zones mode works like the web game: left third, middle jump, right third.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "game_types.h"
#include "deck_scores.h"

#define FW_NAME "ascend-mini"
// Dick Deck menu reads this to name the game in its slot
__attribute__((used)) const char DECK_NAME[] = "DDNAME:Ascend";
#define FW_VERSION "8"

#define SW 172
#define SH 320

// touch board pins
#define T_SCK 1
#define T_MOSI 2
#define T_CS 14
#define T_DC 15
#define T_RST 22
#define T_BL 23
#define T_SDA 18
#define T_SCL 19
#define T_TP_RST 20
#define T_TP_INT 21

// plain board pins
#define P_SCK 7
#define P_MOSI 6
#define P_CS 14
#define P_DC 15
#define P_RST 21
#define P_BL 22

#define PIN_BOOT 9

#define TOUCH_ADDR 0x63

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
Preferences prefs;

bool touchBoard = false;
bool hasTouch = false;
bool hasImu = false;
uint8_t imuAddr = 0x6B;

// ---------- colors ----------
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
uint16_t hsv(float h, float s, float v) {
  h = fmodf(h, 360.0f); if (h < 0) h += 360.0f;
  float c = v * s, x = c * (1 - fabsf(fmodf(h / 60.0f, 2) - 1)), m = v - c;
  float r, g, b;
  if (h < 60) { r = c; g = x; b = 0; } else if (h < 120) { r = x; g = c; b = 0; }
  else if (h < 180) { r = 0; g = c; b = x; } else if (h < 240) { r = 0; g = x; b = c; }
  else if (h < 300) { r = x; g = 0; b = c; } else { r = c; g = 0; b = x; }
  return rgb((r + m) * 255, (g + m) * 255, (b + m) * 255);
}

#define C_WHITE 0xFFFF
#define C_BLACK 0x0000
#define C_GOLD rgb(255, 224, 102)
#define C_RED rgb(255, 68, 102)
#define C_BLUE rgb(61, 139, 255)
#define C_DIM rgb(96, 96, 112)
#define C_PLAYER rgb(232, 232, 208)

Zone zones[5];
void initZones() {
  zones[0] = { "NIGHT CLIMB", rgb(13, 13, 20), rgb(20, 18, 40), 200 };
  zones[1] = { "DUSK", rgb(40, 14, 44), rgb(90, 30, 60), 320 };
  zones[2] = { "CLOUD KINGDOM", rgb(24, 40, 80), rgb(50, 80, 130), 190 };
  zones[3] = { "NORTHERN LIGHTS", rgb(6, 18, 30), rgb(10, 50, 50), 150 };
  zones[4] = { "EMERALD NIGHT", rgb(4, 24, 14), rgb(10, 40, 24), 110 };
}
#define ZONE_M 500

// ---------- display setup ----------
void jd9853Init() {
  static const uint8_t ops[] = {
    BEGIN_WRITE, WRITE_COMMAND_8, 0x11, END_WRITE, DELAY, 120,
    BEGIN_WRITE,
    WRITE_C8_D16, 0xDF, 0x98, 0x53,
    WRITE_C8_D8, 0xB2, 0x23,
    WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 4, 0x00, 0x47, 0x00, 0x6F,
    WRITE_COMMAND_8, 0xBB, WRITE_BYTES, 6, 0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,
    WRITE_C8_D16, 0xC0, 0x44, 0xA4,
    WRITE_C8_D8, 0xC1, 0x16,
    WRITE_COMMAND_8, 0xC3, WRITE_BYTES, 8, 0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,
    WRITE_COMMAND_8, 0xC4, WRITE_BYTES, 12, 0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A, 0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,
    WRITE_COMMAND_8, 0xC8, WRITE_BYTES, 32,
    0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
    0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
    WRITE_COMMAND_8, 0xD0, WRITE_BYTES, 5, 0x04, 0x06, 0x6B, 0x0F, 0x00,
    WRITE_C8_D16, 0xD7, 0x00, 0x30,
    WRITE_C8_D8, 0xE6, 0x14,
    WRITE_C8_D8, 0xDE, 0x01,
    WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 5, 0x03, 0x13, 0xEF, 0x35, 0x35,
    WRITE_COMMAND_8, 0xC1, WRITE_BYTES, 3, 0x14, 0x15, 0xC0,
    WRITE_C8_D16, 0xC2, 0x06, 0x3A,
    WRITE_C8_D16, 0xC4, 0x72, 0x12,
    WRITE_C8_D8, 0xBE, 0x00,
    WRITE_C8_D8, 0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x01, 0x02, 0x00,
    WRITE_C8_D8, 0xDE, 0x00,
    WRITE_C8_D8, 0x35, 0x00,
    WRITE_C8_D8, 0x3A, 0x05,
    WRITE_COMMAND_8, 0x2A, WRITE_BYTES, 4, 0x00, 0x22, 0x00, 0xCD,
    WRITE_COMMAND_8, 0x2B, WRITE_BYTES, 4, 0x00, 0x00, 0x01, 0x3F,
    WRITE_C8_D8, 0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_C8_D8, 0xDE, 0x00,
    WRITE_C8_D8, 0x36, 0x00,
    WRITE_COMMAND_8, 0x21,
    END_WRITE, DELAY, 10,
    BEGIN_WRITE, WRITE_COMMAND_8, 0x29, END_WRITE
  };
  bus->batchOperation(ops, sizeof(ops));
}

// ---------- touch ----------
// Same sequence as Waveshare's AXS5106L driver: long reset, interrupt flag,
// register write with a stop, then a separate read.
volatile bool touchIrq = false;
bool touchDown = false;
int touchX = 0, touchY = 0;
uint32_t lastTouchMs = 0, lastTouchPoll = 0;
void IRAM_ATTR onTouchIrq() { touchIrq = true; }

void touchInit() {
  pinMode(T_TP_RST, OUTPUT);
  digitalWrite(T_TP_RST, LOW);
  delay(200);
  digitalWrite(T_TP_RST, HIGH);
  delay(300);
  pinMode(T_TP_INT, INPUT_PULLUP);
  attachInterrupt(T_TP_INT, onTouchIrq, FALLING);
  hasTouch = true;
}

bool touchFetch(uint8_t *d) {
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(0x01);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom((uint16_t)TOUCH_ADDR, (size_t)14, true) != 14) return false;
  for (int i = 0; i < 14; i++) d[i] = Wire.read();
  return true;
}

void touchRead() {
  if (!hasTouch) { touchDown = false; return; }
  uint32_t now = millis();
  bool due = touchIrq || digitalRead(T_TP_INT) == LOW || now - lastTouchPoll > 40;
  if (due) {
    touchIrq = false;
    lastTouchPoll = now;
    uint8_t d[14];
    if (touchFetch(d)) {
      uint8_t n = d[1];
      if (n >= 1 && n <= 5) {
        int rx = ((d[2] & 0x0F) << 8) | d[3];
        int ry = ((d[4] & 0x0F) << 8) | d[5];
        touchX = constrain(SW - 1 - rx, 0, SW - 1);
        touchY = constrain(ry, 0, SH - 1);
        touchDown = true;
        lastTouchMs = now;
      } else if (n == 0) {
        touchDown = false;
      }
    }
  }
  if (touchDown && now - lastTouchMs > 120) touchDown = false;
}

bool i2cPing(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

uint8_t i2cReadReg(uint8_t addr, uint8_t reg, bool &ok) {
  ok = false;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom((uint16_t)addr, (size_t)1, true) != 1) return 0;
  ok = true;
  return Wire.read();
}

// The touch board is only picked when its IMU answers with its real chip id.
// A plain board has nothing on GPIO18 and 19, so a bus that acks every address
// (floating lines) or a missing chip id both fall back to the plain board.
void detectBoard() {
  pinMode(T_SDA, INPUT_PULLUP);
  pinMode(T_SCL, INPUT_PULLUP);
  delay(5);
  bool linesHigh = digitalRead(T_SDA) == HIGH && digitalRead(T_SCL) == HIGH;
  if (!linesHigh) { touchBoard = false; return; }
  Wire.begin(T_SDA, T_SCL);
  Wire.setClock(100000);
  if (i2cPing(0x10) || i2cPing(0x77)) { Wire.end(); touchBoard = false; return; }
  bool ok;
  for (uint8_t a : { (uint8_t)0x6B, (uint8_t)0x6A }) {
    uint8_t id = i2cReadReg(a, 0x00, ok);
    if (ok && id == 0x05) { hasImu = true; imuAddr = a; break; }
  }
  if (!hasImu) { Wire.end(); touchBoard = false; return; }
  touchBoard = true;
  Wire.setClock(400000);
  touchInit();
}

void setupDisplay() {
  // the microSD slot shares the screen's SPI lines on both boards, so keep the card off the bus
  pinMode(4, OUTPUT);
  digitalWrite(4, HIGH);
  if (touchBoard) {
    bus = new Arduino_ESP32SPI(T_DC, T_CS, T_SCK, T_MOSI, GFX_NOT_DEFINED);
    panel = new Arduino_ST7789(bus, T_RST, 0, false, SW, SH, 34, 0, 34, 0);
    panel->begin(40000000);
    jd9853Init();
    panel->setRotation(0);
    pinMode(T_BL, OUTPUT);
    digitalWrite(T_BL, HIGH);
  } else {
    bus = new Arduino_ESP32SPI(P_DC, P_CS, P_SCK, P_MOSI, GFX_NOT_DEFINED);
    panel = new Arduino_ST7789(bus, P_RST, 0, true, SW, SH, 34, 0, 34, 0);
    panel->begin(40000000);
    pinMode(P_BL, OUTPUT);
    digitalWrite(P_BL, HIGH);
  }
  panel->fillScreen(C_BLACK);
  cv = new Arduino_Canvas(SW, SH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
}

// ---------- IMU ----------
void imuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(imuAddr);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}
void imuInit() {
  if (!hasImu) return;
  imuWrite(0x60, 0xB0);   // soft reset
  delay(30);
  imuWrite(0x02, 0x40);   // auto increment, little endian
  imuWrite(0x03, 0x05);   // accel 2g
  imuWrite(0x08, 0x01);   // accel on
  delay(20);
}
float accX = 0, accY = 0, accZ = 1;
float accMag = 1, magAvg = 1;
void imuRead() {
  if (!hasImu) return;
  Wire.beginTransmission(imuAddr);
  Wire.write(0x35);
  if (Wire.endTransmission(false) != 0) return;
  if (Wire.requestFrom((uint16_t)imuAddr, (size_t)6, true) != 6) return;
  uint8_t b[6];
  for (int i = 0; i < 6; i++) b[i] = Wire.read();
  int16_t x = (int16_t)(b[0] | (b[1] << 8));
  int16_t y = (int16_t)(b[2] | (b[3] << 8));
  int16_t z = (int16_t)(b[4] | (b[5] << 8));
  float fx = x / 16384.0f, fy = y / 16384.0f, fz = z / 16384.0f;
  accZ = fz;
  accMag = sqrtf(fx * fx + fy * fy + fz * fz);
  magAvg += (accMag - magAvg) * 0.05f;
  accX += (fx - accX) * 0.35f;
  accY += (fy - accY) * 0.35f;
}

// ---------- settings ----------
bool onDeck = false;   // started from the Dick Deck menu
uint8_t ctrlMode = 0;   // 0 tilt, 1 touch zones
uint8_t tiltAxis = 0;   // 0 X, 1 Y
uint8_t tiltFlip = 0;
uint32_t bestH = 0;
uint8_t hero = 0;       // which character, 0 is the classic block
float tiltZero = 0;

float tiltRaw() { return tiltAxis == 0 ? accX : accY; }
float tiltValue() {
  float t = tiltRaw() - tiltZero;
  if (tiltFlip) t = -t;
  return t;
}

// ---------- game ----------
#define PW 10
#define PH 14
#define GRAV 0.30f
#define JUMP_V -8.6f
#define SPRING_V -13.0f
#define BUBBLE_GRAV 0.07f
#define MAX_FALL 9.0f
#define CHUTE_FALL 1.3f
#define SPEED 2.8f
#define COYOTE 7
#define NPLAT 22
#define NPART 60
#define NSTAR 36

enum { T_NORMAL, T_MOVE, T_SPRING };


Plat plats[NPLAT];
Part parts[NPART];
Star stars[NSTAR];

float px, py, pvx, pvy;
bool grounded;
int onPlat;
int coyote;
int fallFrames;
bool chute;
int rocketT;
float camY;
float genY;
float startY;
uint32_t heightM;
uint32_t coins, gems;
int zoneIdx;
int bannerT;
uint32_t frameN;
bool newBest;
int newRank = -1;
int glitchT = 0;        // frames left on a glitch
uint8_t glitchKind = 0;
int platsSinceGlitch = 0;
uint32_t glitchBannerF = 0;
DeckScores scores;

enum { S_TITLE, S_PLAY, S_OVER };
uint8_t state = S_TITLE;
int overT = 0;

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }

void burst(float x, float y, int n, uint16_t col, float sp) {
  for (int k = 0; k < n; k++) {
    for (int i = 0; i < NPART; i++) {
      if (parts[i].life <= 0) {
        float a = frand(0, 6.283f), s = frand(0.3f, sp);
        parts[i] = { x, y, cosf(a) * s, sinf(a) * s - 0.6f, (int16_t)frand(14, 30), col };
        break;
      }
    }
  }
}

float glitchX(const Plat &p) { return ((int)p.y & 1) ? p.x + 6 : p.x + p.w - 6; }

void genPlat(int i) {
  float diff = min(1.0f, heightM / 2500.0f);
  float gap = frand(44, 60 + diff * 22);
  genY -= gap;
  Plat &p = plats[i];
  p.w = frand(34 - diff * 8, 62 - diff * 14);
  p.x = frand(0, SW - p.w);
  p.y = genY;
  p.live = true;
  float r = frand(0, 1);
  p.type = T_NORMAL;
  p.vx = 0;
  if (r < 0.12f + diff * 0.18f) { p.type = T_MOVE; p.vx = frand(0.5f, 1.0f + diff) * (frand(0, 1) < 0.5f ? -1 : 1); }
  else if (r < 0.18f + diff * 0.2f) p.type = T_SPRING;
  p.coin = frand(0, 1) < 0.45f;
  p.gem = !p.coin && frand(0, 1) < 0.18f;
  p.rocket = !p.coin && !p.gem && frand(0, 1) < 0.035f;
  // glitches sit at the edge of wide still platforms so they can be dodged
  platsSinceGlitch++;
  p.glitch = !p.rocket && p.type == T_NORMAL && p.w >= 44 && platsSinceGlitch > 18 && frand(0, 1) < 0.3f;
  if (p.glitch) platsSinceGlitch = 0;
}

void newGame() {
  for (int i = 0; i < NPART; i++) parts[i].life = 0;
  for (int i = 0; i < NSTAR; i++) stars[i] = { frand(0, SW), frand(0, SH), (uint8_t)frand(1, 4) };
  startY = 290;
  genY = 300;
  heightM = 0;
  // ground slab
  plats[0] = { 0, 300, (float)SW, 0, T_NORMAL, true, false, false, false, false };
  genY = 300;
  for (int i = 1; i < NPLAT; i++) genPlat(i);
  px = SW / 2 - PW / 2; py = 300 - PH; pvx = 0; pvy = 0;
  grounded = true; onPlat = 0; coyote = 0; fallFrames = 0; chute = false; rocketT = 0;
  camY = 0;
  coins = 0; gems = 0;
  zoneIdx = 0; bannerT = 90;
  glitchT = 0;
  newBest = false;
  newRank = -1;
  tiltZero = tiltRaw();
}

bool tapPressed = false;
bool jumpPressed = false, jumpHeld = false, leftHeld = false, rightHeld = false;
bool prevTouch = false, prevBoot = false;
uint32_t lastBootPress = 0;
int autoDir = 1;

void readInput() {
  touchRead();
  imuRead();
  bool boot = digitalRead(PIN_BOOT) == LOW;
  jumpPressed = false;
  tapPressed = (boot && !prevBoot) || (touchDown && !prevTouch);
  leftHeld = rightHeld = false;
  jumpHeld = boot;
  if (boot && !prevBoot) {
    jumpPressed = true;
    if (!touchBoard) {
      if (millis() - lastBootPress < 280) autoDir = -autoDir;
      lastBootPress = millis();
    }
  }
  // a quick flick of the board jumps too
  static uint32_t lastFlick = 0;
  if (hasImu && fabsf(accMag - magAvg) > 0.45f && millis() - lastFlick > 300) {
    lastFlick = millis();
    jumpPressed = true;
  }
  if (touchDown) {
    if (ctrlMode == 0) {
      jumpHeld = true;
      if (!prevTouch) jumpPressed = true;
    } else {
      if (touchX < SW / 3) leftHeld = true;
      else if (touchX > SW * 2 / 3) rightHeld = true;
      else { jumpHeld = true; if (!prevTouch) jumpPressed = true; }
    }
  }
  prevTouch = touchDown;
  prevBoot = boot;
}

bool overlapX(float x, float w) {
  for (int s = -1; s <= 1; s++) {
    float cx = px + s * SW;
    if (cx + PW > x && cx < x + w) return true;
  }
  return false;
}

void doJump(float v) {
  pvy = v;
  grounded = false;
  coyote = 0;
  chute = false;
  fallFrames = 0;
  burst(px + PW / 2, py + PH, 6, C_WHITE, 1.2f);
}

void update() {
  frameN++;
  // horizontal
  float target = 0;
  if (!touchBoard) target = autoDir * SPEED * 0.8f;
  else if (ctrlMode == 0 && hasImu) {
    float t = tiltValue();
    if (fabsf(t) < 0.04f) t = 0;
    target = constrain(t * 9.0f, -1.0f, 1.0f) * SPEED;
  } else {
    if (leftHeld) target = -SPEED;
    if (rightHeld) target = SPEED;
  }
  pvx += (target - pvx) * (grounded ? 0.35f : 0.18f);

  // moving platforms
  for (int i = 0; i < NPLAT; i++) {
    Plat &p = plats[i];
    if (!p.live || p.type != T_MOVE) continue;
    p.x += p.vx;
    if (p.x < 0) { p.x = 0; p.vx = -p.vx; }
    if (p.x + p.w > SW) { p.x = SW - p.w; p.vx = -p.vx; }
  }

  if (grounded && onPlat >= 0 && plats[onPlat].type == T_MOVE) px += plats[onPlat].vx;

  // jump
  if (jumpPressed && (grounded || coyote > 0) && rocketT == 0) {
    bool spring = grounded && onPlat >= 0 && plats[onPlat].type == T_SPRING;
    doJump(spring ? SPRING_V : JUMP_V);
  }

  // vertical
  if (rocketT > 0) {
    rocketT--;
    pvy = -7.5f;
    burst(px + PW / 2, py + PH, 2, frand(0, 1) < 0.5f ? C_GOLD : C_RED, 1.5f);
    if (rocketT == 0) pvy = -5.0f;
  } else {
    float g = GRAV;
    if (chute) g = 0.06f;
    else if (jumpHeld && pvy < 0 && pvy > -2.5f) g = BUBBLE_GRAV;
    pvy += g;
    if (pvy > MAX_FALL) pvy = MAX_FALL;
    if (chute && pvy > CHUTE_FALL) pvy = CHUTE_FALL;
  }

  float prevBottom = py + PH;
  px += pvx;
  py += pvy;
  if (px < -PW) px += SW;
  if (px > SW) px -= SW;

  bool wasGrounded = grounded;
  grounded = false;
  onPlat = -1;
  if (pvy >= 0 && rocketT == 0) {
    for (int i = 0; i < NPLAT; i++) {
      Plat &p = plats[i];
      if (!p.live) continue;
      if (prevBottom <= p.y + 1 && py + PH >= p.y && overlapX(p.x, p.w)) {
        py = p.y - PH;
        if (!wasGrounded && pvy > 2.5f) burst(px + PW / 2, py + PH, 5, hsv(zones[zoneIdx].hue, 0.6f, 1), 1.4f);
        pvy = 0;
        grounded = true;
        onPlat = i;
        chute = false;
        fallFrames = 0;
        break;
      }
    }
  }
  if (grounded) coyote = COYOTE;
  else if (coyote > 0) coyote--;

  if (!grounded && pvy > 0 && rocketT == 0) {
    fallFrames++;
    if (fallFrames > 70 && !chute) chute = true;
  }

  // pickups
  for (int i = 0; i < NPLAT; i++) {
    Plat &p = plats[i];
    if (!p.live) continue;
    float ix = p.x + p.w / 2, iy = p.y - 10;
    if (p.glitch && fabsf(px + PW / 2 - glitchX(p)) < 8 && fabsf(py + PH / 2 - iy) < 10) {
      p.glitch = false;
      glitchKind = (glitchKind + 1 + (int)frand(0, 3.99f)) % 5;   // never the same one twice in a row
      glitchT = 480;
      burst(glitchX(p), iy, 14, C_RED, 2.0f);
    }
    if (!(p.coin || p.gem || p.rocket)) continue;
    if (fabsf(px + PW / 2 - ix) < 9 && fabsf(py + PH / 2 - iy) < 11) {
      if (p.coin) { coins++; burst(ix, iy, 8, C_GOLD, 1.6f); }
      if (p.gem) { gems++; coins += 5; burst(ix, iy, 12, hsv(frameN * 3, 0.7f, 1), 2.0f); }
      if (p.rocket) { rocketT = 120; chute = false; burst(ix, iy, 16, C_RED, 2.2f); }
      p.coin = p.gem = p.rocket = false;
    }
  }

  // camera and height
  float want = py - 140;
  if (want < camY) camY += (want - camY) * 0.15f;
  float h = (startY - py) / 4.0f;
  if (h > heightM) heightM = (uint32_t)h;
  int z = (heightM / ZONE_M) % 5;
  if (z != zoneIdx) { zoneIdx = z; bannerT = 100; }
  if (bannerT > 0) bannerT--;

  // recycle platforms
  for (int i = 0; i < NPLAT; i++) {
    if (plats[i].live && plats[i].y > camY + SH + 30) plats[i].live = false;
  }
  if (glitchT > 0) glitchT--;
  while (genY > camY - 60) {
    int slot = -1;
    for (int i = 0; i < NPLAT; i++) if (!plats[i].live) { slot = i; break; }
    if (slot < 0) break;
    genPlat(slot);
  }

  // particles
  for (int i = 0; i < NPART; i++) {
    Part &q = parts[i];
    if (q.life <= 0) continue;
    q.x += q.vx; q.y += q.vy; q.vy += 0.08f; q.life--;
  }

  // fall out
  if (py > camY + SH + 20) {
    state = S_OVER;
    overT = 0;
    newRank = scores.add(heightM);
    newBest = newRank == 0;
    bestH = scores.best();
  }
}

// ---------- drawing ----------
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}

void drawSky() {
  Zone &z = zones[zoneIdx];
  cv->fillScreen(z.sky);
  // soft band near the top
  cv->fillRect(0, 0, SW, 40, z.sky2);
  for (int i = 0; i < NSTAR; i++) {
    Star &s = stars[i];
    float sy = fmodf(s.y - camY * (0.08f * s.z), SH);
    if (sy < 0) sy += SH;
    uint16_t c = s.z == 3 ? C_WHITE : (s.z == 2 ? rgb(170, 170, 200) : rgb(90, 90, 120));
    cv->drawPixel((int)s.x, (int)sy, c);
  }
  if (zoneIdx == 3) {
    for (int x = 0; x < SW; x += 4) {
      int y = 30 + (int)(sinf((x + frameN) * 0.05f) * 10);
      cv->drawFastVLine(x, y, 14, hsv(140 + x * 0.4f, 0.8f, 0.45f));
    }
  }
}

void drawPlat(const Plat &p) {
  int sx = (int)p.x, sy = (int)(p.y - camY), w = (int)p.w;
  if (sy < -20 || sy > SH + 10) return;
  float hue = zones[zoneIdx].hue;
  uint16_t body, top;
  if (p.type == T_MOVE) { body = rgb(60, 50, 90); top = hsv(hue + 60, 0.7f, 1); }
  else if (p.type == T_SPRING) { body = rgb(80, 40, 50); top = C_RED; }
  else { body = rgb(42, 42, 58); top = hsv(hue + sinf(frameN * 0.03f + p.y) * 20, 0.55f, 0.95f); }
  cv->fillRect(sx, sy, w, 5, body);
  cv->drawFastHLine(sx, sy, w, top);
  // LED chase dots
  int dot = (frameN / 4) % 6;
  for (int x = sx + 2 + dot; x < sx + w - 1; x += 6) cv->drawPixel(x, sy + 3, top);
  if (p.type == T_SPRING) {
    int cx = sx + w / 2;
    cv->drawLine(cx - 4, sy - 1, cx + 4, sy - 4, C_WHITE);
    cv->drawLine(cx - 4, sy - 4, cx + 4, sy - 1, C_WHITE);
  }
  int ix = sx + w / 2, iy = sy - 10;
  float bob = sinf((frameN + p.y) * 0.1f) * 1.5f;
  iy += (int)bob;
  if (p.coin) {
    cv->fillCircle(ix, iy, 3, C_GOLD);
    cv->drawPixel(ix - 1, iy - 1, C_WHITE);
  }
  if (p.gem) {
    uint16_t gc = hsv(frameN * 3 + p.y, 0.6f, 1);
    cv->fillTriangle(ix, iy - 5, ix - 4, iy, ix + 4, iy, gc);
    cv->fillTriangle(ix, iy + 5, ix - 4, iy, ix + 4, iy, gc);
  }
  if (p.glitch) {
    int gx = (int)glitchX(p), j = (int)(frameN / 10) % 3 - 1;
    cv->fillRect(gx - 5 + j, iy - 5, 10, 4, C_RED);
    cv->fillRect(gx - 5 - j, iy - 1, 10, 3, rgb(195, 18, 47));
    cv->fillRect(gx - 5 + j, iy + 2, 10, 4, C_RED);
    cv->fillRect(gx - 1, iy - 4, 2, 5, C_WHITE);
    cv->fillRect(gx - 1, iy + 3, 2, 2, C_WHITE);
    cv->drawPixel(gx + 6 + j, iy, C_BLUE);
  }
  if (p.rocket) {
    cv->fillRect(ix - 2, iy - 4, 5, 8, C_WHITE);
    cv->fillTriangle(ix - 2, iy - 4, ix + 2, iy - 4, ix, iy - 8, C_RED);
    cv->fillTriangle(ix - 4, iy + 4, ix - 2, iy, ix - 2, iy + 4, C_RED);
    cv->fillTriangle(ix + 4, iy + 4, ix + 2, iy, ix + 2, iy + 4, C_RED);
  }
}

// ---------- characters ----------
// Looks only. Rects sit in the 10 x 14 body box and face right.
#define NHERO 6
const char *heroNames[NHERO] = { "BLOCK", "SPROCKET", "CROAKER", "COSMO", "WADDLES", "WISP" };
#define HC(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))
const HRect heroRects[] = {
  { 1, HC(159, 179, 217), 4, -2, 2, 3 }, { 1, HC(255, 68, 102), 4, -4, 3, 2 }, { 1, HC(159, 179, 217), 1, 0, 8, 6 },
  { 1, HC(20, 32, 63), 3, 2, 6, 3 }, { 1, HC(68, 224, 255), 4, 3, 1, 1 }, { 1, HC(68, 224, 255), 7, 3, 1, 1 },
  { 1, HC(125, 146, 189), 0, 7, 10, 5 }, { 1, HC(61, 139, 255), 3, 8, 5, 3 }, { 1, HC(255, 210, 26), 5, 9, 1, 1 },
  { 2, HC(53, 196, 106), 1, -1, 4, 4 }, { 2, HC(53, 196, 106), 6, -1, 4, 4 }, { 2, 0xFFFF, 2, 0, 3, 2 }, { 2, 0xFFFF, 7, 0, 3, 2 },
  { 2, 0x0000, 4, 0, 1, 2 }, { 2, 0x0000, 9, 0, 1, 2 }, { 2, HC(53, 196, 106), 0, 3, 10, 4 }, { 2, HC(15, 90, 48), 3, 5, 6, 1 },
  { 2, HC(53, 196, 106), 1, 7, 8, 5 }, { 2, HC(200, 245, 168), 4, 8, 5, 4 }, { 2, HC(61, 139, 255), 0, 7, 10, 1 },
  { 3, HC(138, 155, 192), -2, 6, 3, 5 }, { 3, HC(242, 246, 255), 0, 0, 10, 6 }, { 3, HC(31, 79, 176), 3, 1, 7, 4 }, { 3, HC(191, 224, 255), 5, 2, 2, 1 },
  { 3, HC(223, 231, 247), 1, 6, 8, 6 }, { 3, HC(255, 140, 26), 1, 8, 8, 1 },
  { 4, HC(255, 210, 26), -2, 7, 3, 2 }, { 4, HC(255, 210, 26), 2, 0, 7, 6 }, { 4, HC(255, 140, 26), 8, 3, 4, 2 }, { 4, HC(255, 210, 26), 0, 6, 9, 6 },
  { 4, HC(232, 180, 0), 2, 8, 4, 2 }, { 4, HC(61, 139, 255), 2, -1, 7, 2 }, { 4, 0x0000, 6, 2, 1, 2 },
  { 5, HC(61, 139, 255), 4, -3, 2, 4 }, { 5, HC(61, 139, 255), 2, 0, 6, 4 }, { 5, HC(61, 139, 255), 0, 4, 10, 10 }, { 5, HC(140, 196, 255), 2, 4, 7, 9 },
  { 5, HC(233, 246, 255), 4, 6, 5, 6 }, { 5, 0x0000, 5, 7, 1, 2 }, { 5, 0x0000, 7, 7, 1, 2 },
};
const uint16_t heroLeg[NHERO] = { 0, HC(109, 127, 166), HC(42, 158, 88), HC(185, 198, 224), HC(255, 140, 26), 0 };

void drawHero(int sx, int sy, uint8_t id, bool left, bool ground, bool moving) {
  int n = sizeof(heroRects) / sizeof(heroRects[0]);
  for (int i = 0; i < n; i++) {
    const HRect &r = heroRects[i];
    if (r.hero != id) continue;
    int rx = left ? PW - r.x - r.w : r.x;
    cv->fillRect(sx + rx, sy + r.y, r.w, r.h, r.col);
  }
  if (heroLeg[id]) {
    int step = moving && ground ? ((frameN / 5) % 2 ? 1 : 2) : 0;
    int lh = ground ? 2 : 1;
    cv->fillRect(sx + 1, sy + 12, 3, step == 1 ? 1 : lh, heroLeg[id]);
    cv->fillRect(sx + 6, sy + 12, 3, step == 2 ? 1 : lh, heroLeg[id]);
  }
}

// ---------- glitches ----------
// Power-downs for the picture only: they rework the finished frame before the score is drawn on top.
const char *glitchNames[5] = { "MIRRORED", "UPSIDE DOWN", "BIG PIXELS", "SCREEN TEAR", "LIGHTS OUT" };
void applyGlitch() {
  if (glitchT <= 0) return;
  uint16_t *fb = cv->getFramebuffer();
  if (!fb) return;
  static uint16_t row[SW];
  if (glitchKind == 0) {
    for (int y = 0; y < SH; y++) {
      uint16_t *l = fb + y * SW;
      for (int x = 0; x < SW / 2; x++) { uint16_t t = l[x]; l[x] = l[SW - 1 - x]; l[SW - 1 - x] = t; }
    }
  } else if (glitchKind == 1) {
    for (int y = 0; y < SH / 2; y++) {
      uint16_t *a = fb + y * SW, *b = fb + (SH - 1 - y) * SW;
      memcpy(row, a, sizeof(row)); memcpy(a, b, sizeof(row)); memcpy(b, row, sizeof(row));
    }
  } else if (glitchKind == 2) {
    const int c = 5;
    for (int y = 0; y < SH; y += c) {
      uint16_t *mid = fb + min(y + c / 2, SH - 1) * SW;
      for (int x = 0; x < SW; x++) row[x] = mid[min(x / c * c + c / 2, SW - 1)];
      for (int k = 0; k < c && y + k < SH; k++) memcpy(fb + (y + k) * SW, row, sizeof(row));
    }
  } else if (glitchKind == 3) {
    const int band = 20;
    for (int b = 0; b * band < SH; b++) {
      int dx = (int)((b * 37 + (frameN / 16) * 23) % 27) - 13;
      for (int y = b * band; y < (b + 1) * band && y < SH; y++) {
        uint16_t *l = fb + y * SW;
        for (int x = 0; x < SW; x++) row[x] = l[(x - dx + SW) % SW];
        memcpy(l, row, sizeof(row));
      }
    }
  } else {
    int cx = (int)px + PW / 2, cy = (int)(py - camY) + PH / 2;
    for (int y = 0; y < SH; y++) {
      int dy = y - cy;
      uint16_t *l = fb + y * SW;
      for (int x = 0; x < SW; x++) {
        int d = (x - cx) * (x - cx) + dy * dy;
        if (d > 56 * 56) l[x] = 0;
        else if (d > 44 * 44) l[x] = (l[x] >> 1) & 0x7BEF;
      }
    }
  }
}

void drawPlayerAt(int sx, int sy) {
  if (rocketT > 0) {
    cv->fillRect(sx + 1, sy + 2, PW - 2, PH - 2, C_WHITE);
    cv->fillTriangle(sx + 1, sy + 2, sx + PW - 2, sy + 2, sx + PW / 2, sy - 5, C_RED);
    cv->fillCircle(sx + PW / 2, sy + 6, 2, C_BLUE);
    return;
  }
  if (chute) {
    int cx = sx + PW / 2;
    cv->fillArc(cx, sy - 14, 13, 0, 180, 360, C_RED);
    cv->drawLine(cx - 12, sy - 14, sx, sy, rgb(204, 34, 68));
    cv->drawLine(cx + 12, sy - 14, sx + PW - 1, sy, rgb(204, 34, 68));
  }
  if (hero > 0) {
    static bool faceLeft = false;
    if (pvx < -0.3f) faceLeft = true; else if (pvx > 0.3f) faceLeft = false;
    drawHero(sx, sy, hero, faceLeft, grounded, fabsf(pvx) > 0.4f);
    return;
  }
  cv->fillRect(sx, sy, PW, PH, C_PLAYER);
  int eye = pvx < -0.3f ? 1 : (pvx > 0.3f ? 5 : 3);
  cv->fillRect(sx + eye, sy + 3, 2, 3, C_BLACK);
  cv->fillRect(sx + eye + 3, sy + 3, 2, 3, C_BLACK);
}

void drawHud() {
  char buf[32];
  snprintf(buf, sizeof(buf), "%lum", (unsigned long)heightM);
  cv->setTextSize(2);
  cv->setTextColor(C_GOLD);
  cv->setCursor(4, 4);
  cv->print(buf);
  snprintf(buf, sizeof(buf), "%lu", (unsigned long)coins);
  int w = strlen(buf) * 6 + 10;
  cv->fillCircle(SW - w - 2, 8, 3, C_GOLD);
  cv->setTextSize(1);
  cv->setTextColor(C_WHITE);
  cv->setCursor(SW - w + 4, 5);
  cv->print(buf);
  snprintf(buf, sizeof(buf), "BEST %lu", (unsigned long)bestH);
  cv->setTextColor(C_DIM);
  cv->setCursor(4, 22);
  cv->print(buf);
  if (rocketT > 0) {
    cv->fillRect(4, 32, rocketT * 50 / 120, 3, C_RED);
  }
  if (glitchT > 0) {
    cv->fillRect(4, 38, glitchT * 50 / 480, 3, C_RED);
    if (glitchT > 390) textC(glitchNames[glitchKind], 134, 1, C_RED);
  }
  if (bannerT > 0) textC(zones[zoneIdx].name, 120, 1, C_WHITE);
  if (ctrlMode == 1 && touchBoard) {
    cv->drawFastVLine(SW / 3, SH - 12, 12, C_DIM);
    cv->drawFastVLine(SW * 2 / 3, SH - 12, 12, C_DIM);
  }
}

void drawWorld() {
  drawSky();
  for (int i = 0; i < NPLAT; i++) if (plats[i].live) drawPlat(plats[i]);
  for (int i = 0; i < NPART; i++) {
    Part &q = parts[i];
    if (q.life <= 0) continue;
    int sy = (int)(q.y - camY);
    if (q.life > 18) cv->fillRect((int)q.x, sy, 2, 2, q.col);
    else cv->drawPixel((int)q.x, sy, q.col);
  }
  int sx = (int)px, sy = (int)(py - camY);
  drawPlayerAt(sx, sy);
  if (sx + PW > SW) drawPlayerAt(sx - SW, sy);
  if (sx < 0) drawPlayerAt(sx + SW, sy);
}

// title screen buttons
Btn bCtrl = { 6, 236, 76, 26 };
Btn bAxis = { 90, 236, 76, 26 };
Btn bFlip = { 6, 268, 160, 26 };
Btn bHero = { 4, 4, 66, 22 };     // changes the character
Btn bMenu = { 112, 4, 56, 22 };   // back to the Dick Deck menu, only shown when started from it

bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s, bool on) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 5, on ? C_BLUE : rgb(13, 20, 48));
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 5, C_BLUE);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(C_WHITE);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}

void drawTitle() {
  frameN++;
  zoneIdx = (millis() / 4000) % 5;
  camY -= 0.6f;
  drawSky();
  if (onDeck && touchBoard) drawBtn(bMenu, "MENU", false);
  if (touchBoard) drawBtn(bHero, heroNames[hero], true);
  int heroY = 9 - (int)(fabsf(sinf(frameN * 0.08f)) * 4);
  if (hero > 0) drawHero(84, heroY, hero, false, true, true);
  else cv->fillRect(84, heroY, PW, PH, C_PLAYER);
  textC("ASCEND", 46, 4, C_GOLD);
  textC("MINI", 82, 2, C_RED);
  char buf[32];
  snprintf(buf, sizeof(buf), "BEST %lum", (unsigned long)bestH);
  textC(buf, 108, 1, C_WHITE);
  if ((millis() / 500) % 2) textC(touchBoard ? "TAP TO CLIMB" : "PRESS BOOT", 136, 1, C_WHITE);

  if (touchBoard) {
    // tilt test bar: the dot moves the way the climber will
    int barY = 176;
    cv->drawRoundRect(16, barY, SW - 32, 16, 8, C_DIM);
    float t = 0;
    if (hasImu) t = constrain((tiltRaw() - tiltZero) * (tiltFlip ? -9.0f : 9.0f), -1.0f, 1.0f);
    int dx = SW / 2 + (int)(t * (SW / 2 - 26));
    cv->fillCircle(dx, barY + 8, 5, C_GOLD);
    textC(hasImu ? "TILT TEST  FLICK OR TAP JUMPS" : "NO TILT SENSOR", barY + 22, 1, C_DIM);
    if (touchDown) cv->fillCircle(touchX, touchY, 6, C_RED);
    drawBtn(bCtrl, ctrlMode == 0 ? "TILT" : "TOUCH", true);
    drawBtn(bAxis, tiltAxis == 0 ? "AXIS X" : "AXIS Y", false);
    drawBtn(bFlip, tiltFlip ? "TILT FLIPPED" : "TILT NORMAL", false);
  } else {
    textC("BOOT JUMPS", 190, 1, C_DIM);
    textC("DOUBLE PRESS TURNS", 204, 1, C_DIM);
  }
  textC(onDeck ? "HOLD BOOT TO EXIT  v" FW_VERSION : "v" FW_VERSION, SH - 12, 1, C_DIM);
}

void drawOver() {
  drawWorld();
  cv->fillRect(10, 40, SW - 20, 236, rgb(10, 18, 40));
  cv->drawRect(10, 40, SW - 20, 236, C_BLUE);
  textC("FELL", 50, 3, C_RED);
  char buf[32];
  snprintf(buf, sizeof(buf), "%lum", (unsigned long)heightM);
  textC(buf, 80, 2, C_GOLD);
  snprintf(buf, sizeof(buf), "COINS %lu  GEMS %lu", (unsigned long)coins, (unsigned long)gems);
  textC(buf, 102, 1, C_WHITE);
  textC(newBest ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 116, 1, C_GOLD);
  textC("HIGH SCORES", 134, 1, C_DIM);
  cv->drawFastHLine(24, 145, SW - 48, C_DIM);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_GOLD : C_WHITE);
    cv->setCursor(22, 152 + i * 16);
    cv->print(scores.list[i].tag);
    snprintf(buf, sizeof(buf), "%lum", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 22 - strlen(buf) * 6, 152 + i * 16);
    cv->print(buf);
  }
  if (scores.count == 0) textC("NONE YET", 156, 1, C_DIM);
  if (overT > 40 && (millis() / 500) % 2) textC("TAP TO CLIMB", 256, 1, C_WHITE);
  if (onDeck && touchBoard) drawBtn(bMenu, "MENU", false);
}

// ---------- Dick Deck ----------
// When Ascend is started from the Dick Deck menu, any reset goes back to the menu,
// and holding BOOT for three seconds exits right away.
uint32_t bootHeldSince = 0;
void deckInit() {
  const esp_partition_t *fac = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (!fac || !run || run == fac) return;
  onDeck = true;
  if (esp_ota_get_boot_partition() != fac) esp_ota_set_boot_partition(fac);
}
void deckPoll() {
  if (!onDeck) return;
  if (digitalRead(PIN_BOOT) == LOW) {
    if (bootHeldSince == 0) bootHeldSince = millis();
    else if (millis() - bootHeldSince > 3000) { cv->fillScreen(0xFFFF); cv->flush(); delay(100); ESP.restart(); }
  } else bootHeldSince = 0;
}

// ---------- main ----------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  initZones();
  deckInit();
  detectBoard();
  setupDisplay();
  imuInit();
  prefs.begin("ascend", false);
  scores.begin(prefs);
  uint32_t oldBest = prefs.getUInt("best", 0);   // best height from before the table existed
  if (oldBest > 0 && scores.count == 0) scores.add(oldBest);
  bestH = scores.best();
  ctrlMode = prefs.getUChar("ctrl", 0);
  tiltAxis = prefs.getUChar("axis", 0);
  tiltFlip = prefs.getUChar("flip", 0);
  hero = prefs.getUChar("hero", 0) % NHERO;
  if (!hasImu) ctrlMode = 1;
  for (int i = 0; i < 10; i++) { imuRead(); delay(5); }
  tiltZero = tiltRaw();
  newGame();
  state = S_TITLE;
  Serial.printf("%s v%s board=%s touch=%d imu=%d\n", FW_NAME, FW_VERSION, touchBoard ? "touch" : "plain", hasTouch, hasImu);
}

uint32_t lastStep = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastStep < 16) { delay(1); return; }
  lastStep = now;

  readInput();
  deckPoll();

  if (state == S_TITLE) {
    if (tapPressed) {
      bool used = false;
      if (touchDown) {
        if (onDeck && inBtn(bMenu, touchX, touchY)) { cv->fillScreen(0xFFFF); cv->flush(); delay(100); ESP.restart(); }
        else if (inBtn(bHero, touchX, touchY)) { hero = (hero + 1) % NHERO; prefs.putUChar("hero", hero); used = true; }
        else if (inBtn(bCtrl, touchX, touchY)) { ctrlMode = hasImu ? 1 - ctrlMode : 1; prefs.putUChar("ctrl", ctrlMode); used = true; }
        else if (inBtn(bAxis, touchX, touchY)) { tiltAxis = 1 - tiltAxis; prefs.putUChar("axis", tiltAxis); tiltZero = tiltRaw(); used = true; }
        else if (inBtn(bFlip, touchX, touchY)) { tiltFlip = 1 - tiltFlip; prefs.putUChar("flip", tiltFlip); used = true; }
      }
      if (!used) { newGame(); state = S_PLAY; jumpPressed = false; }
    }
    drawTitle();
  } else if (state == S_PLAY) {
    update();
    drawWorld();
    applyGlitch();
    drawHud();
  } else {
    overT++;
    for (int i = 0; i < NPART; i++) if (parts[i].life > 0) { parts[i].x += parts[i].vx; parts[i].y += parts[i].vy; parts[i].life--; }
    if (onDeck && touchBoard && tapPressed && touchDown && inBtn(bMenu, touchX, touchY)) { cv->fillScreen(0xFFFF); cv->flush(); delay(100); ESP.restart(); }
    if (overT > 40 && tapPressed) {
      state = S_TITLE;
      if (!touchBoard) { hero = (hero + 1) % NHERO; prefs.putUChar("hero", hero); }   // no touch: a new character every run
    }
    drawOver();
  }
  cv->flush();
}
