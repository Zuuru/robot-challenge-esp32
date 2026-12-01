// ============================================================================
//         Robot Wall Follower 2x Sensor Ultrasonik HC-SR04 (ESP32)
//       Algoritma FSM Histeresis Navigasi Arena Berundak T (Kayak Mobil)
// ============================================================================
// ESP32 30-pin | Driver L298N | 2 Sensor Ultrasonik Aktif (Depan & Kiri)
//
// Pin Mapping (Sesuai line_follower_v41.ino):
//   - Motor Kanan: ENA (14), IN1 (27), IN2 (26)
//   - Motor Kiri : ENB (13), IN3 (25), IN4 (33)
//   - US Depan   : TRIG (5),  ECHO (18)
//   - US Kiri    : TRIG (19), ECHO (21)
//   - US Kanan   : TRIG (22), ECHO (23) [Cadangan / Tidak digunakan di mode Kiri]
//
// Karakteristik Navigasi FSM untuk Arena Berundak:
//   1. Konsep "Belok Kayak Mobil":
//      - Kedua roda terus meluncur maju bersamaan tanpa rem dan tanpa berhenti.
//      - Roda Luar: melaju kencang pada baseSpeed (75 PWM).
//      - Roda Dalam: menggelinding sedang (~45 PWM, 60% dari kecepatan normal).
//      - Roda Luar: spdLuar = baseSpeed + 32 = 107 PWM
//      - Roda Dalam: spdDalam = baseSpeed x 0.67 = 50 PWM
//      - Radius tikungan estimasi: R = W x spdDalam/(spdLuar-spdDalam) ≈ 13 cm (W=jarak antar roda)
//        (Adaptif: tidak terpatok dimensi arena—batas sensor menentukan kapan belok)
//   2. Histeresis Pengunci Status (Anti-Chattering):
//      - Belok Kanan (Mentok Depan) terkunci sampai depan lapang (> 26 cm).
//      - Belok Kiri (Ujung Undakan) terkunci sampai dinding baru terdeteksi (<= 18 cm).
//   3. Corner Clearance (80 ms):
//      - Saat dinding kiri lepas di sudut undakan, robot melaju lurus 80 ms
//        agar bodi samping & roda belakang melewati tiang sudut sebelum menikung.
//   4. Prioritas Keselamatan Depan:
//      - Jika saat belok kiri tiba-tiba ada halangan depan (<= 20 cm), status
//        seketika beralih ke belok kanan agar tidak pernah menabrak dinding depan.
// ============================================================================

#include <Arduino.h>
#include <Preferences.h>
#include <stdarg.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>

// ---------- Pin Motor L298N ----------
#define ENA 14      // PWM Motor KANAN
#define IN1 27
#define IN2 26
#define ENB 13      // PWM Motor KIRI
#define IN3 25
#define IN4 33

// ---------- Pin Sensor Ultrasonik HC-SR04 ----------
#define TRIG_DEPAN 5
#define ECHO_DEPAN 18
#define TRIG_KIRI  19
#define ECHO_KIRI  21
#define TRIG_KANAN 22
#define ECHO_KANAN 23

// ---------- Konfigurasi PWM ESP32 ----------
#define PWM_FREQ 1000
#define PWM_RES  8
#define PWM_CHANNEL_KANAN 8
#define PWM_CHANNEL_KIRI  9

// ---------- Batasan Jarak Arena & Dinding (Min 8 cm, Max 20 cm) ----------
#define JARAK_MIN_CM        8.0f    // Batas jarak minimum aman ke dinding (8 cm)
#define JARAK_MAX_CM        20.0f   // Batas dinding lepas / sudut luar (20 cm)
#define SETPOINT_DEFAULT    12.0f   // Target jarak samping ideal = 12 cm
#define BATAS_DEPAN_DEF     24.0f   // Batas sensor depan mulai belok kanan (24 cm)
#define APPROACH_DELTA_CM   12.0f   // Zona perlambatan approach sebelum batasDepan (+12 cm)
#define APPROACH_HYST_CM    4.0f    // Histeresis keluar zona approach (+4 cm)

// ---------- Nilai Default Navigasi & Kecepatan ----------
#define BASE_SPEED_DEF        75      // Kecepatan jalan ideal (PWM 75, bertenaga & stabil)
#define MIN_PWM_DEF           50      // PWM minimum agar roda tidak stall (sesuai PWM_MIN_GERAK robot)
#define MAX_PWM_DEF           190     // PWM maksimum
#define FAKTOR_DALAM_DEF      0.67f   // Roda dalam = 67% dari baseSpeed (75 x 0.67 = 50 PWM)
#define BALANS_DEFAULT        0.05f   // Trim default motor kiri/kanan (sesuai kalibrasi robot)
#define CLEARANCE_MS          80      // Waktu maju clearance melewati tiang sudut luar (ms)
#define DURASI_BELOK_KIRI_DEF 650     // Durasi belok busur 90 derajat (ms) - Mencegah muter terus!
#define MIN_TURN_RIGHT_MS     200     // Minimum lock belok kanan agar tidak keluar prematur (ms)
#define MIN_TURN_LEFT_MS      220     // Minimum lock belok kiri sebelum deteksi dinding baru (ms)
#define MAX_TURN_RIGHT_MS     1600    // Batas waktu maksimal belok kanan (ms) sebagai pengaman
#define REACQUIRE_STRAIGHT_MS 400     // Fase lurus awal sebelum lengkung cari dinding (ms)
#define REACQUIRE_ARC_END_MS  1200    // Batas akhir lengkung cari dinding sebelum lurus total (ms)

// ---------- Memory Profile (Slot A / B / C di NVS Flash terpisah) ----------
#define PROF_NS_A   "wf_prof_a"
#define PROF_NS_B   "wf_prof_b"
#define PROF_NS_C   "wf_prof_c"

// ---------- Sensor Log (Circular Buffer di RAM) ----------
#define LOG_MAX_BARIS        500   // Kapasitas baris (500 × ~90 B ≈ 45 KB)
#define LOG_FAST_INTERVAL_MS  25   // Interval fast mode (25 ms, setara siklus PID)
#define LOG_SLOW_INTERVAL_MS 1000  // Interval slow mode (1 baris / detik)

// PID Constants
#define KP_DEFAULT          1.20f   // Respons kemudi proporsional
#define KI_DEFAULT          0.001f  // Integratif anti-drift
#define KD_DEFAULT          0.40f   // Derivatif peredam osilasi

// ---------- Status Finite State Machine (FSM 6-State) ----------
enum StateNavigasi {
  STATE_FOLLOW_WALL      = 0,  // Menyusuri dinding kiri dengan PID (Target 12 cm)
  STATE_APPROACH_WALL    = 1,  // Perlambatan halus mendekati dinding/sudut depan
  STATE_TURN_RIGHT       = 2,  // Menikung kanan melengkung kayak mobil (Sudut Dalam / Mentok Depan)
  STATE_CORNER_CLEARANCE = 3,  // Maju melewati bibir sudut luar sebelum belok kiri
  STATE_TURN_LEFT        = 4,  // Menikung kiri terukur busur 90 derajat (Sudut Luar Undakan)
  STATE_REACQUIRE_WALL   = 5   // Maju lurus / lengkung halus mencari kembali dinding kiri
};

StateNavigasi stateNav = STATE_REACQUIRE_WALL; // Default mulai mencari/mengunci dinding
unsigned long tStateMulai      = 0;
float lastValidDistKiri        = 12.0f; // Riwayat jarak kiri untuk membedakan dinding lepas vs blind spot
float lastValidDistDepan       = 40.0f; // Riwayat jarak depan
float lastValidDistKanan       = 999.0f; // Riwayat jarak kanan (global agar bisa diinspeksi Serial/Web)
String statusGerak = "MAJU CARI DINDING";

// ---------- Variabel Global Terkonfigurasi ----------
float Kp              = KP_DEFAULT;
float Ki              = KI_DEFAULT;
float Kd              = KD_DEFAULT;
float setpoint        = SETPOINT_DEFAULT;
int   baseSpeed       = BASE_SPEED_DEF;
int   minPWM          = MIN_PWM_DEF;
int   maxPWM          = MAX_PWM_DEF;
float batasDepan      = BATAS_DEPAN_DEF;
float faktorRodaDalam = FAKTOR_DALAM_DEF;
int   durasiBelokKiri = DURASI_BELOK_KIRI_DEF;

// Trim Balans Motor (+ = perlambat roda kiri, - = perlambat roda kanan)
float balansMotor = BALANS_DEFAULT;
float trimKiri    = 1.00f;
float trimKanan   = 1.00f;

// ---------- WiFi & Web Server ----------
// Ganti sesuai nama hotspot HP kamu!
#define WIFI_SSID_DEF   "KucingGanas"
#define WIFI_PASS_DEF   "kucing22"
#define WIFI_HOSTNAME   "robot"
#define WIFI_TIMEOUT_MS 10000

WebServer webServer(80);
char wifiSsid[64] = WIFI_SSID_DEF;
char wifiPass[64] = WIFI_PASS_DEF;
bool wifiOk = false;

// Status & Telemetri
bool robotAktif     = true;
bool debugTelemetri = false;
char lastLogMsg[68] = "Siap. Tekan [Spasi] untuk START/STOP.";

// Perhitungan PID
float pTerm = 0.0f;
float iTerm = 0.0f;
float dTerm = 0.0f;
float errorPID = 0.0f;
float prevError = 0.0f;
float pidOutput = 0.0f;
unsigned long tPIDTerakhir = 0;
#define PID_SAMPLE_TIME_MS 25   // Siklus loop kendali cepat (25 ms = 40 Hz)

// Jarak Sensor (cm)
float distDepan = 999.0f;
float distKiri  = 999.0f;
float distKanan = 999.0f; // Tidak digunakan di mode Kiri

// Kecepatan Aktual Motor (Untuk Penghalus / Slew-Rate Limiter)
float pwmKiriAktual  = 0.0f;
float pwmKananAktual = 0.0f;

// Flash Memory Storage
Preferences prefs;

// ===== Manual Control =====
#define MANUAL_DEADMAN_MS 1200 // Auto-rem jika sinyal tahan tombol terputus > 1.2s
#define MANUAL_KICK_PWM   105  // Dorongan singkat (2 siklus) untuk pecah gesekan diam serentak
bool modeManual  = false;   // true = bypass FSM, kendalikan dari Web
int  manPWM_L    = 0;
int  manPWM_R    = 0;
bool manArahL    = true;    // true=maju, false=mundur
bool manArahR    = true;
unsigned long tManualCmd = 0;
uint8_t manKickTicks = 0;

// ===== Sensor Log =====
struct LogBaris {
  uint32_t ms;
  uint8_t  state;      // 0-5 = FSM state, 6 = MANUAL
  float    distD, distL, distR;
  int16_t  pwmL, pwmR;
  float    err, pidOut;
};
static LogBaris logBuf[LOG_MAX_BARIS];
static uint16_t logHead  = 0;    // index circular
static uint16_t logCount = 0;    // total baris terekam (maks LOG_MAX_BARIS)
bool logAktif      = false;
bool logFastMode   = false;      // false=1Hz true=25ms
unsigned long tLogTerakhir = 0;

// ============================================================================
//                             DRIVER MOTOR
// ============================================================================
void setupPWM() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(ENA, PWM_FREQ, PWM_RES);
  ledcAttach(ENB, PWM_FREQ, PWM_RES);
#else
  ledcSetup(PWM_CHANNEL_KANAN, PWM_FREQ, PWM_RES);
  ledcAttachPin(ENA, PWM_CHANNEL_KANAN);
  ledcSetup(PWM_CHANNEL_KIRI, PWM_FREQ, PWM_RES);
  ledcAttachPin(ENB, PWM_CHANNEL_KIRI);
#endif
}

void writePWMKanan(int pwm) {
  pwm = constrain(pwm, 0, 255);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(ENA, pwm);
#else
  ledcWrite(PWM_CHANNEL_KANAN, pwm);
#endif
}

void writePWMKiri(int pwm) {
  pwm = constrain(pwm, 0, 255);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(ENB, pwm);
#else
  ledcWrite(PWM_CHANNEL_KIRI, pwm);
#endif
}

void arahMotorKiri(bool maju) {
  digitalWrite(IN3, maju ? LOW : HIGH);
  digitalWrite(IN4, maju ? HIGH : LOW);
}

void arahMotorKanan(bool maju) {
  digitalWrite(IN1, maju ? LOW : HIGH);
  digitalWrite(IN2, maju ? HIGH : LOW);
}

void hitungTrim() {
  balansMotor = constrain(balansMotor, -0.40f, 0.40f);
  trimKiri  = 1.0f - max(0.0f,  balansMotor);
  trimKanan = 1.0f - max(0.0f, -balansMotor);
}

void stopMotor() {
  writePWMKiri(0);
  writePWMKanan(0);
  pwmKiriAktual  = 0.0f;
  pwmKananAktual = 0.0f;
}

// ----------------------------------------------------------------------------
// PENGHALUS KECEPATAN MOTOR (Dual Slew-Rate Limiter):
// Mengubah PWM secara bertahap (10 PWM di lurus, 22 PWM saat belok/darurat)
// sehingga motor bertransisi mulus tanpa sentakan, kedua motor SELALU MAJU.
// ----------------------------------------------------------------------------
void setMotorHalus(int targetKiri, int targetKanan, float maxStep = 10.0f) {
  if (!robotAktif) {
    stopMotor();
    return;
  }

  // Kedua roda selalu bergerak maju (forward) tanpa mundur
  arahMotorKiri(true);
  arahMotorKanan(true);

  // Pastikan batas PWM aman di atas minPWM agar motor tidak berhenti/rem
  targetKiri  = constrain(targetKiri,  minPWM, maxPWM);
  targetKanan = constrain(targetKanan, minPWM, maxPWM);

  // Terapkan trim balancing
  float targetAdjKiri  = (float)targetKiri  * trimKiri;
  float targetAdjKanan = (float)targetKanan * trimKanan;

  // Smoothing step adaptif per siklus 25ms
  if (targetAdjKiri > pwmKiriAktual)       pwmKiriAktual = min(targetAdjKiri, pwmKiriAktual + maxStep);
  else if (targetAdjKiri < pwmKiriAktual)  pwmKiriAktual = max(targetAdjKiri, pwmKiriAktual - maxStep);

  if (targetAdjKanan > pwmKananAktual)      pwmKananAktual = min(targetAdjKanan, pwmKananAktual + maxStep);
  else if (targetAdjKanan < pwmKananAktual) pwmKananAktual = max(targetAdjKanan, pwmKananAktual - maxStep);

  writePWMKiri((int)pwmKiriAktual);
  writePWMKanan((int)pwmKananAktual);
}

