#include "sensors.h"
#include "config.h"
#include "robot_state.h"

static const int pinA[3] = {LINE_KIRI_A0, LINE_TENGAH_A0, LINE_KANAN_A0};

void initSensors() {
  for (int i = 0; i < 3; i++) pinMode(pinA[i], INPUT);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  pinMode(TRIG_DEPAN, OUTPUT); pinMode(ECHO_DEPAN, INPUT);
  pinMode(TRIG_KIRI,  OUTPUT); pinMode(ECHO_KIRI,  INPUT);
  digitalWrite(TRIG_DEPAN, LOW);
  digitalWrite(TRIG_KIRI,  LOW);
}

int bacaA(int i) {
  long s = 0;
  for (int k = 0; k < 8; k++) s += analogRead(pinA[i]);
  rawADC[i] = (int)(s / 8);
  return rawADC[i];
}

static float gelap(int i) {
  int a = bacaA(i);
  if (calOK) {
    int denom = calB[i] - calW[i];
    if (abs(denom) < 50) denom = 500;
    float d = (float)(a - calW[i]) / (float)denom;
    d = constrain(d, 0.0f, 1.0f);
    mentah[i] = d;
    if (d <= DEADBAND) return 0.0f;
    return (d - DEADBAND) / (1.0f - DEADBAND);
  }
  mentah[i] = 0.0f;
  return 0.0f;
}

void bacaGelap(float g[3]) {
  for (int i = 0; i < 3; i++) {
    g[i] = gelap(i);
    gelapVal[i] = g[i];
  }
#if BALIK_ARAH_GARIS
  float tmp = g[0]; g[0] = g[2]; g[2] = tmp;
  gelapVal[0] = g[0]; gelapVal[2] = g[2];
  tmp = mentah[0]; mentah[0] = mentah[2]; mentah[2] = tmp;
#endif
}

bool garisTerlihat() {
  float g[3];
  bacaGelap(g);
  return (g[0] + g[1] + g[2]) > SUM_ADA;
}

void updateSisi(const float g[3]) {
  if (!sisiKiri  && g[0] > SISI_ON)  sisiKiri  = true;
  if ( sisiKiri  && g[0] < SISI_OFF) sisiKiri  = false;
  if (!sisiKanan && g[2] > SISI_ON)  sisiKanan = true;
  if ( sisiKanan && g[2] < SISI_OFF) sisiKanan = false;
}

float bacaJarak(int trig, int echo, unsigned long timeoutUs) {
  digitalWrite(trig, LOW);  delayMicroseconds(3);
  digitalWrite(trig, HIGH); delayMicroseconds(10);
  digitalWrite(trig, LOW);
  unsigned long d = pulseIn(echo, HIGH, timeoutUs);
  if (d == 0) return 999.0f;
  float cm = d / 58.0f;
  if (cm < 2.0f) return 1.5f;
  if (cm > 75.0f) return 999.0f;
  return cm;
}

float bacaJarakEMA(int trig, int echo, float prevVal, unsigned long timeoutUs) {
  float d = bacaJarak(trig, echo, timeoutUs);
  if (d >= 900.0f) return 999.0f;
  float prevSmooth = (prevVal < 75.0f) ? prevVal : d;
  return 0.70f * d + 0.30f * prevSmooth;
}

bool cekObstacleDepan(unsigned long now) {
  if (now < tKebalHindar) return false;
  if (arahTikung != 0 || remSampai != 0) return false; // Jangan ganggu rem tikungan
  if (now - tUS < US_MS) return false;
  tUS = now;

  distDepan = bacaJarakEMA(TRIG_DEPAN, ECHO_DEPAN, lastValidDepan, US_TIMEOUT_DEPAN);
  lastValidDepan = (distDepan < 75.0f) ? distDepan : 999.0f;

  if (distDepan >= 2.0f && distDepan <= batasDepanWall) hitDepan++;
  else hitDepan = 0;

  return (hitDepan >= 3);
}

void updateSensorWall() {
  distDepan = bacaJarakEMA(TRIG_DEPAN, ECHO_DEPAN, lastValidDepan, US_TIMEOUT_WALL);
  lastValidDepan = (distDepan < 75.0f) ? distDepan : 999.0f;

  delayMicroseconds(2400);

  float dKiri = bacaJarakEMA(TRIG_KIRI, ECHO_KIRI, lastValidKiri, US_TIMEOUT_WALL);
  static uint8_t blindCnt = 0;
  if (dKiri >= 900.0f) {
    if (lastValidKiri < 5.5f && blindCnt < 2) {
      blindCnt++;
      distKiri = 2.0f;
    } else {
      distKiri = 999.0f;
      lastValidKiri = 999.0f;
    }
  } else {
    blindCnt = 0;
    distKiri = dKiri;
    lastValidKiri = dKiri;
  }
}
