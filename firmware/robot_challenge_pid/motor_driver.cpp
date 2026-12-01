#include "motor_driver.h"
#include "config.h"
#include "robot_state.h"

static void pwmKanan(int v) {
  v = constrain(v, 0, 255);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(ENA, v);
#else
  ledcWrite(8, v);
#endif
}

static void pwmKiri(int v) {
  v = constrain(v, 0, 255);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(ENB, v);
#else
  ledcWrite(9, v);
#endif
}

static void kiriMaju(bool maju) {
  digitalWrite(IN3, maju ? LOW : HIGH);
  digitalWrite(IN4, maju ? HIGH : LOW);
}

static void kananMaju(bool maju) {
  digitalWrite(IN1, maju ? LOW : HIGH);
  digitalWrite(IN2, maju ? HIGH : LOW);
}

static int8_t        prevDirL   = 0;
static int8_t        prevDirR   = 0;
static unsigned long kickUntilL = 0;
static unsigned long kickUntilR = 0;
static unsigned long deadUntilL = 0;
static unsigned long deadUntilR = 0;

static void resetStateAntiMacet() {
  prevDirL = prevDirR = 0;
  kickUntilL = kickUntilR = 0;
  deadUntilL = deadUntilR = 0;
}

static int zonaMati(int v, float minP) {
  float a = (float)abs(v);
  if (a >= minP) return constrain((int)a, 0, 255);
  if (a >= minP * 0.45f) return (int)ceilf(minP);
  return 0;
}

// Kompensasi otomatis baterai lemah (Hybrid v44):
// 1) Deadtime REV_DEADTIME_MS saat balik arah (+/-) agar L298N tidak brownout
// 2) Kick-Start PWM_KICK_START HANYA saat mulai dari diam (prevDir == 0),
//    TIDAK saat balik arah aktif agar bodi tidak menyentak/berosilasi (anti gedek-gedek)
static int olahAntiMacetRoda(int cmdSigned, float minP, int8_t &prevDir,
                             unsigned long &kickUntil, unsigned long &deadUntil,
                             unsigned long now, bool &outMaju) {
  int mag = zonaMati(cmdSigned, minP);
  if (mag == 0) {
    prevDir   = 0;
    kickUntil = 0;
    deadUntil = 0;
    outMaju   = true;
    return 0;
  }

  int8_t dir = (cmdSigned >= 0) ? +1 : -1;
  if (prevDir != 0 && prevDir != dir) {
    deadUntil = now + REV_DEADTIME_MS;
    kickUntil = 0;
    prevDir   = dir;
  } else if (prevDir == 0) {
    kickUntil = now + KICK_START_MS;
    deadUntil = 0;
    prevDir   = dir;
  }

  outMaju = (dir > 0);
  if (now < deadUntil) {
    return 0;
  }
  if (now < kickUntil) {
    return constrain(max(mag, (int)PWM_KICK_START), 0, 255);
  }
  return mag;
}

void initMotorDriver() {
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(ENA, OUTPUT); pinMode(ENB, OUTPUT);

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(ENA, PWM_FREQ, PWM_RES);
  ledcAttach(ENB, PWM_FREQ, PWM_RES);
#else
  ledcSetup(8, PWM_FREQ, PWM_RES); ledcAttachPin(ENA, 8);
  ledcSetup(9, PWM_FREQ, PWM_RES); ledcAttachPin(ENB, 9);
#endif
  stopR();
}

void hitungTrim() {
  BALANS     = constrain(BALANS, -0.30f, 0.30f);
  TRIM_KIRI  = 1.0f - max(0.0f,  BALANS);
  TRIM_KANAN = 1.0f - max(0.0f, -BALANS);
}

float minPwmKiri()  { return (float)PWM_MIN_GERAK; }
float minPwmKanan() { return PWM_MIN_GERAK * (TRIM_KANAN / TRIM_KIRI) * MIN_KANAN_FAKTOR; }

void setMotor(int kiri, int kanan) {
  if (!robotAktif) {
    resetStateAntiMacet();
    pwmKiri(0); pwmKanan(0);
    lastPwmL = 0; lastPwmR = 0;
    return;
  }
  unsigned long now = millis();
  bool majuL = true, majuR = true;
  int magL = olahAntiMacetRoda(kiri,  minPwmKiri(),  prevDirL, kickUntilL, deadUntilL, now, majuL);
  int magR = olahAntiMacetRoda(kanan, minPwmKanan(), prevDirR, kickUntilR, deadUntilR, now, majuR);

  kiriMaju(majuL);
  kananMaju(majuR);
  lastPwmL = majuL ? magL : -magL;
  lastPwmR = majuR ? magR : -magR;
  pwmKiri(magL);
  pwmKanan(magR);
}

void remR() {
  resetStateAntiMacet();
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
  pwmKiri(255);
  pwmKanan(255);
  lastPwmL = 0;
  lastPwmR = 0;
}

void stopR() {
  resetStateAntiMacet();
  pwmKiri(0);
  pwmKanan(0);
  lastPwmL = 0;
  lastPwmR = 0;
  pwmWallL = 0.0f;
  pwmWallR = 0.0f;
}