// ============================================================================
//                         SENSOR ULTRASONIK HC-SR04
// ============================================================================
// Timeout 5000 us (~86 cm) sangat cepat dan optimal untuk arena jarak 8-20 cm
float bacaJarakRaw(int trigPin, int echoPin, unsigned long timeoutUs = 5000UL) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  unsigned long durasi = pulseIn(echoPin, HIGH, timeoutUs);
  if (durasi == 0) return 999.0f; // Terbuka atau blind-spot
  float jarakCm = (float)durasi / 58.2f;
  if (jarakCm < 2.0f) return 1.5f; // SANGAT DEKAT / MENEMPEL (Bukan 999!)
  if (jarakCm > 85.0f) return 999.0f;
  return jarakCm;
}

// Filter 2-sampel cepat: jika salah satu sampel mendeteksi dinding (< 85 cm),
// ambil nilai yang valid agar tidak terjadi false corner karena pantulan miring.
float bacaJarakFilter(int trigPin, int echoPin) {
  float d1 = bacaJarakRaw(trigPin, echoPin);
  delayMicroseconds(300);
  float d2 = bacaJarakRaw(trigPin, echoPin);

  if (d1 < 85.0f && d2 < 85.0f) return (d1 + d2) * 0.5f;
  if (d1 < 85.0f) return d1;
  if (d2 < 85.0f) return d2;
  return 999.0f; // Keduanya timeout -> objek lepas / terbuka
}

// Pembacaan 1-sampel bersih + jeda antar sensor agar bebas ghost echo / crosstalk,
// lalu dihaluskan dengan EMA filter antar siklus 25ms.
// EMA selalu aktif: saat transisi OPEN->DETECTED, seed dari sampel baru (tidak ada spike).
float bacaJarakEMA(int trigPin, int echoPin, float prevVal) {
  float d = bacaJarakRaw(trigPin, echoPin);
  if (d >= 900.0f) return 999.0f;
  // Jika prevVal OPEN (999), gunakan d sebagai seed agar EMA tetap smooth sejak awal
  float prevSmooth = (prevVal < 85.0f) ? prevVal : d;
  return (0.70f * d) + (0.30f * prevSmooth);
}

// Pembacaan sensor cerdas:
// Mencegah Glitch Blind Spot & Crosstalk antar sensor ultrasonik
void updateSensorNavigasi() {
  float dDepanRaw = bacaJarakEMA(TRIG_DEPAN, ECHO_DEPAN, lastValidDistDepan);
  lastValidDistDepan = (dDepanRaw < 85.0f) ? dDepanRaw : 999.0f;
  distDepan = dDepanRaw;

  delayMicroseconds(2500); // Jeda 2.5 ms agar echo depan mereda sebelum ping kiri

  float dKiriRaw = bacaJarakEMA(TRIG_KIRI, ECHO_KIRI, lastValidDistKiri);
  static uint8_t blindSpotCount = 0;
  if (dKiriRaw >= 900.0f) {
    // Blind-spot hanya berlaku bila sebelumnya sangat menempel (< 6 cm) maks 2 siklus (~50 ms)
    // agar tidak menunda deteksi sudut luar saat menyusuri dinding normal.
    if (lastValidDistKiri < 6.0f && blindSpotCount < 2) {
      blindSpotCount++;
      distKiri = 2.0f;
    } else {
      distKiri = 999.0f;
      lastValidDistKiri = 999.0f;
    }
  } else {
    blindSpotCount = 0;
    distKiri = dKiriRaw;
    lastValidDistKiri = dKiriRaw;
  }

  // Ping sensor kanan bergantian tiap 2 siklus agar total budget loop < 15 ms.
  // Jika lorong kanan sudah sempit (<12cm), paksa ping setiap siklus agar guard tidak stale.
  static bool pingKananGiliran = true;
  if (distKanan < 12.0f) pingKananGiliran = true; // force fresh saat lorong sempit
  if (pingKananGiliran) {
    delayMicroseconds(2500);
    float dKananRaw = bacaJarakEMA(TRIG_KANAN, ECHO_KANAN, lastValidDistKanan);
    lastValidDistKanan = (dKananRaw < 85.0f) ? dKananRaw : 999.0f;
    distKanan = dKananRaw;
  }
  pingKananGiliran = !pingKananGiliran;
}

// Pembacaan manual ketiga sensor (dipakai saat tombol 's' ditekan di Serial Monitor)
void updateSemuaSensorManual() {
  distDepan = bacaJarakFilter(TRIG_DEPAN, ECHO_DEPAN);
  delay(5);
  distKiri  = bacaJarakFilter(TRIG_KIRI,  ECHO_KIRI);
  delay(5);
  distKanan = bacaJarakFilter(TRIG_KANAN, ECHO_KANAN);
}

// ============================================================================
//                             KONTROL PID
// ============================================================================
bool pidFirstRun = true;

void resetPID() {
  errorPID    = 0.0f;
  prevError   = 0.0f;
  iTerm       = 0.0f;
  pTerm       = 0.0f;
  dTerm       = 0.0f;
  pidOutput   = 0.0f;
  pidFirstRun = true;
  tPIDTerakhir = millis();
}

void hitungPID(float dt) {
  if (dt <= 0.0f) dt = 0.025f;

  // Target: distKiri == setpoint (Default 12 cm, Rentang 8 - 20 cm)
  errorPID = distKiri - setpoint;

  // Deadband +-0.5 cm agar robot anteng lurus di lorong dan tidak goyang oleh noise kecil
  if (fabs(errorPID) < 0.5f) errorPID = 0.0f;

  // Batasi error pada rentang kendali dinding (-6 cm s/d +6 cm)
  errorPID = constrain(errorPID, -6.0f, 6.0f);

  // Hindari Derivative Kick pada siklus pertama setelah transisi state
  if (pidFirstRun) {
    prevError   = errorPID;
    pidFirstRun = false;
  }

  // Komponen P
  pTerm = Kp * errorPID;

  // Komponen I dengan Anti-Windup Clamping
  iTerm += (Ki * errorPID * dt);
  iTerm = constrain(iTerm, -15.0f, 15.0f);

  // Komponen D
  float deltaError = (errorPID - prevError) / dt;
  dTerm = Kd * deltaError;
  prevError = errorPID;

  // Total Output PID dibatasi lembut agar kemudi halus dan stabil
  pidOutput = pTerm + iTerm + dTerm;
  pidOutput = constrain(pidOutput, -22.0f, 22.0f);
}

// ============================================================================
//           NAVIGASI WALL-FOLLOWER UMUM & ARENA BERTINGKAT (FSM 6-STATE)
// ============================================================================
uint8_t cntSudutLuar  = 0;
uint8_t cntApproach   = 0;
uint8_t cntDindingAda = 0;

static float batasDepanLepas() {
  return batasDepan + 7.0f;
}

static void pindahState(StateNavigasi next, unsigned long now) {
  stateNav      = next;
  tStateMulai   = now;
  cntSudutLuar  = 0;
  cntApproach   = 0;
  cntDindingAda = 0;
  resetPID();
}

static void jalankanSusurDinding(float dt, int kecepatanDasar, float skalaPID) {
  // Penyelamatan Darurat jika Terlalu Mepet Kiri (< 7.5 cm)
  if (distKiri < (JARAK_MIN_CM - 0.5f)) {
    statusGerak = "DARURAT HINDAR KIRI (<7.5cm)";
    int spdKiriHindar  = min(maxPWM, kecepatanDasar + 18);
    int spdKananHindar = (distKanan < 8.5f) ? kecepatanDasar : max(minPWM, (int)(kecepatanDasar * 0.58f));
    setMotorHalus(spdKiriHindar, spdKananHindar, 22.0f);
    iTerm = 0.0f; // Nol-kan integral saja agar transisi kembali ke PID mulus
    return;
  }

  hitungPID(dt);
  float out = pidOutput * skalaPID;

  // Jaga jarak aman sisi kanan di lorong sempit saat PID mengarahkan ke kanan (out < 0)
  if (distKanan < 9.0f && out < -4.0f) {
    out = -4.0f;
  }

  int spdKiri  = (int)(kecepatanDasar - out);
  int spdKanan = (int)(kecepatanDasar + out);
  setMotorHalus(spdKiri, spdKanan, 10.0f);
}

void navigasiArenaT(float dt, unsigned long now) {
  // Kecepatan belok melengkung kayak mobil real (kedua roda selalu maju)
  int spdLuar  = min(maxPWM, baseSpeed + 32);
  int spdDalam = max(minPWM, (int)(baseSpeed * faktorRodaDalam));
  unsigned long elapsed = now - tStateMulai;

  switch (stateNav) {
    // ------------------------------------------------------------------------
    // STATE 0: MENYUSURI DINDING KIRI LURUS (PID HALUS)
    // ------------------------------------------------------------------------
    case STATE_FOLLOW_WALL: {
      if (distDepan <= batasDepan) {
        pindahState(STATE_TURN_RIGHT, now);
        break;
      }

      // Masuk zona Approach Deceleration bila dinding depan mulai mendekat (konfirmasi 2x)
      if (distDepan <= (batasDepan + APPROACH_DELTA_CM)) {
        if (++cntApproach >= 2) {
          pindahState(STATE_APPROACH_WALL, now);
          break;
        }
      } else {
        cntApproach = 0;
      }

      // Deteksi sudut luar hanya jika dinding kiri lepas > 20 cm selama 2 siklus berturut-turut
      if (distKiri > JARAK_MAX_CM && distDepan > (batasDepan + 4.0f)) {
        if (++cntSudutLuar >= 2) {
          pindahState(STATE_CORNER_CLEARANCE, now);
          break;
        }
      } else {
        cntSudutLuar = 0;
      }

      statusGerak = "SUSUR DINDING (PID 12 cm)";
      jalankanSusurDinding(dt, baseSpeed, 1.0f);
      break;
    }

    // ------------------------------------------------------------------------
    // STATE 1: APPROACH DECELERATION (PERLAMBATAN MENDEKATI SUDUT DEPAN)
    // ------------------------------------------------------------------------
    case STATE_APPROACH_WALL: {
      if (distDepan <= batasDepan) {
        pindahState(STATE_TURN_RIGHT, now);
        break;
      }

      // Histeresis batal approach jika depan kembali lapang (2x konfirmasi)
      if (distDepan > (batasDepan + APPROACH_DELTA_CM + APPROACH_HYST_CM)) {
        if (++cntApproach >= 2) {
          pindahState((distKiri <= JARAK_MAX_CM) ? STATE_FOLLOW_WALL : STATE_REACQUIRE_WALL, now);
          break;
        }
      } else {
        cntApproach = 0;
      }

      if (distKiri > JARAK_MAX_CM) {
        if (++cntSudutLuar >= 2) {
          pindahState(STATE_CORNER_CLEARANCE, now);
          break;
        }
      } else {
        cntSudutLuar = 0;
      }

      statusGerak = "PELAN MENDEKATI SUDUT";
      int vMinApp = max(minPWM + 5, (int)(baseSpeed * 0.75f));
      float rasio = constrain((distDepan - batasDepan) / APPROACH_DELTA_CM, 0.0f, 1.0f);
      int vApp    = vMinApp + (int)((baseSpeed - vMinApp) * rasio);
      jalankanSusurDinding(dt, vApp, 0.7f);
      break;
    }

    // ------------------------------------------------------------------------
    // STATE 2: MENIKUNG KANAN MELENGKUNG KAYAK MOBIL (SUDUT DALAM / MENTOK)
    // ------------------------------------------------------------------------
    case STATE_TURN_RIGHT: {
      statusGerak = "MENIKUNG KANAN (KAYAK MOBIL)";
      // Jika sisi kanan terlalu dekat di lorong sempit, sedikit tahan dorongan roda luar
      int vLuarKanan = (distKanan < 8.5f) ? min(maxPWM, baseSpeed + 18) : spdLuar;
      setMotorHalus(vLuarKanan, spdDalam, 22.0f);

      bool minTimeOk    = (elapsed >= MIN_TURN_RIGHT_MS);
      bool depanLapang  = (distDepan > batasDepanLepas());
      bool timeoutKanan = (elapsed >= MAX_TURN_RIGHT_MS);

      if (minTimeOk && (depanLapang || timeoutKanan)) {
        // Jika dinding kiri sudah tertangkap pasca-tikungan, langsung masuk PID!
        pindahState((distKiri <= 18.0f) ? STATE_FOLLOW_WALL : STATE_REACQUIRE_WALL, now);
      }
      break;
    }

    // ------------------------------------------------------------------------
    // STATE 3: MAJU CLEARANCE MELEWATI BIBIR SUDUT LUAR
    // ------------------------------------------------------------------------
    case STATE_CORNER_CLEARANCE: {
      if (distDepan <= batasDepan) {
        pindahState(STATE_TURN_RIGHT, now);
        break;
      }

      // Pembatalan false corner jika dinding kiri muncul kembali (2x)
      if (distKiri <= 18.0f) {
        if (++cntDindingAda >= 2) {
          pindahState(STATE_FOLLOW_WALL, now);
          break;
        }
      } else {
        cntDindingAda = 0;
      }

      statusGerak = "CLEARANCE SUDUT LUAR";
      setMotorHalus(baseSpeed, baseSpeed, 14.0f);

      if (elapsed >= CLEARANCE_MS) {
        pindahState(STATE_TURN_LEFT, now);
      }
      break;
    }

    // ------------------------------------------------------------------------
    // STATE 4: MENIKUNG KIRI TERUKUR BUSUR 90 DERAJAT (ANTI-MUTER TERUS)
    // Algoritma adaptif: kapan belok ditentukan sensor real-time, bukan ukuran arena.
    // ------------------------------------------------------------------------
    case STATE_TURN_LEFT: {
      if (distDepan <= batasDepan) {
        pindahState(STATE_TURN_RIGHT, now);
        break;
      }

      statusGerak = "MENIKUNG KIRI (BUSUR 90 DERAJAT)";
      setMotorHalus(spdDalam, spdLuar, 22.0f);

      // DARURAT: Jika terlalu mepet dinding baru (<5cm) saat belok kiri,
      // segera bail ke TURN_RIGHT agar tidak menabrak. Tanpa hardcode dimensi arena.
      if (distKiri < 5.0f) {
        pindahState(STATE_TURN_RIGHT, now);
        break;
      }

      // Early lock-on: setelah minimum lock time, tangkap dinding baru (2x konfirmasi).
      // Batas bawah dihilangkan — deteksi adaptif kapanpun dinding terlihat dalam rentang wajar.
      if (elapsed >= MIN_TURN_LEFT_MS && distKiri <= 18.0f) {
        if (++cntDindingAda >= 2) {
          pindahState(STATE_FOLLOW_WALL, now);
          break;
        }
      } else if (distKiri > 18.0f) {
        cntDindingAda = 0; // Reset hanya jika dinding memang belum ada
      }

      // Jika waktu belok busur habis -> pindah ke REACQUIRE_WALL agar tidak muter terus
      if (elapsed >= (unsigned long)durasiBelokKiri) {
        pindahState(STATE_REACQUIRE_WALL, now);
      }
      break;
    }

    // ------------------------------------------------------------------------
    // STATE 5: MAJU LURUS & LENGKUNG HALUS CARI DINDING KIRI
    // ------------------------------------------------------------------------
    case STATE_REACQUIRE_WALL: {
      if (distDepan <= batasDepan) {
        pindahState(STATE_TURN_RIGHT, now);
        break;
      }

      // Tangkap dinding kiri (langsung jika cukup dekat, atau 2x konfirmasi jika <= 18 cm)
      if (distKiri <= 14.0f || (distKiri <= 18.0f && ++cntDindingAda >= 2)) {
        pindahState(STATE_FOLLOW_WALL, now);
        break;
      } else if (distKiri > 18.0f) {
        cntDindingAda = 0;
      }

      if (elapsed < REACQUIRE_STRAIGHT_MS || elapsed >= REACQUIRE_ARC_END_MS) {
        statusGerak = "MAJU LURUS (CARI DINDING)";
        setMotorHalus(baseSpeed, baseSpeed, 10.0f);
      } else {
        statusGerak = "LENGKUNG HALUS CARI DINDING";
        int vSeekL = max(minPWM, baseSpeed - 12);
        int vSeekR = min(maxPWM, baseSpeed + 8);
        setMotorHalus(vSeekL, vSeekR, 10.0f);
      }
      break;
    }
  }
}

