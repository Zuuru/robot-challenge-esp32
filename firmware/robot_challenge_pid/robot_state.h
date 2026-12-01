#ifndef ROBOT_STATE_H
#define ROBOT_STATE_H

#include <Arduino.h>
#include "config.h"

// ============================================================================
//                     ENUMERASI STATE MISI & ZONA GARIS 7-ZONA
// ============================================================================
enum StateMisi {
  ST_IKUTI_GARIS        = 0,  // Observer 7-Zona + Counter-Steer PD + Early Brake
  ST_CARI_GARIS         = 1,  // Pemulihan garis hilang darurat + rem aktif
  ST_PUSH_KOTAK         = 2,  // Dorong kotak masuk ke kotak target
  ST_GANJIL_MUNDUR      = 3,  // Hitungan Ganjil: Mundur lurus dari palang hitam
  ST_GANJIL_CABANG_KIRI = 4,  // Hitungan Ganjil: Belok kiri masuk cabang rute biru + rem
  ST_GENAP_MUNDUR_AMAN   = 5,  // Hitungan Genap: Mundur sedikit lepas dari kotak ke-2
  ST_GENAP_PUTAR_180     = 6,  // Hitungan Genap: Putar balik 180 derajat + rem
  ST_AVOID_TURN_OUT      = 7,  // Obstacle 30cm: Belok keluar arena (Kiri/Kanan)
  ST_AVOID_OUT_STRAIGHT  = 8,  // Obstacle 30cm: Maju keluar menjauhi kotak
  ST_AVOID_TURN_PARALLEL = 9,  // Obstacle 30cm: Belok sejajar sisi kotak 30cm
  ST_AVOID_PASS_PARALLEL = 10, // Obstacle 30cm: Maju sejajar lewati kotak 30cm
  ST_AVOID_RETURN_DIAG   = 11, // Obstacle 30cm: Serong kembali mencari garis hitam
  ST_AVOID_REJOIN_LINE   = 12, // Obstacle 30cm: Luruskan bodi ke garis hitam + rem
  ST_FINISH_STOP         = 13, // Berhenti tepat di titik Finish
  ST_TES_LURUS           = 14, // Tes jalan lurus 2 detik untuk setel BALANS
  ST_KALIBRASI           = 15  // Kalibrasi non-blocking 6 detik
};

enum ZonaGaris : int8_t {
  ZONA_LEPAS_KIRI  = -3, // Di luar sisi kiri sensor A (tikungan tajam kiri)
  ZONA_SENSOR_A    = -2, // Di atas sensor Kiri A (-2.90 cm)
  ZONA_CELAH_AB    = -1, // Di celah buta antara A dan B (-1.45 cm)
  ZONA_TENGAH_B    =  0, // Di atas sensor Tengah B (0.00 cm)
  ZONA_CELAH_BC    = +1, // Di celah buta antara B dan C (+1.40 cm)
  ZONA_SENSOR_C    = +2, // Di atas sensor Kanan C (+2.80 cm)
  ZONA_LEPAS_KANAN = +3  // Di luar sisi kanan sensor C (tikungan tajam kanan)
};

// ---------- Parameter Terkonfigurasi & Kalibrasi ----------
extern int   calW[3];
extern int   calB[3];
extern bool  calOK;

extern float POWER_GARIS;
extern float BALANS;
extern float TRIM_KIRI;
extern float TRIM_KANAN;
extern float MIN_KANAN_FAKTOR;

extern float Kp;
extern float Kd;
extern float ERR_FILTER;
extern float D_FILTER;
extern float BENTUK;
extern float MIX_LUAR;
extern float KT;
extern bool  MODE_TENGAH;
extern bool  LURUS_RATA;

extern float LUAR_TIKUN;
extern float DALAM_TIKUN;
extern int   REM_MS;

extern float POWER_CARI;
extern int   HILANG_MAKS_MS;
extern float POWER_MANUVER;
extern float MS_DER_KANAN;
extern float MS_DER_KIRI;
extern int   ARAH_BALIK;

extern int   wallSpeed;
extern float KpWall;
extern float KiWall;
extern float KdWall;
extern float setpointWall;
extern float batasDepanWall;
extern float faktorDalamWall;
extern int   durasiBelokWall;
extern int8_t arahHindar;
extern int   avoidOutMs;
extern int   avoidPassMs;

extern int   pushKotakMs;
extern int   mundurGanjilMs;
extern bool  belokCabangGanjil;
extern bool  stopDiFinish;

// ---------- State Runtime & Telemetri ----------
extern StateMisi     stateMisi;
extern ZonaGaris     zonaGaris;
extern float         posGarisCm;
extern unsigned long tStateMulai;
extern const char*   subStatusGaris;
extern const char*   statusLabelUI;

extern int   rawADC[3];
extern float mentah[3];
extern float gelapVal[3];
extern float tengahMaks;
extern int   tandaGeser;
extern float errF, lastErr, dFilt, keluaran, targetSetir;
extern bool  pdBaru;
extern bool  sisiKiri, sisiKanan;
extern int   arahTikung;
extern int   arahTerakhir;
extern unsigned long tPD, putihSejak, hitamPenuhSejak, tepiSejak;
extern unsigned long remSampai, tTikunMulai;
extern int   lastPwmL, lastPwmR;

extern int calMinTmp[3];
extern int calMaxTmp[3];

extern float distDepan, distKiri;
extern float lastValidDepan, lastValidKiri;
extern unsigned long tUS, tWallLoop;
extern int   hitDepan;
extern float errorWall, prevErrWall, pWall, iWall, dWall, pidWallOut;
extern bool  wallPidFirst;
extern float pwmWallL, pwmWallR;

extern int           hitCount;
extern int           obstaclePassCount;
extern unsigned long tKebalCrossbar;
extern unsigned long tKebalHindar;
extern unsigned long tSelesaiAvoid;
extern unsigned long tAvoidTotalMulai;
extern unsigned long finishPutihSejak;
extern bool          avoidLineLeft;
extern uint8_t       avoidCorners;
extern uint8_t       cntWallCorner;
extern uint8_t       cntWallAda;
extern bool          cabangGanjilKetemu;
extern unsigned long tCabangKetemu;

extern char wifiSsid[64];
extern char wifiPass[64];
extern bool wifiOk;
extern bool robotAktif;
extern bool modeManual;
extern bool debugOn;
extern unsigned long tDbg;
extern uint32_t configRev;
extern char lastLogMsg[96];

extern int  manPWM_L, manPWM_R;
extern unsigned long tManualCmd;

void setLastMsg(const char* fmt, ...);
void bumpConfigRev();

#endif
