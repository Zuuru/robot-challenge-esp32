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

static int zonaMati(int v, float minP) {
  float a = (float)abs(v);
  if (a >= minP) return constrain((int)a, 0, 255);
  if (a >= minP * 0.5f) return (int)minP;
  return 0;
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
    pwmKiri(0); pwmKanan(0);
    lastPwmL = 0; lastPwmR = 0;
    return;
  }
  kiriMaju(kiri >= 0);
  kananMaju(kanan >= 0);
  int magL = zonaMati(kiri,  minPwmKiri());
  int magR = zonaMati(kanan, minPwmKanan());
  lastPwmL = (kiri  >= 0) ? magL : -magL;
  lastPwmR = (kanan >= 0) ? magR : -magR;
  pwmKiri(magL);
  pwmKanan(magR);
}

void remR() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
  pwmKiri(255);
  pwmKanan(255);
  lastPwmL = 0;
  lastPwmR = 0;
}

void stopR() {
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
      // Untuk kemudi halus & menengah (|s| <= 0.88), jaga kedua roda tetap berputar maju
      // tanpa loncatan berhenti mendadak, pindahkan selisih torsi ke roda luar!
      if (a <= 0.88f || vIn >= minIn * 0.45f) {
        vIn  = minIn;
        vOut = min(210.0f, minIn + selisih);
      } else {
        vIn  = 0.0f;
        vOut = max(selisih, minIn);
      }
    }
  }
  setMotor((int)vL, (int)vR);
}

void terapkan(float s) { terapkan(s, POWER_GARIS); }
void jalanLurus()      { terapkan(0.0f, POWER_GARIS); }

void putarTikung(int arah) {
  float base = SPEED_MAJU * POWER_GARIS;
  int luar  = (int)(base * LUAR_TIKUN);
  int dalam = -(int)(base * DALAM_TIKUN);
  if (arah > 0) setMotor((int)(luar * TRIM_KIRI), (int)(dalam * TRIM_KANAN));
  else          setMotor((int)(dalam * TRIM_KIRI), (int)(luar * TRIM_KANAN));
}

void putarTempat(int arah) {
  int base = (int)(SPEED_MAJU * POWER_MANUVER);
  int vK = (int)(base * TRIM_KIRI);
  int vR = (int)(base * TRIM_KANAN);
  if (arah > 0) setMotor(vK, -vR);
  else          setMotor(-vK, vR);
}

unsigned long msSudut(float derajat, int arah) {
  float msDer = (arah > 0) ? MS_DER_KANAN : MS_DER_KIRI;
  return (unsigned long)(derajat * msDer);
}

void setMotorWallHalus(int targetKiri, int targetKanan, float maxStep) {
  if (!robotAktif) { stopR(); return; }
  targetKiri  = constrain(targetKiri,  PWM_MIN_GERAK, 195);
  targetKanan = constrain(targetKanan, PWM_MIN_GERAK, 195);

  float adjL = (float)targetKiri  * TRIM_KIRI;
  float adjR = (float)targetKanan * TRIM_KANAN;

  if (pwmWallL < 10.0f && pwmWallR < 10.0f) {
    pwmWallL = adjL; pwmWallR = adjR;
  } else {
    if (adjL > pwmWallL) pwmWallL = min(adjL, pwmWallL + maxStep);
    else                 pwmWallL = max(adjL, pwmWallL - maxStep);
    if (adjR > pwmWallR) pwmWallR = min(adjR, pwmWallR + maxStep);
    else                 pwmWallR = max(adjR, pwmWallR - maxStep);
  }

  kiriMaju(true);
  kananMaju(true);
  lastPwmL = (int)pwmWallL;
  lastPwmR = (int)pwmWallR;
  pwmKiri(lastPwmL);
  pwmKanan(lastPwmR);
}