// ============================================================================
//                       PENYIMPANAN FLASH (PREFERENCES)
// ============================================================================
void simpanKeFlash() {
  prefs.putFloat("kp", Kp);
  prefs.putFloat("ki", Ki);
  prefs.putFloat("kd", Kd);
  prefs.putFloat("sp", setpoint);
  prefs.putInt("speed", baseSpeed);
  prefs.putFloat("balans", balansMotor);
  prefs.putFloat("fbd", faktorRodaDalam);
  prefs.putInt("tbk", durasiBelokKiri);
  prefs.putFloat("bdepan", batasDepan);
  prefs.putString("ssid", wifiSsid);
  prefs.putString("pass", wifiPass);
  setLastMsg("Parameter tersimpan ke Flash!");
}

void muatDariFlash() {
  Kp              = prefs.getFloat("kp", KP_DEFAULT);
  Ki              = prefs.getFloat("ki", KI_DEFAULT);
  Kd              = prefs.getFloat("kd", KD_DEFAULT);
  setpoint        = prefs.getFloat("sp", SETPOINT_DEFAULT);
  baseSpeed       = prefs.getInt("speed", BASE_SPEED_DEF);
  balansMotor     = prefs.getFloat("balans", BALANS_DEFAULT);
  faktorRodaDalam = prefs.getFloat("fbd", FAKTOR_DALAM_DEF);
  durasiBelokKiri = prefs.getInt("tbk", DURASI_BELOK_KIRI_DEF);
  String sSsid    = prefs.getString("ssid", WIFI_SSID_DEF);
  String sPass    = prefs.getString("pass", WIFI_PASS_DEF);
  strlcpy(wifiSsid, sSsid.c_str(), sizeof(wifiSsid));
  strlcpy(wifiPass, sPass.c_str(), sizeof(wifiPass));
  batasDepan      = prefs.getFloat("bdepan", BATAS_DEPAN_DEF);
  hitungTrim();
}

void resetDefault() {
  Kp              = KP_DEFAULT;
  Ki              = KI_DEFAULT;
  Kd              = KD_DEFAULT;
  setpoint        = SETPOINT_DEFAULT;
  baseSpeed       = BASE_SPEED_DEF;
  balansMotor     = BALANS_DEFAULT;
  faktorRodaDalam = FAKTOR_DALAM_DEF;
  durasiBelokKiri = DURASI_BELOK_KIRI_DEF;
  batasDepan      = BATAS_DEPAN_DEF;
  hitungTrim();
  simpanKeFlash();
  resetPID();
  setLastMsg("Semua parameter di-RESET ke DEFAULT!");
}

// ============================================================================
//                       MEMORY PROFILE (Slot A / B / C)
// ============================================================================
const char* profNS(char slot) {
  if (slot == 'B') return PROF_NS_B;
  if (slot == 'C') return PROF_NS_C;
  return PROF_NS_A;
}

void simpanProfil(char slot) {
  Preferences p;
  p.begin(profNS(slot), false);
  p.putFloat("kp", Kp);    p.putFloat("ki", Ki);    p.putFloat("kd", Kd);
  p.putFloat("sp", setpoint); p.putInt("speed", baseSpeed);
  p.putFloat("balans", balansMotor); p.putFloat("fbd", faktorRodaDalam);
  p.putInt("tbk", durasiBelokKiri); p.putFloat("bdepan", batasDepan);
  p.end();
  setLastMsg("Profil %c disimpan ke Flash.", slot);
}

void muatProfil(char slot) {
  Preferences p;
  p.begin(profNS(slot), true);  // read-only
  Kp              = p.getFloat("kp",     Kp);
  Ki              = p.getFloat("ki",     Ki);
  Kd              = p.getFloat("kd",     Kd);
  setpoint        = p.getFloat("sp",     setpoint);
  baseSpeed       = p.getInt("speed",    baseSpeed);
  balansMotor     = p.getFloat("balans", balansMotor);
  faktorRodaDalam = p.getFloat("fbd",    faktorRodaDalam);
  durasiBelokKiri = p.getInt("tbk",      durasiBelokKiri);
  batasDepan      = p.getFloat("bdepan", batasDepan);
  p.end();
  hitungTrim(); resetPID();
  setLastMsg("Profil %c dimuat.", slot);
}

bool profilAda(char slot) {
  Preferences p;
  p.begin(profNS(slot), true);
  bool ada = p.isKey("kp");
  p.end();
  return ada;
}

void hapusProfil(char slot) {
  Preferences p;
  p.begin(profNS(slot), false);
  p.clear();
  p.end();
  setLastMsg("Profil %c dihapus.", slot);
}

// ============================================================================
//                       SENSOR LOG (Circular Buffer RAM)
// ============================================================================
void logTambahBaris() {
  uint16_t idx   = logHead % LOG_MAX_BARIS;
  LogBaris& b    = logBuf[idx];
  b.ms    = millis();
  b.state = modeManual ? 6 : (uint8_t)stateNav;
  b.distD = distDepan; b.distL = distKiri; b.distR = lastValidDistKanan;
  b.pwmL  = (int16_t)pwmKiriAktual; b.pwmR = (int16_t)pwmKananAktual;
  b.err   = errorPID; b.pidOut = pidOutput;
  logHead++;
  if (logCount < LOG_MAX_BARIS) logCount++;
}

String logBarisCsv(const LogBaris& b) {
  char buf[128];
  const char* stNm[] = {"SUSUR","PELAN","KANAN","LEWAT","KIRI","CARI","MANUAL"};
  uint8_t si = (b.state < 7) ? b.state : 0;
  snprintf(buf, sizeof(buf),
    "%lu,%s,%.1f,%.1f,%.1f,%d,%d,%.3f,%.3f\n",
    (unsigned long)b.ms, stNm[si],
    b.distD, b.distL, b.distR,
    (int)b.pwmL, (int)b.pwmR,
    b.err, b.pidOut);
  return String(buf);
}

// ============================================================================
//                         ANTARMUKA SERIAL MONITOR
// ============================================================================
void setLastMsg(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(lastLogMsg, sizeof(lastLogMsg), fmt, args);
  va_end(args);
  Serial.print(F(">> "));
  Serial.println(lastLogMsg);
}

static const char* namaStatePendek(StateNavigasi s) {
  switch (s) {
    case STATE_FOLLOW_WALL:      return "SUSUR";
    case STATE_APPROACH_WALL:    return "PELAN";
    case STATE_TURN_RIGHT:       return "KANAN";
    case STATE_CORNER_CLEARANCE: return "LEWAT";
    case STATE_TURN_LEFT:        return "KIRI ";
    case STATE_REACQUIRE_WALL:   return "CARI ";
    default:                     return "?????";
  }
}

static void formatJarak(float d, char* buf, size_t len) {
  if (d >= 900.0f) strlcpy(buf, "OPEN  ", len);
  else             snprintf(buf, len, "%5.1fcm", d);
}

