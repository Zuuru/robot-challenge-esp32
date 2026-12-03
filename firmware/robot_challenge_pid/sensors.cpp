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

static float usHist[3] = {999.0f, 999.0f, 999.0f};
static uint8_t usHistIdx = 0;

static float median3(float a, float b, float c) {
  if (a > b) { float t = a; a = b; b = t; }
  if (b > c) { float t = b; b = c; c = t; }
  if (a > b) { float t = a; a = b; b = t; }
  return b;
}

// Filter tahan-glitch untuk HC-SR04 yang bising (sensor kiri rusak, hanya depan):
// - Median 3 sampel menolak lonjakan tunggal/timeout sesaat
// - Jika 1 sampel timeout (999), pertahankan tren valid sebelumnya sebelum drop
float bacaJarakEMA(int trig, int echo, float prevVal, unsigned long timeoutUs) {
  float raw = bacaJarak(trig, echo, timeoutUs);
  if (trig == TRIG_DEPAN) rawDistDepan = raw;
  usHist[usHistIdx] = raw;
  usHistIdx = (usHistIdx + 1) % 3;

  int validCnt = 0;
  float sumValid = 0.0f;
  for (int i = 0; i < 3; i++) {
    if (usHist[i] < 75.0f) {
      validCnt++;
      sumValid += usHist[i];
    }
  }

  if (validCnt == 0) return 999.0f;
  if (raw >= 900.0f && prevVal < 75.0f && validCnt >= 2) {
    // 1 kali timeout di tengah pembacaan dekat: tahan nilai valid terakhir
    return prevVal;
  }

  float d = (validCnt == 3) ? median3(usHist[0], usHist[1], usHist[2]) : (sumValid / validCnt);
  float prevSmooth = (prevVal < 75.0f) ? prevVal : d;
  return 0.65f * d + 0.35f * prevSmooth;
}

bool cekObstacleDepan(unsigned long now) {
  if (now < tKebalHindar) return false;
  if (arahTikung != 0 || remSampai != 0) return false; // Jangan ganggu rem tikungan
  if (now - tUS < US_MS) return false;
  tUS = now;

  distDepan = bacaJarakEMA(TRIG_DEPAN, ECHO_DEPAN, lastValidDepan, US_TIMEOUT_DEPAN);
  lastValidDepan = (distDepan < 75.0f) ? distDepan : 999.0f;

  // Kompensasi jarak ancang-ancang berdasarkan kecepatan robot (lebih cepat -> deteksi lebih dini)
  float extraSpeedCm = constrain((POWER_GARIS - 0.36f) * 15.0f, 0.0f, 6.0f);
  float batasEfektif = batasDepanWall + extraSpeedCm;

  if (distDepan > 0.5f && distDepan <= batasEfektif) {
    hitDepan++;
  } else if (hitDepan > 0) {
    // Leaky counter: 1 kali miss/noise tidak langsung mereset hitungan ke 0
    hitDepan--;
  }

  // Pemicu darurat jika sudah sangat dekat (< 13cm) agar tidak menabrak kotak 30x30cm
  if (distDepan > 0.5f && distDepan <= 13.0f && hitDepan >= 2) return true;
  return (hitDepan >= 3);
}

void updateSensorWall() {
  distDepan = bacaJarakEMA(TRIG_DEPAN, ECHO_DEPAN, lastValidDepan, US_TIMEOUT_WALL);
  lastValidDepan = (distDepan < 75.0f) ? distDepan : 999.0f;

  // US Kiri fisik rusak: hindari blocking pulseIn pada ECHO_KIRI
  distKiri = 999.0f;
  lastValidKiri = 999.0f;
}
