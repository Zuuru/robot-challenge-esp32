#include "robot_state.h"
#include <stdarg.h>

// ---------- Default Kalibrasi Arena (Profil A) ----------
int  calW[3] = {789, 809, 746};    // Putih arena aktual
int  calB[3] = {3236, 3093, 2959}; // Hitam arena aktual
bool calOK   = true;

// ---------- Variabel Stabilitas Line Follower 7-Zona ----------
float POWER_GARIS      = POWER_DEFAULT;
float BALANS           = BALANS_DEFAULT;
float TRIM_KIRI        = 0.95f;
float TRIM_KANAN       = 1.00f;
float MIN_KANAN_FAKTOR = 1.00f;

float Kp               = KP_DEFAULT;
float Kd               = KD_DEFAULT;
float ERR_FILTER       = EF_DEFAULT;
float D_FILTER         = DF_DEFAULT;
float BENTUK           = BT_DEFAULT;
float MIX_LUAR         = MIX_DEFAULT;
float KT               = KT_DEFAULT;
bool  MODE_TENGAH      = true;
bool  LURUS_RATA       = true;

float LUAR_TIKUN       = LT_DEFAULT;
float DALAM_TIKUN      = DT_DEFAULT;
int   REM_MS           = RM_DEFAULT;

float POWER_CARI       = 0.22f;
int   HILANG_MAKS_MS   = 1200;
float POWER_MANUVER    = 0.28f;
float MS_DER_KANAN     = 4.44f;
float MS_DER_KIRI      = 6.50f;
int   ARAH_BALIK       = 1;

// ---------- Variabel Wall Follower PID ----------
int   wallSpeed        = WALL_SPEED_DEF;
float KpWall           = KP_WALL_DEF;
float KiWall           = KI_WALL_DEF;
float KdWall           = KD_WALL_DEF;
float setpointWall     = SETPOINT_WALL_DEF;
float batasDepanWall   = BATAS_DEPAN_WALL_DEF;
float faktorDalamWall  = FAKTOR_DALAM_WALL_DEF;
int   durasiBelokWall  = DURASI_BELOK_WALL_DEF;
int8_t arahHindar      = -1;
int   avoidOutMs       = AVOID_OUT_MS_DEF;
int   avoidPassMs      = AVOID_PASS_MS_DEF;
float wallSudut1       = WALL_SUDUT1_DEF;
float wallSudut2       = WALL_SUDUT2_DEF;
float wallSudut3       = WALL_SUDUT3_DEF;

// ---------- Variabel Misi Challenge ----------
int   pushKotakMs       = PUSH_KOTAK_MS_DEF;
int   mundurGanjilMs    = MUNDUR_GANJIL_MS_DEF;
bool  belokCabangGanjil = true;
bool  stopDiFinish      = true;

// ---------- State Runtime ----------
StateMisi     stateMisi      = ST_IKUTI_GARIS;
ZonaGaris     zonaGaris      = ZONA_TENGAH_B;
float         posGarisCm     = 0.0f;
unsigned long tStateMulai    = 0;
const char*   subStatusGaris = "Z0-TG";
const char*   statusLabelUI  = "TENGAH (0.0cm)";

int   rawADC[3]   = {0, 0, 0};
float mentah[3]   = {0, 0, 0};
float gelapVal[3] = {0, 0, 0};
float tengahMaks  = TMAKS_AWAL;
int   tandaGeser  = 0;
float errF = 0, lastErr = 0, dFilt = 0, keluaran = 0, targetSetir = 0;
bool  pdBaru = true;
bool  sisiKiri = false, sisiKanan = false;
int   arahTikung   = 0;
int   arahTerakhir = 0;
unsigned long tPD = 0, putihSejak = 0, hitamPenuhSejak = 0, tepiSejak = 0;
unsigned long remSampai = 0, tTikunMulai = 0;
int   lastPwmL = 0, lastPwmR = 0;

int calMinTmp[3] = {4095, 4095, 4095};
int calMaxTmp[3] = {0, 0, 0};

float distDepan = 999.0f, distKiri = 999.0f, rawDistDepan = 999.0f;
float lastValidDepan = 50.0f, lastValidKiri = SETPOINT_WALL_DEF;
unsigned long tUS = 0, tWallLoop = 0;
int   hitDepan = 0;
float errorWall = 0, prevErrWall = 0, pWall = 0, iWall = 0, dWall = 0, pidWallOut = 0;
bool  wallPidFirst = true;
float pwmWallL = 0.0f, pwmWallR = 0.0f;

int           hitCount           = 0;
int           obstaclePassCount  = 0;
unsigned long tKebalCrossbar     = 0;
unsigned long tKebalHindar       = 0;
unsigned long tSelesaiAvoid      = 0;
unsigned long tAvoidTotalMulai   = 0;
unsigned long finishPutihSejak   = 0;
unsigned long modePelanSampai    = 0;
bool          avoidLineLeft      = false;
uint8_t       avoidCorners       = 0;
uint8_t       cntWallCorner      = 0;
uint8_t       cntWallAda         = 0;
bool          cabangGanjilKetemu = false;
unsigned long tCabangKetemu      = 0;

char wifiSsid[64]   = WIFI_SSID_DEF;
char wifiPass[64]   = WIFI_PASS_DEF;
bool wifiOk         = false;
bool robotAktif     = false; // Mulai dalam kondisi STOP agar hemat baterai saat taruh di garis Start
bool modeManual     = false;
bool debugOn        = false;
unsigned long tDbg  = 0;
uint32_t configRev  = 1;
char lastLogMsg[96] = "Siap (STOP)! Hybrid v44 aktif. Klik START untuk jalan.";

int  manPWM_L = 0, manPWM_R = 0;
unsigned long tManualCmd = 0;

void setLastMsg(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(lastLogMsg, sizeof(lastLogMsg), fmt, args);
  va_end(args);
  for (size_t i = 0; lastLogMsg[i] != '\0'; i++) {
    if (lastLogMsg[i] == '"') lastLogMsg[i] = '\'';
  }
  Serial.print(F(">> "));
  Serial.println(lastLogMsg);
}

void bumpConfigRev() {
  configRev++;
}