void terapkan(float s, float power) {
  float a = constrain(fabs(s), 0.0f, OUT_MAKS);
  float scale = (a < LURUS_MIN) ? 1.0f : constrain(1.0f - SLOW_TIKUNG * a, SKALA_MIN, 1.0f);
  float base = SPEED_MAJU * power * scale;
  float mL = 1.0f, mR = 1.0f;
  if (a >= LURUS_MIN) {
    float dorong = 1.0f + MIX_LUAR * a * a;
    float dalam  = (a <= 1.0f) ? (1.0f - a) : -(a - 1.0f) * MUNDUR_DALAM;
    if (s > 0) { mL = dorong; mR = dalam; }
    else       { mR = dorong; mL = dalam; }
  }
  float vL = base * TRIM_KIRI  * mL;
  float vR = base * TRIM_KANAN * mR;

  if (a >= LURUS_MIN) {
    bool kananDalam = (s > 0);
    float &vIn  = kananDalam ? vR : vL;
    float &vOut = kananDalam ? vL : vR;
    float minIn = kananDalam ? minPwmKanan() : minPwmKiri();
    float selisih = vOut - vIn;
    if (vIn >= 0.0f && vIn < minIn) {
      // Untuk kemudi halus & menengah (|s| <= 0.78), jaga kedua roda tetap berputar maju
      // tanpa loncatan berhenti mendadak, pindahkan selisih torsi ke roda luar!
      if (a <= 0.78f || vIn >= minIn * 0.45f) {
        vIn  = minIn;
        vOut = min(210.0f, minIn + selisih);
      } else {
        vIn  = 0.0f;
        vOut = max(selisih, minIn + 8.0f);
      }
    }
  }
  setMotor((int)vL, (int)vR);
}

void terapkan(float s) { terapkan(s, POWER_GARIS); }
void jalanLurus()      { terapkan(0.0f, POWER_GARIS); }

void putarTikung(int arah) {
  float base = SPEED_MAJU * POWER_GARIS;
  // Pastikan roda luar & dalam berada di atas batas anti-macet meski baterai melemah
  int minLuar = PWM_MIN_GERAK + 14;
  int luar    = max(minLuar, (int)(base * (0.40f + 0.75f * LUAR_TIKUN)));
  int dalam   = 0;
  if (DALAM_TIKUN > 0.02f) {
    // Pastikan DALAM_TIKUN benar-benar menghasilkan tarikan mundur aktif di atas minPwm
    float minRev = max(minPwmKiri(), minPwmKanan()) / min(TRIM_KIRI, TRIM_KANAN);
    int magDalam = max((int)ceilf(minRev) + 4, (int)(PWM_MIN_GERAK + DALAM_TIKUN * 52.0f));
    dalam = -magDalam;
  }
  if (arah > 0) setMotor((int)(luar * TRIM_KIRI), (int)(dalam * TRIM_KANAN));
  else          setMotor((int)(dalam * TRIM_KIRI), (int)(luar * TRIM_KANAN));
}

void putarTempat(int arah) {
  int base = max((int)PWM_MIN_GERAK + 18, (int)(SPEED_MAJU * POWER_MANUVER));
  int vK = max((int)ceilf(minPwmKiri())  + 6, (int)(base * TRIM_KIRI));
  int vR = max((int)ceilf(minPwmKanan()) + 6, (int)(base * TRIM_KANAN));
  if (arah > 0) setMotor(vK, -vR);
  else          setMotor(-vK, vR);
}

unsigned long msSudut(float derajat, int arah) {
  float msDer = (arah > 0) ? MS_DER_KANAN : MS_DER_KIRI;
  return (unsigned long)(derajat * msDer);
}

void setMotorWallHalus(int targetKiri, int targetKanan, float maxStep) {
  if (!robotAktif) { stopR(); return; }
  targetKiri  = constrain(targetKiri,  PWM_MIN_GERAK + 4, 200);
  targetKanan = constrain(targetKanan, PWM_MIN_GERAK + 4, 200);

  float adjL = (float)targetKiri  * TRIM_KIRI;
  float adjR = (float)targetKanan * TRIM_KANAN;

  if (pwmWallL < 10.0f && pwmWallR < 10.0f) {
    pwmWallL = max(adjL, (float)PWM_KICK_START);
    pwmWallR = max(adjR, (float)PWM_KICK_START);
  } else {
    if (adjL > pwmWallL) pwmWallL = min(adjL, pwmWallL + maxStep);
    else                 pwmWallL = max(adjL, pwmWallL - maxStep);
    if (adjR > pwmWallR) pwmWallR = min(adjR, pwmWallR + maxStep);
    else                 pwmWallR = max(adjR, pwmWallR - maxStep);
  }

  prevDirL = +1;
  prevDirR = +1;
  kiriMaju(true);
  kananMaju(true);
  lastPwmL = (int)pwmWallL;
  lastPwmR = (int)pwmWallR;
  pwmKiri(lastPwmL);
  pwmKanan(lastPwmR);
}
