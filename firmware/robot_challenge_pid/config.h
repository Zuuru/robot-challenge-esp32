#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ============================================================================
//              KONFIGURASI PIN & KONSTANTA DEFAULT SISTEM (ESP32)
// ============================================================================

// ---------- Pin Motor L298N ----------
#define ENA 14      // PWM Motor Roda KANAN
#define IN1 27
#define IN2 26
#define ENB 13      // PWM Motor Roda KIRI
#define IN3 25
#define IN4 33

// ---------- Pin Sensor Garis Analog AO (Identik line_follower_v41.ino) ----------
#define LINE_KIRI_A0    32
#define LINE_TENGAH_A0  34
#define LINE_KANAN_A0   35

// ---------- Pin 2x Sensor Ultrasonik HC-SR04 (Depan & Kiri) ----------
#define TRIG_DEPAN 5
#define ECHO_DEPAN 18
#define TRIG_KIRI  19
#define ECHO_KIRI  21

#define BALIK_ARAH_GARIS 0
#define PWM_FREQ         1000
#define PWM_RES          8

// ---------- Geometri Fisik Array 3 Sensor (a __1.6cm__ b __1.5cm__ c = 7.0 cm) ----------
// Lebar garis hitam = 2.0 cm | Overhang sensor di depan poros roda = ~4-9 cm
#define POS_SENS_A_CM    (-2.90f)  // Titik tengah mata optik sensor Kiri (a)
#define POS_SENS_B_CM    ( 0.00f)  // Titik tengah mata optik sensor Tengah (b)
#define POS_SENS_C_CM    (+2.80f)  // Titik tengah mata optik sensor Kanan (c)
#define POS_GAP_AB_CM    (-1.45f)  // Titik tengah celah buta a__b (1.6 cm)
#define POS_GAP_BC_CM    (+1.40f)  // Titik tengah celah buta b__c (1.5 cm)
#define POS_OUT_L_CM     (-3.85f)  // Di luar tepi kiri sensor a (tikungan tajam)
#define POS_OUT_R_CM     (+3.75f)  // Di luar tepi kanan sensor c (tikungan tajam)
#define SKALA_NORM_CM    ( 3.00f)  // Normalisasi posCm -> error [-1.3 .. +1.3]

// ---------- Parameter Mesin Line Follower 7-Zona + Counter-Steer PD (Hybrid v44) ----------
#define SPEED_MAJU       255
#define POWER_DEFAULT    0.36f
#define PWM_MIN_GERAK    58        // Anti-stall lembut saat baterai lemah
#define PWM_KICK_START   92        // Pulsa pemecah gesekan statis awal (hanya dari diam)
#define KICK_START_MS    20
#define REV_DEADTIME_MS  10        // Jeda aman H-Bridge sebelum membalik polaritas motor
#define BALANS_DEFAULT   0.05f

#define KP_DEFAULT       0.55f     // Proporsional lembut untuk bentang lebar 7 cm
#define KD_DEFAULT       0.75f     // Counter-steer seimbang pelurus sudut bodi saat masuk tengah
#define EF_DEFAULT       0.55f     // Filter penghalus posisi zona
#define DF_DEFAULT       0.45f     // Filter penghalus komponen derivatif
#define BT_DEFAULT       0.55f     // Linearitas kurva kemudi
#define MIX_DEFAULT      0.65f     // Akselerasi kuadratik roda luar

#define PD_MS            10
#define OUT_MAKS         1.30f
#define OUT_NAIK         0.18f     // Setir naik halus (anti menyentak)
#define OUT_TURUN        0.85f     // Setir kembali cepat & izinkan counter-steer instan
#define LURUS_MIN        0.04f
#define SLOW_TIKUNG      0.18f
#define SKALA_MIN        0.72f
#define MUNDUR_DALAM     2.8f

// Poros Tengah & Kunci Lurus Rata
#define KT_DEFAULT       0.45f
#define EPS_SISI         0.025f
#define TURUN_MIN        0.08f
#define TMAKS_AWAL       0.80f
#define TMAKS_BAWAH      0.40f
#define TMAKS_DECAY      0.0002f