// ============================================================================
//                     WEB UI & WIFI SERVER (HOTSPOT HP / STA)
// ============================================================================
const char PAGE_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="id"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>Wall Follower</title>
<style>
  :root{--bg:#111215;--sf:#181a1f;--bd:#272a30;--tx:#f4f4f5;--mt:#8b929e;--ac:#3b82f6;--ok:#22c55e;--no:#ef4444}
  *{box-sizing:border-box;font-family:system-ui,-apple-system,sans-serif;-webkit-tap-highlight-color:transparent}
  html,body{overscroll-behavior:none}
  body{margin:0;padding:14px;background:var(--bg);color:var(--tx);font-size:13px}
  .wrap{max-width:420px;margin:0 auto;display:flex;flex-direction:column;gap:10px}
  .hd{display:flex;justify-content:space-between;align-items:center;padding-bottom:10px;border-bottom:1px solid var(--bd)}
  .title{display:flex;align-items:center;gap:8px;font-weight:600;font-size:15px}
  .dot{width:8px;height:8px;border-radius:50%;background:var(--no)}
  .dot.on{background:var(--ok)}
  .pill{font-size:11px;font-weight:600;padding:2px 8px;border-radius:999px;background:var(--sf);border:1px solid var(--bd);color:var(--mt)}
  .mono{font-family:ui-monospace,SFMono-Regular,monospace;font-variant-numeric:tabular-nums}
  .sub{font-size:12px;color:var(--mt);margin-top:3px}
  .btn-run{border:0;border-radius:8px;padding:9px 16px;font-size:13px;font-weight:600;color:#fff;cursor:pointer;background:var(--ok)}
  .btn-run.stop{background:var(--no)}
  .grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px}
  .card{background:var(--sf);border:1px solid var(--bd);border-radius:10px;padding:10px 12px}
  .row{display:flex;justify-content:space-between;align-items:baseline}
  .lbl{color:var(--mt);font-size:12px}
  .val{font-weight:600;font-size:14px}
  .bar-bg{height:4px;background:var(--bd);border-radius:4px;margin-top:8px;overflow:hidden}
  .bar{height:100%;background:var(--ac);transition:width .2s}
  .tabs{display:grid;grid-template-columns:1fr 1fr 1fr 1fr;background:var(--sf);border:1px solid var(--bd);border-radius:9px;padding:3px;gap:3px}
  .tab{border:0;background:transparent;color:var(--mt);padding:7px;border-radius:6px;font-size:12px;font-weight:600;cursor:pointer}
  .tab.act{background:var(--bd);color:var(--tx)}
  .ctrl{display:flex;flex-direction:column;gap:8px}
  .step{display:flex;align-items:center;gap:6px}
  .step button{width:28px;height:28px;border-radius:6px;border:1px solid var(--bd);background:var(--bg);color:var(--tx);font-weight:600;font-size:15px;cursor:pointer}
  .step span{min-width:44px;text-align:center;font-weight:600}
  input[type=range]{width:100%;margin:6px 0 0;accent-color:var(--ac);height:4px}
  .hide{display:none}
  .actbar{display:flex;gap:8px;padding-top:2px}
  .btn-p{flex:1;border:0;border-radius:8px;padding:10px;background:var(--ac);color:#fff;font-weight:600;font-size:13px;cursor:pointer}
  .btn-s{border:1px solid var(--bd);border-radius:8px;padding:10px 14px;background:transparent;color:var(--mt);font-weight:600;font-size:13px;cursor:pointer}
  .msg{text-align:center;color:var(--mt);font-size:12px;min-height:16px}
  details{background:var(--sf);border:1px solid var(--bd);border-radius:10px;padding:9px 12px}
  summary{cursor:pointer;font-weight:600;font-size:12px;color:var(--mt);list-style:none;display:flex;justify-content:space-between;align-items:center}
  summary::-webkit-details-marker{display:none}
  .guide{margin:8px 0 0;padding-left:16px;color:var(--mt);font-size:12px;line-height:1.5}
  .guide b{color:var(--tx)}
  .pad-wrap{display:flex;justify-content:space-between;align-items:center;gap:12px;background:#101216;border:1px solid var(--bd);border-radius:18px;padding:16px;box-shadow:inset 0 2px 8px rgba(0,0,0,.6);touch-action:none;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none}
  .pad-col{display:flex;flex-direction:column;gap:8px}
  .pad-row{display:flex;gap:8px;align-items:center}
  .gp-btn{width:64px;height:56px;border:1px solid #323640;background:linear-gradient(180deg,#252830,#181a20);color:var(--tx);border-radius:12px;font-size:20px;font-weight:700;cursor:pointer;display:flex;align-items:center;justify-content:center;box-shadow:0 3px 0 #0b0c0e;transition:transform .06s,box-shadow .06s,background .08s;touch-action:none;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none}
  .gp-btn:active,.gp-btn.on{transform:translateY(2px);box-shadow:0 1px 0 #0b0c0e;background:var(--ac);color:#fff;border-color:#60a5fa}
  .ctrl-grid{display:grid;grid-template-columns:1.2fr 1fr 1fr 1fr 1fr;gap:6px;margin-top:10px}
  .gp-brk{border:1px solid #991b1b;background:linear-gradient(180deg,#ef4444,#b91c1c);color:#fff;border-radius:10px;padding:10px 6px;font-size:12px;font-weight:700;cursor:pointer;box-shadow:0 2px 0 #7f1d1d;touch-action:none;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none}
  .gp-brk:active,.gp-brk.on{transform:translateY(2px);box-shadow:none}
  .gp-pill{border:1px solid var(--bd);background:#1f2229;color:var(--tx);border-radius:10px;padding:10px 4px;font-size:11px;font-weight:700;cursor:pointer}
  .modebar{display:grid;grid-template-columns:1fr 1fr;gap:6px}
  .mbtn{border:1px solid var(--bd);background:var(--sf);color:var(--mt);border-radius:8px;padding:8px;font-size:12px;font-weight:700;cursor:pointer}
  .mbtn.auto{background:#166534;border-color:#22c55e;color:#fff}
  .mbtn.man{background:#1d4ed8;border-color:#3b82f6;color:#fff}
  body.cm-open{overflow:hidden}
  #conOverlay{position:fixed;inset:0;height:100dvh;z-index:50;background:var(--bg);display:none;flex-direction:column;padding:max(10px,env(safe-area-inset-top)) max(14px,env(safe-area-inset-right)) max(10px,env(safe-area-inset-bottom)) max(14px,env(safe-area-inset-left));overflow:hidden;touch-action:none;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none}
  #conOverlay.open{display:flex}
  .cm-top{display:flex;justify-content:space-between;align-items:center;gap:8px;padding-bottom:6px;border-bottom:1px solid var(--bd);flex-shrink:0}
  .cm-body{flex:1;display:grid;grid-template-columns:1fr 1.2fr 1fr;gap:12px;align-items:center;min-height:0;position:relative}
  .cm-zone{display:flex;align-items:center;justify-content:center;gap:10px;height:100%}
  .cm-zL{order:1;flex-direction:column}
  .cm-zC{order:2;flex-direction:column;gap:8px;padding:6px;background:var(--sf);border:1px solid var(--bd);border-radius:14px;width:100%;height:100%;justify-content:space-between}
  .cm-zR{order:3;flex-direction:row}
  .cm-body.kidal .cm-zL{order:3}
  .cm-body.kidal .cm-zR{order:1}
  .cm-btn{min-width:72px;min-height:72px;width:82px;height:82px;border-radius:16px;font-size:24px}
  .cm-gate,.cm-rot,.cm-disc{position:absolute;inset:0;background:rgba(17,18,21,.92);display:none;flex-direction:column;align-items:center;justify-content:center;gap:10px;text-align:center;z-index:60;padding:16px}
  .cm-disc{background:rgba(127,29,29,.92);z-index:65}
  .cm-gate.show,.cm-rot.show,.cm-disc.show{display:flex}
  button:disabled{opacity:.45;cursor:not-allowed}
  @keyframes blinkRed{0%,100%{opacity:1}50%{opacity:.25}}
  .blink{animation:blinkRed .55s infinite}
  .cm-bars{display:grid;grid-template-columns:1fr 1fr;gap:8px;width:100%}
  .cm-ctrl{display:grid;grid-template-columns:repeat(4,1fr);gap:5px;width:100%}
  .cm-brk-lg{width:100%;padding:12px 8px;font-size:14px}
  #cmChart{width:100%;height:54px;background:#101216;border:1px solid var(--bd);border-radius:8px;display:block}
  .cm-joy{width:144px;height:144px;border-radius:50%;background:radial-gradient(circle,#1e222a,#101216);border:2px solid #323640;position:relative;touch-action:none;user-select:none;-webkit-user-select:none;display:none;align-items:center;justify-content:center;box-shadow:inset 0 2px 10px rgba(0,0,0,.7)}
  .cm-knob{width:54px;height:54px;border-radius:50%;background:linear-gradient(180deg,#3b82f6,#1d4ed8);border:2px solid #93c5fd;position:absolute;pointer-events:none;box-shadow:0 3px 10px rgba(0,0,0,.5)}
  .cm-body.stick .cm-dpad{display:none}
  .cm-body.stick .cm-joy{display:flex}
  @media(orientation:portrait){#conOverlay.open .cm-rot{display:flex}}
</style></head><body><div class="wrap">
  <div class="hd">
    <div>
      <div class="title"><span id="dot" class="dot"></span>Wall Follower <span id="bSt" class="pill mono">LURUS</span> <span id="hdLat" class="pill mono">-- ms</span></div>
      <div class="sub mono">L:<span id="pL">0</span> R:<span id="pR">0</span> · Out:<span id="out">0.0</span> · <span id="up">00:00</span></div>
    </div>
    <button id="btnToggle" class="btn-run" onclick="toggleRun()">START</button>
  </div>

  <div class="modebar">
    <button id="mAuto" class="mbtn auto" onclick="manMode(false)">🤖 AUTO (FSM)</button>
    <button id="mMan" class="mbtn" onclick="manMode(true)">🕹 MANUAL</button>
  </div>

  <div class="grid2">
    <div class="card">
      <div class="row"><span class="lbl">Depan</span><span id="vD" class="val mono">-</span></div>
      <div class="bar-bg"><div id="bD" class="bar" style="width:0%"></div></div>
    </div>
    <div class="card">
      <div class="row"><span class="lbl">Kiri</span><span id="vK" class="val mono">-</span></div>
      <div class="bar-bg"><div id="bK" class="bar" style="width:0%;background:var(--ok)"></div></div>
    </div>
  </div>

  <div class="tabs">
    <button id="t1" class="tab act" onclick="setTab(1)">Utama</button>
    <button id="t2" class="tab" onclick="setTab(2)">Lanjutan</button>
    <button id="t3" class="tab" onclick="setTab(3)">Profil</button>
    <button id="t4" class="tab" onclick="setTab(4)">Manual</button>
  </div>

  <div id="p1" class="ctrl">
    <div class="card">
      <div class="row">
        <span class="lbl">Speed (PWM)</span>
        <div class="step"><button onclick="step('speed',-5)">-</button><span id="l_speed" class="mono">75</span><button onclick="step('speed',5)">+</button></div>
      </div>
      <input id="speed" type="range" min="40" max="180" step="5" oninput="setP('speed',this.value)">
    </div>
    <div class="card">
      <div class="row">
        <span class="lbl">Balans (-R / +L)</span>
        <div class="step"><button onclick="step('balans',-0.01)">-</button><span id="l_balans" class="mono">0.05</span><button onclick="step('balans',0.01)">+</button></div>
      </div>
      <input id="balans" type="range" min="-0.30" max="0.30" step="0.01" oninput="setP('balans',this.value)">
    </div>
    <div class="grid2">
      <div class="card">
        <div class="row"><span class="lbl">Kp</span><span id="l_kp" class="val mono">1.20</span></div>
        <input id="kp" type="range" min="0" max="5" step="0.05" oninput="setP('kp',this.value)">
      </div>
      <div class="card">
        <div class="row"><span class="lbl">Kd</span><span id="l_kd" class="val mono">0.40</span></div>
        <input id="kd" type="range" min="0" max="3" step="0.05" oninput="setP('kd',this.value)">
      </div>
    </div>
  </div>

  <div id="p2" class="ctrl hide">
    <div class="card">
      <div class="row"><span class="lbl">Batas Depan (cm)</span><span id="l_bdepan" class="val mono">25.0</span></div>
      <input id="bdepan" type="range" min="15" max="35" step="1" oninput="setP('bdepan',this.value)">
      <div class="row" style="margin-top:10px"><span class="lbl">Target Kiri (cm)</span><span id="l_sp" class="val mono">12.0</span></div>
      <input id="sp" type="range" min="8" max="20" step="0.5" oninput="setP('sp',this.value)">
      <div class="row" style="margin-top:10px"><span class="lbl">Rasio Dalam</span><span id="l_fdalam" class="val mono">0.67</span></div>
      <input id="fdalam" type="range" min="0.30" max="0.85" step="0.01" oninput="setP('fdalam',this.value)">
      <div class="row" style="margin-top:10px"><span class="lbl">Belok Kiri 90° (ms)</span><span id="l_tbk" class="val mono">650</span></div>
      <input id="tbk" type="range" min="250" max="1500" step="25" oninput="setP('tbk',this.value)">
      <div class="row" style="margin-top:10px"><span class="lbl">Ki</span><span id="l_ki" class="val mono">0.0010</span></div>
      <input id="ki" type="range" min="0" max="0.05" step="0.001" oninput="setP('ki',this.value)">
    </div>
  </div>

  <div class="actbar">
    <button class="btn-p" onclick="sendCmd('save')">Simpan Flash</button>
    <button class="btn-s" onclick="sendCmd('reset')">Reset</button>
  </div>
  <div id="msg" class="msg">Siap</div>

  <!-- Tab 3: Memory Profile -->
  <div id="p3" class="ctrl hide">
    <div class="card" style="margin-bottom:8px">
      <div class="row"><span class="lbl" style="font-size:11px">Simpan/muat set parameter ke slot A, B, atau C di Flash NVS</span></div>
    </div>
    <div id="profCards"></div>
    <div id="profMsg" class="msg" style="margin-top:4px"></div>
  </div>

  <!-- Tab 4: Manual Control + Sensor Log -->
  <div id="p4" class="ctrl hide">
    <div class="card" style="margin-top:0">
      <div class="row" style="margin-bottom:8px">
        <span class="lbl" style="font-weight:600">Gamepad Konsol</span>
        <div style="display:flex;align-items:center;gap:6px">
          <span class="sub mono">SPD:<b id="mSpd">75</b> · BAL:<b id="mBal">0.05</b></span>
          <button class="btn-s" style="padding:4px 8px;font-size:11px" onclick="openConsole()">🎮 Console</button>
        </div>
      </div>
      <div class="pad-wrap" oncontextmenu="return false;">
        <div class="pad-col">
          <button id="gp_fwd" class="gp-btn" data-act="fwd">▲</button>
          <button id="gp_rev" class="gp-btn" data-act="rev">▼</button>
        </div>
        <div class="pad-row">
          <button id="gp_left" class="gp-btn" data-act="left">◀</button>
          <button id="gp_right" class="gp-btn" data-act="right">▶</button>
        </div>
      </div>
      <div class="ctrl-grid">
        <button class="gp-brk" data-act="brake">■ REM</button>
        <button class="gp-pill" onclick="step('speed',-10)">SPD-</button>
        <button class="gp-pill" onclick="step('speed',10)">SPD+</button>
        <button class="gp-pill" onclick="step('balans',-0.02)">BAL-</button>
        <button class="gp-pill" onclick="step('balans',0.02)">BAL+</button>
      </div>
      <div class="sub" style="text-align:center;margin-top:6px">Tahan = jalan · Lepas = rem otomatis · Serong? atur BAL-/+</div>
    </div>
    <div class="card" style="margin-top:0">
      <div class="row"><span class="lbl" style="font-weight:600">Sensor Log</span><span id="logBadge" style="font-size:11px;font-weight:600;padding:2px 8px;border-radius:999px;background:#374151;color:#9ca3af">Berhenti</span></div>
      <div class="sub" id="logInfo" style="margin-top:4px">0 / 500 baris</div>
      <div style="display:flex;gap:5px;margin-top:8px;flex-wrap:wrap">
        <button class="btn-s" onclick="logStart(false)">▶ Rekam 1 Hz</button>
        <button class="btn-s" onclick="logStart(true)">⚡ Rekam 25 ms</button>
        <button class="btn-s" onclick="logStop()">⏹ Stop</button>
        <a href="/log/download" download="sensor_log.csv" style="text-decoration:none">
          <button class="btn-s">⬇ CSV</button>
        </a>
        <button class="btn-s" style="color:#ef4444" onclick="logClear()">🗑</button>
      </div>
      <div style="display:flex;gap:6px;margin-top:8px;align-items:center">
        <select id="logProfSlot" style="background:var(--bg);color:var(--tx);border:1px solid var(--bd);border-radius:6px;padding:7px 8px;font-size:12px">
          <option value="A">Profil A</option>
          <option value="B">Profil B</option>
          <option value="C">Profil C</option>
        </select>
        <button class="btn-p" style="padding:7px 10px;font-size:12px" onclick="saveLogProf()">💾 Simpan ke Profil</button>
      </div>
      <div id="logMsg" class="msg" style="margin-top:4px"></div>
    </div>
  </div>

  <details>
    <summary id="guideTitle">Panduan Tab Utama <span>▾</span></summary>
    <ol id="guideList" class="guide"></ol>
  </details>
</div>
<div id="conOverlay" oncontextmenu="return false;">
  <div class="cm-top">
    <div class="title" style="font-size:13px"><span id="cmDot" class="dot on"></span>🎮 Console <span id="cmModePill" class="pill mono">AUTO</span> <span id="cmLat" class="pill mono">-- ms</span></div>
    <div style="display:flex;gap:6px;align-items:center">
      <button id="btnStick" class="btn-s" style="padding:5px 9px;font-size:11px" onclick="toggleStick()">🕹 D-Pad</button>
      <button id="btnKidal" class="btn-s" style="padding:5px 9px;font-size:11px" onclick="toggleKidal()">⇄ Kidal: OFF</button>
      <button class="btn-s" style="padding:5px 10px;font-size:11px;color:#fff;border-color:var(--no)" onclick="closeConsole()">✕ Keluar</button>
    </div>
  </div>
  <div id="cmBody" class="cm-body">
    <div class="cm-zone cm-zL">
      <button class="gp-btn cm-btn cm-dpad" data-act="fwd">▲</button>
      <button class="gp-btn cm-btn cm-dpad" data-act="rev">▼</button>
      <div id="cmJoy" class="cm-joy"><div id="cmKnob" class="cm-knob"></div></div>
    </div>
    <div class="cm-zone cm-zC">
      <div class="row" style="width:100%"><span class="lbl">SPD:<b id="cmSpd">75</b> · BAL:<b id="cmBal">0.05</b></span><b id="cmModeTxt" class="mono" style="font-size:11px">-</b></div>
      <div class="cm-bars">
        <div>
          <div class="row"><span class="lbl" style="font-size:11px">Depan</span><span id="cmVD" class="mono" style="font-size:11px;font-weight:700">-</span></div>
          <div class="bar-bg" style="margin-top:4px"><div id="cmBD" class="bar" style="width:0%"></div></div>
        </div>
        <div>
          <div class="row"><span class="lbl" style="font-size:11px">Kiri</span><span id="cmVK" class="mono" style="font-size:11px;font-weight:700">-</span></div>
          <div class="bar-bg" style="margin-top:4px"><div id="cmBK" class="bar" style="width:0%"></div></div>
        </div>
      </div>
      <canvas id="cmChart" width="240" height="54"></canvas>
      <div class="cm-ctrl">
        <button class="gp-pill" onclick="step('speed',-10)">SPD-</button>
        <button class="gp-pill" onclick="step('speed',10)">SPD+</button>
        <button class="gp-pill" onclick="step('balans',-0.02)">BAL-</button>
        <button class="gp-pill" onclick="step('balans',0.02)">BAL+</button>
      </div>
      <button class="gp-brk cm-brk-lg" data-act="brake">■ REM</button>
    </div>
    <div class="cm-zone cm-zR">
      <button class="gp-btn cm-btn cm-dpad" data-act="left">◀</button>
      <button class="gp-btn cm-btn cm-dpad" data-act="right">▶</button>
    </div>
    <div id="cmGate" class="cm-gate show">
      <div style="font-weight:700;font-size:15px">Mode AUTO aktif</div>
      <div class="sub">Console hanya bisa dipakai saat mode MANUAL aktif.</div>
      <button class="btn-p" style="flex:0;padding:10px 18px" onclick="manMode(true)">🕹 Aktifkan MANUAL</button>
    </div>
    <div id="cmDisc" class="cm-disc">
      <div style="font-weight:800;font-size:18px;color:#fff">⚠ TERPUTUS</div>
      <div class="sub" style="color:#fecaca">Koneksi ke ESP32 hilang. Semua kontrol dikunci & rem dikirim.</div>
    </div>
  </div>
  <div class="cm-rot">
    <div style="font-size:28px">📱↻</div>
    <div style="font-weight:700;font-size:15px">Putar HP ke landscape</div>
    <button class="btn-s" onclick="closeConsole()">✕ Keluar</button>
  </div>
</div>
<script>
let isRun=true, isManual=false, isOnline=true, connFail=0, busy=false, tm;
function vib(p){try{if(navigator.vibrate)navigator.vibrate(p);}catch(e){}}
function setOnline(ok){
  const was=isOnline; isOnline=ok;
  document.getElementById('cmDisc').classList.toggle('show',!ok);
  document.getElementById('cmDot').className='dot'+(ok?' on':'');
  const hl=document.getElementById('hdLat');
  if(!ok){hl.textContent='Terputus';hl.style.background='#7f1d1d';hl.style.color='#fecaca';hl.style.borderColor='var(--no)';}
  else{hl.style.background='';hl.style.color='';hl.style.borderColor='';}
  document.querySelectorAll('#btnToggle,.mbtn,.gp-btn,.gp-brk,.gp-pill').forEach(b=>b.disabled=!ok);
  if(was&&!ok){releaseAllMan();vib([120,60,120]);}
}
const GUIDES={
  1:{t:'Panduan Tab Utama (Tuning Dasar & Lurus)',l:[
    '<b>Tes Balans dulu di area terbuka / Mode Manual:</b> Jika jalan lurus serong ke <b>kanan</b> → naikkan <b>Balans (+)</b> (+0.02 s/d +0.05). Serong ke <b>kiri</b> → turunkan <b>Balans (-)</b>.',
    '<b>Beda salah Balans vs salah PID:</b> Salah <i>Balans</i> bikin belok konstan ke satu arah meski di tempat lapang; salah <i>PID</i> bikin robot goyang kiri-kanan (zig-zag) di dekat dinding.',
    '<b>Robot zig-zag / osilasi cepat di dinding lurus:</b> Turunkan <b>Kp</b> (-0.1) atau naikkan <b>Kd</b> (+0.1) untuk meredam.',
    '<b>Robot telat / lambat mendekat saat menjauh dari dinding:</b> Naikkan <b>Kp</b> (+0.1 s/d +0.2).',
    '<b>Sering bablas sebelum sempat belok:</b> Turunkan <b>Speed</b> (-5 s/d -10 PWM); naikkan bertahap jika sudah stabil.',
    '<b>Wajib klik Simpan Flash:</b> Semua perubahan slider hanya di RAM sampai kamu klik <b>Simpan Flash</b>.'
  ]},
  2:{t:'Panduan Tab Lanjutan (Tikungan & Koridor Sempit)',l:[
    '<b>Nyenggol / menabrak dinding depan saat sudut dalam:</b> Naikkan <b>Batas Depan</b> (26–30 cm) agar belok lebih awal, atau turunkan <b>Rasio Dalam</b> (0.50–0.60) agar belok lebih tajam.',
    '<b>Belok kanan terlalu melebar di lorong sempit:</b> Turunkan <b>Rasio Dalam</b> (-0.05) atau turunkan <b>Speed</b>.',
    '<b>Sudut luar: belok kiri kurang dari 90° (masih miring):</b> Naikkan <b>Belok Kiri 90°</b> (+50 ms).',
    '<b>Sudut luar: belok kiri kebablasan (> 90°):</b> Turunkan <b>Belok Kiri 90°</b> (-50 ms).',
    '<b>Jarak susur terlalu mepet/jauh ke dinding kiri:</b> Atur <b>Target Kiri (cm)</b> (ideal 10–14 cm).',
    '<b>Jarak susur konstan meleset 1–2 cm:</b> Naikkan <b>Ki</b> tipis (0.001–0.004); jika mulai goyang, kembalikan ke 0.001.'
  ]},
  3:{t:'Panduan Tab Profil (Slot Memori A/B/C)',l:[
    '<b>Fungsi Profil (Tes Dev AI & Human Test):</b> Slot A/B/C disimpan terpisah dari setelan default Automation.',
    '<b>Simpan eksperimen:</b> Klik <b>Simpan→A/B/C</b> untuk menyimpan 9 parameter aktif saat ini.',
    '<b>Uji coba profil lain:</b> Klik <b>Muat A/B/C</b> untuk langsung menerapkan parameter ke RAM tanpa merusak default Flash.',
    '<b>Jadikan default Automation permanen:</b> Setelah <b>Muat</b> dan cocok, klik <b>Simpan Flash</b>.',
    '<b>Hapus slot:</b> Klik <b>Hapus</b> untuk mengosongkan slot yang tidak dipakai.'
  ]},
  4:{t:'Panduan Tab Manual, Kalibrasi & Rekam Log',l:[
    '<b>Pindah Mode 1-Klik:</b> Klik <b>🕹 MANUAL</b> atau <b>🤖 AUTO</b> kapan saja di bar atas — tidak perlu tekan STOP/START dulu.',
    '<b>Jalan lurus miring di Manual:</b> Gunakan tombol <b>BAL- / BAL+</b> di bawah tombol REM (atau atur <b>Balans</b> di Tab Utama).',
    '<b>Anti-nyangkut muter (Deadman 600ms):</b> Tahan tombol untuk jalan, lepas untuk rem. Jika sinyal WiFi putus > 0.6 detik, robot otomatis berhenti.',
    '<b>Rekam 1 Hz vs 25 ms:</b> <b>1 Hz</b> (1 baris/dtk, ±8 menit) untuk lintasan penuh; <b>25 ms</b> (40 baris/dtk, ±12.5 dtk) untuk detail tikungan/PID.',
    '<b>Output Rekam:</b> Sensor tidak memengaruhi gerak saat Manual, hanya dicatat ke log. Selesai rekam, klik <b>⬇ CSV</b> untuk analisis AI atau <b>💾 Simpan ke Profil</b>.'
  ]}
};
function fmt(d){return d>=900?'OPEN':d.toFixed(1)+' cm'}
function pct(d){return d>=900?100:Math.min(100,Math.max(0,(d/40)*100))}
function setTab(n){
  [1,2,3,4].forEach(i=>{
    document.getElementById('p'+i).classList.toggle('hide',n!==i);
    document.getElementById('t'+i).className='tab'+(n===i?' act':'');
  });
  const g=GUIDES[n];
  if(g){
    document.getElementById('guideTitle').innerHTML=g.t+' <span>▾</span>';
    document.getElementById('guideList').innerHTML=g.l.map(x=>'<li>'+x+'</li>').join('');
  }
  if(n===3) refreshProfiles();
  if(n===4) refreshLogStatus();
}
async function poll(){
  const ac=typeof AbortController!=='undefined'?new AbortController():null;
  const tid=ac?setTimeout(()=>ac.abort(),1500):null;
  const t0=Date.now();
  try{
    const r=await fetch('/status',ac?{signal:ac.signal}:{});
    if(tid)clearTimeout(tid);
    const j=await r.json();
    const lat=Math.max(1,Date.now()-t0);
    connFail=0; setOnline(true);
    document.getElementById('hdLat').textContent=lat+' ms';
    document.getElementById('cmLat').textContent=lat+' ms';
    isRun=j.run; isManual=!!j.manual;
    document.getElementById('dot').className='dot'+(j.run?' on':'');
    const btn=document.getElementById('btnToggle');
    btn.textContent=j.run?'STOP':'START'; btn.className='btn-run'+(j.run?' stop':'');
    document.getElementById('bSt').textContent=j.manual?'MANUAL':j.state;
    const m=String(Math.floor(j.uptime/60)).padStart(2,'0'), s=String(j.uptime%60).padStart(2,'0');
    document.getElementById('up').textContent=m+':'+s;
    document.getElementById('pL').textContent=j.pwmL;
    document.getElementById('pR').textContent=j.pwmR;
    document.getElementById('out').textContent=j.out.toFixed(2);
    document.getElementById('vD').textContent=fmt(j.depan);
    document.getElementById('vK').textContent=fmt(j.kiri);
    document.getElementById('bD').style.width=pct(j.depan)+'%';
    document.getElementById('bK').style.width=pct(j.kiri)+'%';
    // update mode switcher & quick info
    document.getElementById('mAuto').className='mbtn'+(!j.manual?' auto':'');
    document.getElementById('mMan').className='mbtn'+(j.manual?' man':'');
    document.getElementById('mSpd').textContent=j.speed;
    document.getElementById('mBal').textContent=j.balans.toFixed(2);
    syncConUI(j);
    if(!busy){
      const map={kp:j.kp.toFixed(2),ki:j.ki.toFixed(4),kd:j.kd.toFixed(2),speed:j.speed,
                 balans:j.balans.toFixed(2),sp:j.setpoint.toFixed(1),bdepan:j.bdepan.toFixed(1),fdalam:j.fdalam.toFixed(2),tbk:j.tbk};
      for(const k in map){document.getElementById(k).value=map[k];document.getElementById('l_'+k).textContent=map[k];}
    }
  }catch(e){
    if(tid)clearTimeout(tid);
    connFail++;
    if(connFail>=2)setOnline(false);
  }
}
function step(k,d){
  const el=document.getElementById(k);
  const nv=Math.min(Number(el.max),Math.max(Number(el.min),Number(el.value)+d));
  const dec=(k==='balans')?2:0;
  el.value=nv.toFixed(dec); setP(k,el.value);
}
function setP(k,v){
  busy=true; document.getElementById('l_'+k).textContent=v;
  clearTimeout(tm);
  tm=setTimeout(async()=>{
    await fetch('/set',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:k+'='+encodeURIComponent(v)});
    document.getElementById('msg').textContent=k+' = '+v;
    setTimeout(()=>{busy=false;},350);
  },120);
}
async function toggleRun(){await sendCmd(isRun?'stop':'start');}
async function sendCmd(a){
  await fetch('/cmd',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'action='+a});
  document.getElementById('msg').textContent='Perintah: '+a;
  poll();
}
// --- Profile ---
function post(url,body){return fetch(url,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body});}
async function refreshProfiles(){
  try{
    const d=await(await fetch('/profiles')).json();
    const slots=['A','B','C'];
    document.getElementById('profCards').innerHTML=slots.map(s=>`
      <div class="card" style="margin-bottom:8px">
        <div class="row"><b>Profil ${s}</b><span style="font-size:11px;color:${d[s]?'var(--ok)':'var(--mt)'}">${d[s]?'✅ ada':'⬜ kosong'}</span></div>
        <div style="display:flex;gap:5px;margin-top:8px;flex-wrap:wrap">
          <button class="btn-s" onclick="profAct('save','${s}')">💾 Simpan→${s}</button>
          <button class="btn-s" ${d[s]?'':'disabled'} onclick="profAct('load','${s}')">📂 Muat ${s}</button>
          <button class="btn-s" ${d[s]?'':'disabled'} style="color:#ef4444" onclick="profAct('clear','${s}')">🗑 Hapus</button>
        </div>
      </div>`).join('');
  }catch(e){}
}
async function profAct(action,slot){
  await post('/profile','action='+action+'&slot='+slot);
  document.getElementById('profMsg').textContent='Profil '+slot+': '+action+' OK';
  refreshProfiles();
}
// --- Manual ---
let activeAct='', hbTimer=null, manBusy=false, manNext='', wakeLock=null;
const ptrMap=new Map(), keySet=new Set();
async function sendMan(act){
  if(manBusy){manNext=act;return;}
  manBusy=true;
  try{await post('/manual','action='+act);}catch(e){}
  manBusy=false;
  if(manNext){const n=manNext;manNext='';sendMan(n);}
}
function resolveAct(){
  const dirs=new Set(keySet);
  ptrMap.forEach(v=>dirs.add(v.act));
  const f=dirs.has('fwd'), r=dirs.has('rev'), l=dirs.has('left'), rg=dirs.has('right');
  if((f&&r)||(l&&rg)||(!f&&!r&&!l&&!rg))return 'brake';
  const out=Number(document.getElementById('speed').value)||75;
  const inn=Math.max(40,Math.round(out*(Number(document.getElementById('fdalam').value)||0.67)));
  if(f&&l)return 'left';
  if(f&&rg)return 'right';
  if(r&&l)return 'drive&L='+(-inn)+'&R='+(-out);
  if(r&&rg)return 'drive&L='+(-out)+'&R='+(-inn);
  if(f)return 'fwd';
  if(r)return 'rev';
  if(l)return 'left';
  if(rg)return 'right';
  return 'brake';
}
function syncMan(){
  const next=resolveAct();
  if(next==='brake'){
    const was=activeAct!=='';
    clearInterval(hbTimer); hbTimer=null; activeAct=''; manNext='';
    if(was)sendMan('brake');
    return;
  }
  const ch=(next!==activeAct);
  activeAct=next;
  if(ch)sendMan(activeAct);
  if(!hbTimer)hbTimer=setInterval(()=>{if(activeAct)sendMan(activeAct);},250);
}
function releaseAllMan(){
  const was=activeAct!==''||ptrMap.size>0||keySet.size>0||joyPtr!==null;
  ptrMap.clear(); keySet.clear(); joyPtr=null;
  const kn=document.getElementById('cmKnob'); if(kn)kn.style.transform='translate(0px,0px)';
  document.querySelectorAll('.gp-btn.on,.gp-brk.on').forEach(b=>b.classList.remove('on'));
  clearInterval(hbTimer); hbTimer=null; activeAct=''; manNext='';
  if(was)sendMan('brake');
}
function bindPad(){
  document.querySelectorAll('.gp-btn,.gp-brk').forEach(el=>{
    const act=el.dataset.act; if(!act)return;
    el.addEventListener('pointerdown',e=>{
      if(!isOnline||el.disabled)return;
      e.preventDefault();
      try{el.setPointerCapture(e.pointerId);}catch(x){}
      el.classList.add('on');
      if(act==='brake'){vib([40,30,40]);releaseAllMan();sendMan('brake');return;}
      vib(10);
      ptrMap.set(e.pointerId,{el,act});
      syncMan();
    });
    const rel=e=>{
      if(act==='brake'){el.classList.remove('on');return;}
      if(!ptrMap.has(e.pointerId))return;
      ptrMap.delete(e.pointerId);
      let still=false; ptrMap.forEach(v=>{if(v.el===el)still=true;});
      if(!still&&!keySet.has(act))el.classList.remove('on');
      syncMan();
    };
    el.addEventListener('pointerup',rel);
    el.addEventListener('pointercancel',rel);
    el.addEventListener('pointerleave',rel);
    el.addEventListener('lostpointercapture',rel);
  });
}
async function manMode(on){
  releaseAllMan();
  await post('/manual','action='+(on?'start':'stop'));
  if(on) setTab(4);
  poll();
}
function padActive(){return !document.getElementById('p4').classList.contains('hide')||document.getElementById('conOverlay').classList.contains('open');}
window.addEventListener('keydown',e=>{
  if(e.repeat||!isOnline||!padActive())return;
  const k=e.key.toLowerCase();
  const m={arrowup:'fwd',w:'fwd',arrowdown:'rev',s:'rev',arrowleft:'left',a:'left',arrowright:'right',d:'right',' ':'brake'};
  if(!m[k])return;
  e.preventDefault();
  if(m[k]==='brake'){vib([40,30,40]);releaseAllMan();sendMan('brake');return;}
  keySet.add(m[k]);
  const b=document.getElementById('gp_'+m[k]); if(b)b.classList.add('on');
  syncMan();
});
window.addEventListener('keyup',e=>{
  if(!padActive())return;
  const k=e.key.toLowerCase();
  const m={arrowup:'fwd',w:'fwd',arrowdown:'rev',s:'rev',arrowleft:'left',a:'left',arrowright:'right',d:'right'};
  if(!m[k])return;
  keySet.delete(m[k]);
  const b=document.getElementById('gp_'+m[k]); if(b)b.classList.remove('on');
  syncMan();
});
document.addEventListener('visibilitychange',()=>{
  if(document.hidden)releaseAllMan();
  else if(document.getElementById('conOverlay').classList.contains('open'))reqWake();
});
window.addEventListener('pagehide',releaseAllMan);
window.addEventListener('blur',releaseAllMan);
// --- Log ---
async function logStart(fast){
  await post('/log/start','fast='+(fast?'1':'0'));
  refreshLogStatus();
}
async function logStop(){await post('/log/stop',''); refreshLogStatus();}
async function logClear(){await post('/log/clear',''); refreshLogStatus();}
async function saveLogProf(){
  const s=document.getElementById('logProfSlot').value;
  await post('/profile','action=save&slot='+s);
  document.getElementById('logMsg').textContent='Parameter aktif disimpan ke Profil '+s;
}
async function refreshLogStatus(){
  try{
    const d=await(await fetch('/log/status')).json();
    const badge=document.getElementById('logBadge');
    const info=document.getElementById('logInfo');
    if(d.aktif){badge.textContent=d.fast?'⚡ 25ms':'▶ 1Hz';badge.style.background='#166534';badge.style.color='#86efac';}
    else{badge.textContent='⏹ Berhenti';badge.style.background='#374151';badge.style.color='#9ca3af';}
    info.textContent=d.baris+' / '+d.max+' baris';
  }catch(e){}
}
// --- Console Mode ---
function applyKidal(){
  let k=false; try{k=localStorage.getItem('wf_kidal')==='1';}catch(e){}
  document.getElementById('cmBody').classList.toggle('kidal',k);
  document.getElementById('btnKidal').textContent='⇄ Kidal: '+(k?'ON':'OFF');
}
function toggleKidal(){
  let k=false; try{k=localStorage.getItem('wf_kidal')==='1'; localStorage.setItem('wf_kidal',k?'0':'1');}catch(e){}
  applyKidal();
}
const cmHist=[];
function drawCmChart(bd,sp){
  const cv=document.getElementById('cmChart');
  if(!cv||!cv.getContext)return;
  const ctx=cv.getContext('2d'), w=cv.width, h=cv.height;
  ctx.clearRect(0,0,w,h);
  const y=v=>h-Math.min(60,Math.max(0,v))/60*h;
  ctx.strokeStyle='#272a30'; ctx.lineWidth=1;
  [bd,sp].forEach(t=>{ctx.beginPath();ctx.moveTo(0,y(t));ctx.lineTo(w,y(t));ctx.stroke();});
  if(cmHist.length<2)return;
  const plot=(k,col)=>{
    ctx.strokeStyle=col; ctx.lineWidth=1.6; ctx.beginPath();
    cmHist.forEach((p,i)=>{
      const x=i/(cmHist.length-1)*w, py=y(p[k]);
      if(i===0)ctx.moveTo(x,py); else ctx.lineTo(x,py);
    });
    ctx.stroke();
  };
  plot('d','#3b82f6'); plot('k','#22c55e');
}
function syncConUI(j){
  const m=j?!!j.manual:isManual;
  document.getElementById('cmModePill').textContent=m?'MANUAL':'AUTO';
  document.getElementById('cmModeTxt').textContent=m?'MANUAL':'AUTO (FSM)';
  document.getElementById('cmGate').classList.toggle('show',!m);
  if(j){
    document.getElementById('cmSpd').textContent=j.speed;
    document.getElementById('cmBal').textContent=j.balans.toFixed(2);
    document.getElementById('cmVD').textContent=fmt(j.depan);
    document.getElementById('cmVK').textContent=fmt(j.kiri);
    const bD=document.getElementById('cmBD'), bK=document.getElementById('cmBK');
    bD.style.width=pct(j.depan)+'%';
    bK.style.width=pct(j.kiri)+'%';
    const dDanger=j.depan<j.bdepan;
    bD.style.background=dDanger?'var(--no)':(j.depan<j.bdepan+10?'#eab308':'var(--ok)');
    bD.classList.toggle('blink',dDanger);
    const dk=Math.abs(j.kiri-j.setpoint);
    bK.style.background=(j.kiri>=900||dk>8)?'var(--no)':(dk>3.5?'#eab308':'var(--ok)');
    cmHist.push({d:Math.min(60,j.depan),k:Math.min(60,j.kiri)});
    if(cmHist.length>60)cmHist.shift();
    drawCmChart(j.bdepan,j.setpoint);
  }
}
async function reqWake(){
  try{if(navigator.wakeLock&&!wakeLock){wakeLock=await navigator.wakeLock.request('screen');wakeLock.addEventListener('release',()=>{wakeLock=null;});}}catch(e){}
}
async function relWake(){
  try{if(wakeLock){await wakeLock.release();wakeLock=null;}}catch(e){}
}
async function openConsole(){
  applyKidal(); syncConUI();
  document.getElementById('conOverlay').classList.add('open');
  document.body.classList.add('cm-open');
  reqWake();
  try{if(document.documentElement.requestFullscreen)await document.documentElement.requestFullscreen();}catch(e){}
  try{if(screen.orientation&&screen.orientation.lock)await screen.orientation.lock('landscape');}catch(e){}
}
async function closeConsole(){
  releaseAllMan();
  relWake();
  document.getElementById('conOverlay').classList.remove('open');
  document.body.classList.remove('cm-open');
  try{if(screen.orientation&&screen.orientation.unlock)screen.orientation.unlock();}catch(e){}
  try{if(document.fullscreenElement&&document.exitFullscreen)await document.exitFullscreen();}catch(e){}
}
let stickMode=false, joyPtr=null, joyLastMs=0;
function toggleStick(){
  releaseAllMan();
  stickMode=!stickMode;
  document.getElementById('cmBody').classList.toggle('stick',stickMode);
  document.getElementById('btnStick').textContent=stickMode?'🕹 Stick':'🕹 D-Pad';
}
function joyCalc(dx,dy,maxR){
  const r=Math.hypot(dx,dy), dz=0.14;
  const cr=Math.min(maxR,r), ang=Math.atan2(dy,dx);
  const kx=cr*Math.cos(ang), ky=cr*Math.sin(ang);
  const nr=cr/maxR;
  if(nr<=dz)return {act:'brake',kx,ky};
  const mag=(nr-dz)/(1-dz);
  const thr=-(ky/cr)*mag, str=(kx/cr)*mag;
  const spd=Number(document.getElementById('speed').value)||75;
  const L=Math.round(Math.max(-1,Math.min(1,thr+str))*spd);
  const R=Math.round(Math.max(-1,Math.min(1,thr-str))*spd);
  return {act:(L===0&&R===0)?'brake':('drive&L='+L+'&R='+R),kx,ky};
}
function bindJoy(){
  const pad=document.getElementById('cmJoy'), kn=document.getElementById('cmKnob');
  if(!pad||!kn)return;
  const upd=(e,force)=>{
    const rc=pad.getBoundingClientRect(), cx=rc.left+rc.width/2, cy=rc.top+rc.height/2;
    const maxR=Math.max(20,rc.width/2-27);
    const res=joyCalc(e.clientX-cx,e.clientY-cy,maxR);
    kn.style.transform=`translate(${res.kx.toFixed(1)}px,${res.ky.toFixed(1)}px)`;
    if(res.act==='brake'){
      if(activeAct){clearInterval(hbTimer);hbTimer=null;activeAct='';manNext='';sendMan('brake');}
      return;
    }
    const now=Date.now();
    if(force||now-joyLastMs>=50){
      joyLastMs=now; activeAct=res.act; sendMan(activeAct);
      if(!hbTimer)hbTimer=setInterval(()=>{if(activeAct)sendMan(activeAct);},250);
    }
  };
  pad.addEventListener('pointerdown',e=>{
    if(!isOnline||!stickMode)return;
    e.preventDefault(); joyPtr=e.pointerId;
    try{pad.setPointerCapture(e.pointerId);}catch(x){}
    vib(10); upd(e,true);
  });
  pad.addEventListener('pointermove',e=>{if(joyPtr===e.pointerId)upd(e,false);});
  const rel=e=>{if(joyPtr===e.pointerId)releaseAllMan();};
  pad.addEventListener('pointerup',rel);
  pad.addEventListener('pointercancel',rel);
  pad.addEventListener('lostpointercapture',rel);
}
bindPad(); bindJoy(); setTab(1); setInterval(poll,500); setInterval(refreshLogStatus,2000); poll();
</script></body></html>
)rawliteral";

void handleRoot() {
  webServer.send_P(200, "text/html", PAGE_HTML);
}

void handleStatus() {
  char json[512];
  snprintf(json, sizeof(json),
    "{\"run\":%s,\"manual\":%s,\"state\":\"%s\",\"depan\":%.1f,\"kiri\":%.1f,"
    "\"pwmL\":%d,\"pwmR\":%d,\"err\":%.2f,\"out\":%.2f,"
    "\"kp\":%.2f,\"ki\":%.4f,\"kd\":%.2f,\"speed\":%d,"
    "\"balans\":%.2f,\"setpoint\":%.1f,\"bdepan\":%.1f,\"fdalam\":%.2f,\"tbk\":%d,\"uptime\":%lu}",
    robotAktif ? "true" : "false",
    modeManual  ? "true" : "false",
    namaStatePendek(stateNav),
    distDepan, distKiri, (int)pwmKiriAktual, (int)pwmKananAktual,
    errorPID, pidOutput, Kp, Ki, Kd, baseSpeed,
    balansMotor, setpoint, batasDepan, faktorRodaDalam, durasiBelokKiri, millis() / 1000UL);
  webServer.send(200, "application/json", json);
}

void handleSet() {
  if (webServer.hasArg("kp"))     { Kp = max(0.0f, webServer.arg("kp").toFloat()); resetPID(); }
  if (webServer.hasArg("ki"))     { Ki = max(0.0f, webServer.arg("ki").toFloat()); resetPID(); }
  if (webServer.hasArg("kd"))     { Kd = max(0.0f, webServer.arg("kd").toFloat()); resetPID(); }
  if (webServer.hasArg("speed"))  { baseSpeed = constrain(webServer.arg("speed").toInt(), 30, 220); }
  if (webServer.hasArg("balans")) { balansMotor = webServer.arg("balans").toFloat(); hitungTrim(); }
  if (webServer.hasArg("sp"))     { setpoint = constrain(webServer.arg("sp").toFloat(), JARAK_MIN_CM, JARAK_MAX_CM); resetPID(); }
  if (webServer.hasArg("bdepan")) { batasDepan = constrain(webServer.arg("bdepan").toFloat(), 15.0f, 35.0f); }
  if (webServer.hasArg("fdalam")) { faktorRodaDalam = constrain(webServer.arg("fdalam").toFloat(), 0.25f, 0.85f); }
  if (webServer.hasArg("tbk"))    { durasiBelokKiri = constrain(webServer.arg("tbk").toInt(), 200, 2000); }
  webServer.send(200, "text/plain", "OK");
}

void handleCmd() {
  String act = webServer.arg("action");
  if (act == "start")      { robotAktif = true; resetPID(); }
  else if (act == "stop")  { robotAktif = false; stopMotor(); }
  else if (act == "save")  { simpanKeFlash(); }
  else if (act == "reset") { resetDefault(); }
  webServer.send(200, "text/plain", "OK");
}

// ---- Memory Profile Handlers ----
void handleProfile() {
  String act = webServer.arg("action");
  char   sl  = toupper(webServer.arg("slot").charAt(0));
  if (sl != 'A' && sl != 'B' && sl != 'C') sl = 'A';
  if      (act == "save")  simpanProfil(sl);
  else if (act == "load")  muatProfil(sl);
  else if (act == "clear") hapusProfil(sl);
  webServer.send(200, "text/plain", "OK");
}

void handleProfiles() {
  char json[80];
  snprintf(json, sizeof(json),
    "{\"A\":%s,\"B\":%s,\"C\":%s}",
    profilAda('A') ? "true" : "false",
    profilAda('B') ? "true" : "false",
    profilAda('C') ? "true" : "false");
  webServer.send(200, "application/json", json);
}

// ---- Manual Control Handler ----
void handleManual() {
  String act = webServer.arg("action");
  int outer = baseSpeed;
  int inner = max(minPWM, (int)(baseSpeed * faktorRodaDalam));
  if      (act == "start")  { modeManual=true; robotAktif=true; manPWM_L=manPWM_R=0; manArahL=manArahR=true; stopMotor(); setLastMsg("Mode MANUAL aktif"); }
  else if (act == "stop")   { modeManual=false; robotAktif=true; manPWM_L=manPWM_R=0; resetPID(); setLastMsg("Mode AUTO (FSM) aktif"); }
  else if (act == "drive")  {
    int rawL = constrain(webServer.arg("L").toInt(), -maxPWM, maxPWM);
    int rawR = constrain(webServer.arg("R").toInt(), -maxPWM, maxPWM);
    manArahL = rawL >= 0; manArahR = rawR >= 0;
    manPWM_L = abs(rawL); manPWM_R = abs(rawR);
    tManualCmd = millis();
  }
  else if (act == "fwd")    { manPWM_L=manPWM_R=outer; manArahL=manArahR=true;  tManualCmd=millis(); }
  else if (act == "rev")    { manPWM_L=manPWM_R=outer; manArahL=manArahR=false; tManualCmd=millis(); }
  else if (act == "left")   { manPWM_L=inner; manPWM_R=outer; manArahL=manArahR=true; tManualCmd=millis(); }
  else if (act == "right")  { manPWM_L=outer; manPWM_R=inner; manArahL=manArahR=true; tManualCmd=millis(); }
  else if (act == "brake")  { manPWM_L=manPWM_R=0; }
  webServer.send(200, "text/plain", "OK");
}

// ---- Log Handlers ----
void handleLogStart() {
  logFastMode  = webServer.hasArg("fast") && webServer.arg("fast") == "1";
  logAktif     = true;
  tLogTerakhir = millis();
  setLastMsg("Log START (%s)", logFastMode ? "25ms" : "1s");
  webServer.send(200, "text/plain", "OK");
}

void handleLogStop() {
  logAktif = false;
  setLastMsg("Log STOP – %d baris", logCount);
  webServer.send(200, "text/plain", "OK");
}

void handleLogStatus() {
  char json[128];
  snprintf(json, sizeof(json),
    "{\"aktif\":%s,\"baris\":%d,\"max\":%d,\"fast\":%s}",
    logAktif ? "true" : "false",
    logCount, LOG_MAX_BARIS,
    logFastMode ? "true" : "false");
  webServer.send(200, "application/json", json);
}

void handleLogDownload() {
  webServer.setContentLength(CONTENT_LENGTH_UNKNOWN);
  webServer.send(200, "text/csv", "");
  webServer.sendContent(
    "millis,state,distDepan,distKiri,distKanan,pwmL,pwmR,errorPID,pidOut\n");
  uint16_t startIdx = (logCount >= LOG_MAX_BARIS) ? logHead : 0;
  for (uint16_t i = 0; i < logCount; i++) {
    webServer.sendContent(logBarisCsv(logBuf[(startIdx + i) % LOG_MAX_BARIS]));
  }
  webServer.sendContent("");
}

void handleLogClear() {
  logHead = logCount = 0;
  logAktif = false;
  setLastMsg("Log buffer dihapus.");
  webServer.send(200, "text/plain", "OK");
}

void setupWiFi() {
  wifiOk = false;
  WiFi.mode(WIFI_AP_STA);
  WiFi.setHostname(WIFI_HOSTNAME);

  // 1. Nyalakan AP lokal ESP32 (pasti bisa diakses dari HP/Laptop tanpa blokir hotspot)
  WiFi.softAP("WallFollower-ESP32", "12345678");
  Serial.printf("[WIFI-AP] Hotspot: WallFollower-ESP32 (pw: 12345678) -> http://%s\n",
                WiFi.softAPIP().toString().c_str());

  // 2. Tetap coba konek ke hotspot HP (STA)
  WiFi.begin(wifiSsid, wifiPass);
  Serial.printf("[WIFI-STA] Konek ke \"%s\"", wifiSsid);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_TIMEOUT_MS) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    MDNS.begin(WIFI_HOSTNAME);
    Serial.printf("[WIFI-STA] Terhubung! http://%s  atau  http://%s.local\n",
                  WiFi.localIP().toString().c_str(), WIFI_HOSTNAME);
  } else {
    Serial.println(F("[WIFI-STA] Timeout, gunakan AP WallFollower-ESP32 (http://192.168.4.1)."));
  }

  webServer.on("/", handleRoot);
  webServer.on("/status", handleStatus);
  webServer.on("/set", HTTP_POST, handleSet);
  webServer.on("/cmd", HTTP_POST, handleCmd);
  webServer.on("/profile",      HTTP_POST, handleProfile);
  webServer.on("/profiles",     HTTP_GET,  handleProfiles);
  webServer.on("/manual",       HTTP_POST, handleManual);
  webServer.on("/log/start",    HTTP_POST, handleLogStart);
  webServer.on("/log/stop",     HTTP_POST, handleLogStop);
  webServer.on("/log/status",   HTTP_GET,  handleLogStatus);
  webServer.on("/log/download", HTTP_GET,  handleLogDownload);
  webServer.on("/log/clear",    HTTP_POST, handleLogClear);
  webServer.begin();
  wifiOk = true;
}

void tampilkanBantuan() {
  Serial.println(F("\n+==============================================================+"));
  Serial.println(F("|        PANDUAN SERIAL MONITOR - WALL FOLLOWER FSM 6-STATE    |"));
  Serial.println(F("+==============================================================+"));
  Serial.println(F("| 1. LOGIKA NAVIGASI FSM (6-STATE, ADAPTIF SENSOR):            |"));
  Serial.println(F("|    [SUSUR] PID susur dinding kiri (target setpoint cm)       |"));
  Serial.println(F("|    [PELAN] Perlambatan mendekati sudut/dinding depan         |"));
  Serial.println(F("|    [KANAN] Belok kanan kayak mobil (mentok depan)            |"));
  Serial.println(F("|    [LEWAT] Clearance bibir sudut luar sebelum belok kiri     |"));
  Serial.println(F("|    [KIRI ] Belok kiri busur 90 derajat (sudut luar undakan)  |"));
  Serial.println(F("|    [CARI ] Maju lurus/lengkung halus cari dinding kiri       |"));
  Serial.println(F("+--------------------------------------------------------------+"));
  Serial.println(F("| 2. TUNING CEPAT (1 Karakter):                                |"));
  Serial.println(F("|    '1'/'2' : Kp  -/+ 0.1      | '7'/'8' : F.Dalam -/+ 0.05   |"));
  Serial.println(F("|    '3'/'4' : Ki  -/+ 0.001    | 'z'/'x' : Speed   -/+ 5 PWM  |"));
  Serial.println(F("|    '5'/'6' : Kd  -/+ 0.1      | '['/']' : Setpoint -/+ 0.5cm |"));
  Serial.println(F("|    'q'/'e' : Trim Balans Kiri / Kanan (+/- 0.02)             |"));
  Serial.println(F("+--------------------------------------------------------------+"));
  Serial.println(F("| 3. INPUT NILAI (Ketik lalu Enter):                           |"));
  Serial.println(F("|    kp 1.2  | ki 0.001 | kd 0.4 | sp 12.0 | speed 75          |"));
  Serial.println(F("|    fdalam 0.60        | tbk 650 (durasi belok kiri ms)       |"));
  Serial.println(F("+--------------------------------------------------------------+"));
  Serial.println(F("| 4. KONTROL UTAMA:                                            |"));
  Serial.println(F("|    ' ' (Spasi) : START/STOP   | 's' : Cek Sensor Live        |"));
  Serial.println(F("|    'w'         : Fast Refresh | 'm' : Mode Dashboard / Log   |"));
  Serial.println(F("|    'b'         : Detail Info  | 'v' / save : Simpan Flash    |"));
  Serial.println(F("|    'r'         : Reset Default                               |"));
  Serial.println(F("+==============================================================+\n"));
}

void tampilkanSetelan() {
  char sDepan[10], sKiri[10];
  formatJarak(distDepan, sDepan, sizeof(sDepan));
  formatJarak(distKiri,  sKiri,  sizeof(sKiri));
  int pwmDalam = max(minPWM, (int)(baseSpeed * faktorRodaDalam));

  Serial.println(F("\n+--------------------------------------------------------------+"));
  Serial.println(F("|                  STATUS & KONFIGURASI ROBOT                  |"));
  Serial.println(F("+--------------------------------------------------------------+"));
  Serial.printf( "| Status   : %-10s | State : [%s] %-22s|\n",
                 robotAktif ? "RUN" : "STOP", namaStatePendek(stateNav), statusGerak.c_str());
  Serial.printf( "| Sensor   : Depan = %-7s | Kiri = %-7s                |\n", sDepan, sKiri);
  Serial.printf( "| Jarak    : Min = %.1f cm | Max = %.1f cm | Target = %.1f cm  |\n",
                 JARAK_MIN_CM, JARAK_MAX_CM, setpoint);
  Serial.printf( "| Depan    : Batas = %.1f cm | Lepas = %.1f cm                 |\n",
                 batasDepan, batasDepanLepas());
  Serial.printf( "| Motor    : Base = %3d PWM | Belok = %3d / %3d (Faktor %.2f)  |\n",
                 baseSpeed, baseSpeed, pwmDalam, faktorRodaDalam);
  Serial.printf( "| Belok90  : Clearance = %3d ms | Durasi Belok Kiri = %4d ms  |\n",
                 CLEARANCE_MS, durasiBelokKiri);
  Serial.printf( "| PID      : Kp = %5.2f | Ki = %6.4f | Kd = %5.2f            |\n",
                 Kp, Ki, Kd);
  Serial.printf( "| Balans   : %+5.2f (Trim L: %.2f | Trim R: %.2f)               |\n",
                 balansMotor, trimKiri, trimKanan);
  Serial.println(F("+--------------------------------------------------------------+\n"));
}

void prosesPerintahString(String cmd) {
  if (cmd == " ") {
    // Jangan trim spasi tunggal karena dipakai untuk START/STOP
  } else {
    cmd.trim();
  }
  if (cmd.length() == 0) return;

  String lower = cmd;
  lower.toLowerCase();

  if (lower.startsWith("kp")) {
    int idx = lower.indexOf('=');
    if (idx == -1) idx = lower.indexOf(' ');
    if (idx != -1) {
      Kp = max(0.0f, lower.substring(idx + 1).toFloat());
      resetPID();
      setLastMsg("Kp = %.2f", Kp);
    }
  } else if (lower.startsWith("ki")) {
    int idx = lower.indexOf('=');
    if (idx == -1) idx = lower.indexOf(' ');
    if (idx != -1) {
      Ki = max(0.0f, lower.substring(idx + 1).toFloat());
      resetPID();
      setLastMsg("Ki = %.4f", Ki);
    }
  } else if (lower.startsWith("kd")) {
    int idx = lower.indexOf('=');
    if (idx == -1) idx = lower.indexOf(' ');
    if (idx != -1) {
      Kd = max(0.0f, lower.substring(idx + 1).toFloat());
      resetPID();
      setLastMsg("Kd = %.2f", Kd);
    }
  } else if (lower.startsWith("sp") || lower.startsWith("setpoint")) {
    int idx = lower.indexOf('=');
    if (idx == -1) idx = lower.indexOf(' ');
    if (idx != -1) {
      setpoint = constrain(lower.substring(idx + 1).toFloat(), JARAK_MIN_CM, JARAK_MAX_CM);
      resetPID();
      setLastMsg("Target Jarak Samping = %.1f cm", setpoint);
    }
  } else if (lower.startsWith("fdalam") || lower.startsWith("faktor")) {
    int idx = lower.indexOf('=');
    if (idx == -1) idx = lower.indexOf(' ');
    if (idx != -1) {
      faktorRodaDalam = constrain(lower.substring(idx + 1).toFloat(), 0.25f, 0.85f);
      setLastMsg("Rasio Roda Dalam = %.2f", faktorRodaDalam);
    }
  } else if (lower.startsWith("tbk") || lower.startsWith("durasi")) {
    int idx = lower.indexOf('=');
    if (idx == -1) idx = lower.indexOf(' ');
    if (idx != -1) {
      durasiBelokKiri = constrain(lower.substring(idx + 1).toInt(), 200, 2000);
      setLastMsg("Durasi Belok Kiri = %d ms", durasiBelokKiri);
    }
  } else if (lower.startsWith("speed")) {
    int idx = lower.indexOf('=');
    if (idx == -1) idx = lower.indexOf(' ');
    if (idx != -1) {
      baseSpeed = constrain(lower.substring(idx + 1).toInt(), 30, 220);
      setLastMsg("Base Speed = %d PWM", baseSpeed);
    }
  } else if (lower.startsWith("ssid ")) {
    String val = cmd.substring(5);
    val.trim();
    if (val.length() > 0) {
      strlcpy(wifiSsid, val.c_str(), sizeof(wifiSsid));
      setLastMsg("SSID diset ke '%s'. Ketik 'wifi' atau 'save' lalu reset.", wifiSsid);
    }
  } else if (lower.startsWith("pass ")) {
    String val = cmd.substring(5);
    val.trim();
    strlcpy(wifiPass, val.c_str(), sizeof(wifiPass));
    setLastMsg("Password WiFi diupdate. Ketik 'wifi' untuk reconnect.");
  } else if (lower == "wifi") {
    if (wifiOk) {
      Serial.printf(">> [WIFI] Terhubung ke \"%s\" | IP: %s | http://%s.local\n",
                    wifiSsid, WiFi.localIP().toString().c_str(), WIFI_HOSTNAME);
    } else {
      setupWiFi();
    }
  } else if (lower == "save") {
    simpanKeFlash();
  } else if (lower == "help" || lower == "?") {
    tampilkanBantuan();
  } else if (cmd.length() == 1) {
    char c = cmd.charAt(0);
    switch (c) {
      case ' ':
        robotAktif = !robotAktif;
        if (!robotAktif) stopMotor();
        else resetPID();
        setLastMsg("Robot: %s", robotAktif ? "BERJALAN (RUN)" : "BERHENTI (STOP)");
        break;
      case '1':
        Kp = max(0.0f, Kp - 0.10f);
        resetPID();
        setLastMsg("Kp = %.2f", Kp);
        break;
      case '2':
        Kp += 0.10f;
        resetPID();
        setLastMsg("Kp = %.2f", Kp);
        break;
      case '3':
        Ki = max(0.0f, Ki - 0.001f);
        resetPID();
        setLastMsg("Ki = %.4f", Ki);
        break;
      case '4':
        Ki += 0.001f;
        resetPID();
        setLastMsg("Ki = %.4f", Ki);
        break;
      case '5':
        Kd = max(0.0f, Kd - 0.10f);
        resetPID();
        setLastMsg("Kd = %.2f", Kd);
        break;
      case '6':
        Kd += 0.10f;
        resetPID();
        setLastMsg("Kd = %.2f", Kd);
        break;
      case '7':
        faktorRodaDalam = max(0.30f, faktorRodaDalam - 0.05f);
        setLastMsg("Rasio Roda Dalam = %.2f", faktorRodaDalam);
        break;
      case '8':
        faktorRodaDalam = min(0.85f, faktorRodaDalam + 0.05f);
        setLastMsg("Rasio Roda Dalam = %.2f", faktorRodaDalam);
        break;
      case 'z': case 'Z':
        baseSpeed = constrain(baseSpeed - 5, 30, 220);
        setLastMsg("Base Speed = %d PWM", baseSpeed);
        break;
      case 'x': case 'X':
        baseSpeed = constrain(baseSpeed + 5, 30, 220);
        setLastMsg("Base Speed = %d PWM", baseSpeed);
        break;
      case '[':
        setpoint = max(JARAK_MIN_CM, setpoint - 0.5f);
        resetPID();
        setLastMsg("Target Samping = %.1f cm", setpoint);
        break;
      case ']':
        setpoint = min(JARAK_MAX_CM, setpoint + 0.5f);
        resetPID();
        setLastMsg("Target Samping = %.1f cm", setpoint);
        break;
      case 'q': case 'Q':
        balansMotor += 0.02f;
        hitungTrim();
        setLastMsg("Balans (+Kiri) = %+.2f", balansMotor);
        break;
      case 'e': case 'E':
        balansMotor -= 0.02f;
        hitungTrim();
        setLastMsg("Balans (+Kanan) = %+.2f", balansMotor);
        break;
      case 's': case 'S':
        updateSemuaSensorManual();
        setLastMsg("SENSOR | D:%.1f | L:%.1f | R:%.1f cm", distDepan, distKiri, distKanan);
        break;
      case 'w': case 'W':
        debugTelemetri = !debugTelemetri;
        setLastMsg("Telemetri PID Cepat: %s", debugTelemetri ? "ON" : "OFF");
        break;
      case 'b': case 'B':
        tampilkanSetelan();
        break;
      case 'v': case 'V':
        simpanKeFlash();
        break;
      case 'r': case 'R':
        resetDefault();
        break;
      default:
        setLastMsg("Perintah tidak dikenal: '%c' (ketik '?')", c);
        break;
    }
  }
}

void cekSerial() {
  if (Serial.available()) {
    String input = Serial.readString();
    // Hapus hanya newline/CR di akhir agar spasi tunggal (' ') tetap terbaca untuk START/STOP
    while (input.endsWith("\r") || input.endsWith("\n")) {
      input.remove(input.length() - 1);
    }
    if (input.length() == 0) return;

    Serial.print(F(">> Input: '"));
    Serial.print(input);
    Serial.println(F("'"));

    prosesPerintahString(input);
  }
}

// ============================================================================
//                                   SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50); // Timeout 50ms agar responsif dengan/tanpa Enter
  
  // Berikan jeda 1.5 detik agar Serial Monitor di PC sempat membuka port setelah upload
  delay(1500);

  // Inisialisasi Pin Motor
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(ENA, OUTPUT); pinMode(ENB, OUTPUT);

  // Inisialisasi Pin Sensor Ultrasonik
  pinMode(TRIG_DEPAN, OUTPUT); pinMode(ECHO_DEPAN, INPUT);
  pinMode(TRIG_KIRI,  OUTPUT); pinMode(ECHO_KIRI,  INPUT);
  pinMode(TRIG_KANAN, OUTPUT); pinMode(ECHO_KANAN, INPUT);

  digitalWrite(TRIG_DEPAN, LOW);
  digitalWrite(TRIG_KIRI,  LOW);
  digitalWrite(TRIG_KANAN, LOW);

  // Inisialisasi Flash Storage & Muat Konfigurasi (v9: FSM 4-State + Balans 0.05)
  prefs.begin("wall_t_v9", false);
  muatDariFlash();

  // Inisialisasi PWM Motor
  setupPWM();
  stopMotor();

  Serial.println(F("\n=== WALL FOLLOWER ESP32 (FSM 6-STATE, ADAPTIF) ==="));
  setupWiFi();
  tampilkanSetelan();
  Serial.println(F("Ketik 'help' untuk perintah, atau 'ssid <nama>' & 'pass <pw>' lalu 'wifi'.\n"));

  resetPID();
}

// ============================================================================
//                                LOOP UTAMA
// ============================================================================
void loop() {
  // 1. Cek Komunikasi Serial Monitor & Web Client
  cekSerial();
  if (wifiOk) webServer.handleClient();

  unsigned long now = millis();

  // 2. Siklus Eksekusi Kendali Navigasi Cepat (25 ms / 40 Hz)
  if (now - tPIDTerakhir >= PID_SAMPLE_TIME_MS) {
    float dt = (float)(now - tPIDTerakhir) / 1000.0f;
    tPIDTerakhir = now;

    // Baca sensor ultrasonik (Hanya Sensor Depan & Sensor Kiri)
    updateSensorNavigasi();

    if (modeManual && robotAktif) {
      // Deadman watchdog: auto-rem jika sinyal tahan tombol terputus > 1.2 detik
      if ((manPWM_L > 0 || manPWM_R > 0) && (now - tManualCmd > MANUAL_DEADMAN_MS)) {
        manPWM_L = 0;
        manPWM_R = 0;
      }
      if (manPWM_L == 0 && manPWM_R == 0) {
        manKickTicks = 0;
        stopMotor();
      } else {
        // Trigger synchronized kickstart 50ms saat mulai dari posisi berhenti
        if (pwmKiriAktual < 5.0f && pwmKananAktual < 5.0f && manKickTicks == 0) {
          manKickTicks = 2;
        }
        arahMotorKiri(manArahL);
        arahMotorKanan(manArahR);
        float targetL = (float)manPWM_L * trimKiri;
        float targetR = (float)manPWM_R * trimKanan;
        if (manKickTicks > 0) {
          manKickTicks--;
          int maxReq = max(manPWM_L, manPWM_R);
          if (maxReq < MANUAL_KICK_PWM) {
            float scale = (float)MANUAL_KICK_PWM / (float)maxReq;
            targetL = min((float)maxPWM, targetL * scale);
            targetR = min((float)maxPWM, targetR * scale);
          }
          pwmKiriAktual  = targetL;
          pwmKananAktual = targetR;
        } else {
          // Slew-rate smoothing agar tidak terjadi lonjakan arus mendadak
          const float manStep = 20.0f;
          if (targetL > pwmKiriAktual)       pwmKiriAktual  = min(targetL, pwmKiriAktual + manStep);
          else if (targetL < pwmKiriAktual)  pwmKiriAktual  = max(targetL, pwmKiriAktual - manStep);
          if (targetR > pwmKananAktual)      pwmKananAktual = min(targetR, pwmKananAktual + manStep);
          else if (targetR < pwmKananAktual) pwmKananAktual = max(targetR, pwmKananAktual - manStep);
        }
        writePWMKiri((int)pwmKiriAktual);
        writePWMKanan((int)pwmKananAktual);
      }
    } else if (robotAktif) {
      // Navigasi FSM Histeresis: Belok Melengkung Kayak Mobil & Susur Dinding PID
      navigasiArenaT(dt, now);
    } else {
      stopMotor();
    }

    // ---- Sensor Log — catat baris jika log aktif ----
    {
      unsigned long logInterval = logFastMode ? (unsigned long)LOG_FAST_INTERVAL_MS
                                              : (unsigned long)LOG_SLOW_INTERVAL_MS;
      if (logAktif && (now - tLogTerakhir >= logInterval)) {
        tLogTerakhir = now;
        logTambahBaris();
      }
    }

    // 3. Log Minimalis 1 baris per detik
    static unsigned long tLaporan = 0;
    if (now - tLaporan >= 1000) {
      tLaporan = now;
      char sDepan[10], sKiri[10];
      formatJarak(distDepan, sDepan, sizeof(sDepan));
      formatJarak(distKiri,  sKiri,  sizeof(sKiri));
      Serial.printf("[%s][%s] D:%s L:%s | PWM:%3d/%3d | Err:%+5.1f Out:%+5.1f\n",
                    robotAktif ? "RUN " : "STOP",
                    namaStatePendek(stateNav),
                    sDepan,
                    sKiri,
                    (int)pwmKiriAktual,
                    (int)pwmKananAktual,
                    errorPID,
                    pidOutput);
    }

    // 4. Telemetri Real-Time PID Lebih Cepat (jika mode 'w' diaktifkan)
    static unsigned long tTelemetri = 0;
    if (debugTelemetri && (now - tTelemetri >= 150)) {
      tTelemetri = now;
      Serial.printf("[PID] Err:%+5.2f P:%+5.2f I:%+5.2f D:%+5.2f Out:%+5.2f\n",
                    errorPID, pTerm, iTerm, dTerm, pidOutput);
    }
  }
}