// Mode Tikung Tajam (Zona +-3) & Early Lead-Sensor Brake
#define LT_DEFAULT       0.85f
#define DT_DEFAULT       0.00f
#define RM_DEFAULT       80        // Durasi rem penuh (ms); Early brake otomatis 65%-nya
#define REM_TENGAH       0.18f
#define TIKUN_MAKS_MS    1500

// Pencarian Jalur Terakhir Hemat Baterai (Pulse-and-Coast tanpa Auto-Stop)
#define PWM_CARI_PULSE   88        // Torsi denyut di atas gesekan baterai lemah
#define CARI_ON_MS       85        // Denyut aktif motor (ms)
#define CARI_OFF_DEKAT   115       // Meluncur bebas arus 0 PWM tahap awal (~42% duty)
#define CARI_OFF_HEMAT   165       // Meluncur bebas arus 0 PWM tahap lanjut (~34% duty)

// Ambang Deteksi Gelap (Deadband 14% untuk menangkap tepi analog garis 2 cm lebih dini)
#define SUM_ADA          0.12f
#define GELAP_PENUH      0.58f
#define DEADBAND         0.14f
#define SISI_ON          0.12f
#define SISI_OFF         0.07f
#define TENGAH_ADA       0.14f

#define SEMUA_HITAM_MS   55
#define KALIB_MS         6000
#define TES_LURUS_MS     2000

// Putar 180 & Manuver
#define HENTI_BALIK_MS    300
#define BALIK_MIN_FRAKSI  0.70f
#define BALIK_MAKS_FRAKSI 1.60f
#define KEBAL_BALIK_MS    1100

// ---------- Parameter Wall Follower PID (Obstacle Merah 30x30cm - Default Profil A) ----------
#define WALL_SPEED_DEF        78
#define KP_WALL_DEF           1.20f
#define KI_WALL_DEF           0.001f
#define KD_WALL_DEF           0.40f
#define SETPOINT_WALL_DEF     15.0f
#define BATAS_DEPAN_WALL_DEF  20.0f
#define FAKTOR_DALAM_WALL_DEF 0.72f
#define CLEARANCE_WALL_MS     95
#define DURASI_BELOK_WALL_DEF 680
#define AVOID_OUT_MS_DEF      680
#define AVOID_PASS_MS_DEF     1350
#define WALL_SUDUT1_DEF       90.0f
#define WALL_SUDUT2_DEF       90.0f
#define WALL_SUDUT3_DEF       90.0f
#define WALL_LOOP_MS          25

#define US_MS                 35
#define US_TIMEOUT_DEPAN      3500UL
#define US_TIMEOUT_WALL       4500UL

// ---------- Parameter Misi Tanda Khusus (Garis Hitam Tidur -> Maju x, Mundur y, Cari Pelan) ----------
#define PUSH_KOTAK_MS_DEF     120
#define MUNDUR_GANJIL_MS_DEF  620
#define POWER_PELAN_DEF       0.24f
#define CARI_PELAN_MS_DEF     2800
#define MUNDUR_AMAN_180_MS    250

// ---------- WiFi & Keamanan Manual ----------
#define WIFI_SSID_DEF         "KucingGanas"
#define WIFI_PASS_DEF         "kucing22"
#define WIFI_AP_SSID          "RobotChallenge-ESP32"
#define WIFI_AP_PASS          "12345678"
#define WIFI_AP_CHANNEL       6
#define WIFI_HOSTNAME         "robot"
#define WIFI_TIMEOUT_MS       3000
#define MANUAL_DEADMAN_MS     1200

// ---------- Namespace NVS Flash ----------
#define NVS_MAIN_NS           "rob_chal_v5"
#define NVS_PROF_A            "rc_prof_a"
#define NVS_PROF_B            "rc_prof_b"
#define NVS_PROF_C            "rc_prof_c"

#endif
