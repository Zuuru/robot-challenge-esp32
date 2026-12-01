#include "storage_nvs.h"
#include <Preferences.h>
#include "config.h"
#include "robot_state.h"
#include "motor_driver.h"
#include "mission_fsm.h"

static Preferences prefs;

static const char* profNS(char slot) {
  if (slot == 'B' || slot == 'b') return NVS_PROF_B;
  if (slot == 'C' || slot == 'c') return NVS_PROF_C;
  return NVS_PROF_A;
}

void initStorageNVS() {
  prefs.begin(NVS_MAIN_NS, false);
  muatSemuaDariFlash();
}

void simpanKalibrasiNVS() {
  prefs.putBool("calOK", calOK);
  prefs.putInt("w0", calW[0]); prefs.putInt("w1", calW[1]); prefs.putInt("w2", calW[2]);
  prefs.putInt("b0", calB[0]); prefs.putInt("b1", calB[1]); prefs.putInt("b2", calB[2]);
}

void simpanSemuaKeFlash() {
  prefs.putBool("init", true);
  simpanKalibrasiNVS();

  prefs.putFloat("pw", POWER_GARIS);
  prefs.putFloat("bal", BALANS);
  prefs.putFloat("mkf", MIN_KANAN_FAKTOR);
  prefs.putFloat("kp", Kp);
  prefs.putFloat("kd", Kd);
  prefs.putFloat("kt", KT);
  prefs.putBool("mt", MODE_TENGAH);
  prefs.putBool("lr", LURUS_RATA);
  prefs.putFloat("lu", LUAR_TIKUN);
  prefs.putFloat("dl", DALAM_TIKUN);
  prefs.putInt("rm", REM_MS);
  prefs.putFloat("pc", POWER_CARI);
  prefs.putFloat("mdk", MS_DER_KANAN);

  prefs.putInt("wspd", wallSpeed);
  prefs.putFloat("kpw", KpWall);
  prefs.putFloat("kdw", KdWall);
  prefs.putFloat("spw", setpointWall);
  prefs.putFloat("bdp", batasDepanWall);
  prefs.putInt("tbw", durasiBelokWall);

  prefs.putInt("tpush", pushKotakMs);
  prefs.putInt("tmund", mundurGanjilMs);
  prefs.putBool("bcab", belokCabangGanjil);
  prefs.putBool("sfin", stopDiFinish);

  prefs.putString("ssid", wifiSsid);
  prefs.putString("pass", wifiPass);
  setLastMsg("Setelan & kalibrasi tersimpan permanen ke Flash!");
}

void muatSemuaDariFlash() {
  // Saat pertama kali booting ke rob_chal_v4:
  // 1) Impor kalibrasi arena & kredensial WiFi dari rob_chal_v3 (jika ada)
  // 2) Prioritaskan isi slot Profil A (rc_prof_a) jika sudah pernah dituning user!
  if (!prefs.isKey("init")) {
    Preferences v3;
    if (v3.begin("rob_chal_v3", true) && v3.isKey("init")) {
      calOK             = v3.getBool("calOK", true);
      calW[0]           = v3.getInt("w0", calW[0]); calW[1] = v3.getInt("w1", calW[1]); calW[2] = v3.getInt("w2", calW[2]);
      calB[0]           = v3.getInt("b0", calB[0]); calB[1] = v3.getInt("b1", calB[1]); calB[2] = v3.getInt("b2", calB[2]);
      POWER_GARIS       = v3.getFloat("pw", POWER_DEFAULT);
      BALANS            = v3.getFloat("bal", BALANS_DEFAULT);
      MIN_KANAN_FAKTOR  = v3.getFloat("mkf", 1.0f);
      Kp                = v3.getFloat("kp", KP_DEFAULT);
      Kd                = v3.getFloat("kd", KD_DEFAULT);
      KT                = v3.getFloat("kt", KT_DEFAULT);
      MODE_TENGAH       = v3.getBool("mt", MODE_TENGAH_DEF);
      LURUS_RATA        = v3.getBool("lr", LURUS_RATA_DEF);
      LUAR_TIKUN        = v3.getFloat("lu", LT_DEFAULT);
      DALAM_TIKUN       = v3.getFloat("dl", DT_DEFAULT);
      REM_MS            = v3.getInt("rm", RM_DEFAULT);
      MS_DER_KANAN      = v3.getFloat("mdk", 4.44f);
      wallSpeed         = v3.getInt("wspd", WALL_SPEED_DEF);
      KpWall            = v3.getFloat("kpw", KP_WALL_DEF);
      KdWall            = v3.getFloat("kdw", KD_WALL_DEF);
      setpointWall      = v3.getFloat("spw", SETPOINT_WALL_DEF);
      batasDepanWall    = v3.getFloat("bdp", BATAS_DEPAN_WALL_DEF);
      durasiBelokWall   = v3.getInt("tbw", DURASI_BELOK_WALL_DEF);
      pushKotakMs       = v3.getInt("tpush", PUSH_KOTAK_MS_DEF);
      mundurGanjilMs    = v3.getInt("tmund", MUNDUR_GANJIL_MS_DEF);
      belokCabangGanjil = v3.getBool("bcab", true);
      stopDiFinish      = v3.getBool("sfin", true);
      String sS         = v3.getString("ssid", WIFI_SSID_DEF);
      String sP         = v3.getString("pass", WIFI_PASS_DEF);
      strlcpy(wifiSsid, sS.c_str(), sizeof(wifiSsid));
      strlcpy(wifiPass, sP.c_str(), sizeof(wifiPass));
      v3.end();
      Serial.println(F("[FLASH] Kalibrasi & parameter v3 berhasil dimigrasi ke v4."));
    } else {
      v3.end();
    }

    // Prioritaskan data slot Profil A (rc_prof_a) jika tersedia di NVS!
    if (profilAda('A')) {
      muatProfil('A');
      Serial.println(F("[FLASH] Slot Profil A (rc_prof_a) terdeteksi & dijadikan aktif utama!"));
    } else {
      simpanProfil('A');
      Serial.println(F("[FLASH] Standar hasil tuning disalin ke slot Profil A."));
    }

    hitungTrim();
    simpanSemuaKeFlash();
    return;
  }

  calOK             = prefs.getBool("calOK", true);
  calW[0]           = prefs.getInt("w0", calW[0]); calW[1] = prefs.getInt("w1", calW[1]); calW[2] = prefs.getInt("w2", calW[2]);
  calB[0]           = prefs.getInt("b0", calB[0]); calB[1] = prefs.getInt("b1", calB[1]); calB[2] = prefs.getInt("b2", calB[2]);

  POWER_GARIS       = prefs.getFloat("pw", POWER_DEFAULT);
  BALANS            = prefs.getFloat("bal", BALANS_DEFAULT);
  MIN_KANAN_FAKTOR  = prefs.getFloat("mkf", 1.0f);
  Kp                = prefs.getFloat("kp", KP_DEFAULT);
  Kd                = prefs.getFloat("kd", KD_DEFAULT);
  KT                = prefs.getFloat("kt", KT_DEFAULT);
  MODE_TENGAH       = prefs.getBool("mt", MODE_TENGAH_DEF);
  LURUS_RATA        = prefs.getBool("lr", LURUS_RATA_DEF);
  LUAR_TIKUN        = prefs.getFloat("lu", LT_DEFAULT);
  DALAM_TIKUN       = prefs.getFloat("dl", DT_DEFAULT);
  REM_MS            = prefs.getInt("rm", RM_DEFAULT);
  POWER_CARI        = prefs.getFloat("pc", 0.36f);
  MS_DER_KANAN      = prefs.getFloat("mdk", 4.44f);

  wallSpeed         = prefs.getInt("wspd", WALL_SPEED_DEF);
  KpWall            = prefs.getFloat("kpw", KP_WALL_DEF);
  KdWall            = prefs.getFloat("kdw", KD_WALL_DEF);
  setpointWall      = prefs.getFloat("spw", SETPOINT_WALL_DEF);
  batasDepanWall    = prefs.getFloat("bdp", BATAS_DEPAN_WALL_DEF);
  durasiBelokWall   = prefs.getInt("tbw", DURASI_BELOK_WALL_DEF);

  pushKotakMs       = prefs.getInt("tpush", PUSH_KOTAK_MS_DEF);
  mundurGanjilMs    = prefs.getInt("tmund", MUNDUR_GANJIL_MS_DEF);
  belokCabangGanjil = prefs.getBool("bcab", true);
  stopDiFinish      = prefs.getBool("sfin", true);

  String sS = prefs.getString("ssid", WIFI_SSID_DEF);
  String sP = prefs.getString("pass", WIFI_PASS_DEF);
  strlcpy(wifiSsid, sS.c_str(), sizeof(wifiSsid));
  strlcpy(wifiPass, sP.c_str(), sizeof(wifiPass));
  hitungTrim();
}

void resetKeDefaultV41() {
  POWER_GARIS       = POWER_DEFAULT;
  BALANS            = BALANS_DEFAULT;
  MIN_KANAN_FAKTOR  = 1.00f;
  Kp                = KP_DEFAULT;
  Kd                = KD_DEFAULT;
  KT                = KT_DEFAULT;
  MODE_TENGAH       = MODE_TENGAH_DEF;
  LURUS_RATA        = LURUS_RATA_DEF;
  LUAR_TIKUN        = LT_DEFAULT;
  DALAM_TIKUN       = DT_DEFAULT;
  REM_MS            = RM_DEFAULT;
  POWER_CARI        = 0.36f;
  MS_DER_KANAN      = 4.44f;

  wallSpeed         = WALL_SPEED_DEF;
  KpWall            = KP_WALL_DEF;
  KdWall            = KD_WALL_DEF;
  setpointWall      = SETPOINT_WALL_DEF;
  batasDepanWall    = BATAS_DEPAN_WALL_DEF;
  durasiBelokWall   = DURASI_BELOK_WALL_DEF;

  pushKotakMs       = PUSH_KOTAK_MS_DEF;
  mundurGanjilMs    = MUNDUR_GANJIL_MS_DEF;
  belokCabangGanjil = true;
  stopDiFinish      = true;

  // Jika Profil A ada di NVS, utamakan nilai Profil A tersebut sebagai standar referensi!
  if (profilAda('A')) {
    muatProfil('A');
  }

  hitungTrim();
  simpanSemuaKeFlash();
  resetMisiPenuh();
  bumpConfigRev();
  setLastMsg("Semua parameter dikembalikan ke standar referensi Profil A!");
}

bool profilAda(char slot) {
  Preferences p;
  p.begin(profNS(slot), true);
  bool ada = p.isKey("pw");
  p.end();
  return ada;
}

void simpanProfil(char slot) {
  Preferences p;
  p.begin(profNS(slot), false);
  p.putFloat("pw", POWER_GARIS); p.putFloat("bal", BALANS); p.putFloat("mkf", MIN_KANAN_FAKTOR);
  p.putFloat("kp", Kp); p.putFloat("kd", Kd); p.putFloat("kt", KT);
  p.putBool("mt", MODE_TENGAH); p.putBool("lr", LURUS_RATA);
  p.putFloat("lu", LUAR_TIKUN); p.putFloat("dl", DALAM_TIKUN); p.putInt("rm", REM_MS);
  p.putInt("wspd", wallSpeed); p.putFloat("kpw", KpWall); p.putFloat("kdw", KdWall);
  p.putFloat("spw", setpointWall); p.putFloat("bdp", batasDepanWall);
  p.putInt("tpush", pushKotakMs); p.putInt("tmund", mundurGanjilMs); p.putFloat("mdk", MS_DER_KANAN);
  p.putBool("bcab", belokCabangGanjil); p.putBool("sfin", stopDiFinish);
  p.end();
  setLastMsg("Profil %c disimpan ke Flash!", slot);
}

void muatProfil(char slot) {
  Preferences p;
  p.begin(profNS(slot), true);
  if (!p.isKey("pw")) {
    p.end();
    setLastMsg("Profil %c masih kosong.", slot);
    return;
  }
  POWER_GARIS       = p.getFloat("pw", POWER_GARIS);
  BALANS            = p.getFloat("bal", BALANS);
  MIN_KANAN_FAKTOR  = p.getFloat("mkf", MIN_KANAN_FAKTOR);
  Kp                = p.getFloat("kp", Kp);
  Kd                = p.getFloat("kd", Kd);
  KT                = p.getFloat("kt", KT);
  MODE_TENGAH       = p.getBool("mt", MODE_TENGAH);
  LURUS_RATA        = p.getBool("lr", LURUS_RATA);
  LUAR_TIKUN        = p.getFloat("lu", LUAR_TIKUN);
  DALAM_TIKUN       = p.getFloat("dl", DALAM_TIKUN);
  REM_MS            = p.getInt("rm", REM_MS);
  wallSpeed         = p.getInt("wspd", wallSpeed);
  KpWall            = p.getFloat("kpw", KpWall);
  KdWall            = p.getFloat("kdw", KdWall);
  setpointWall      = p.getFloat("spw", setpointWall);
  batasDepanWall    = p.getFloat("bdp", batasDepanWall);
  pushKotakMs       = p.getInt("tpush", pushKotakMs);
  mundurGanjilMs    = p.getInt("tmund", mundurGanjilMs);
  MS_DER_KANAN      = p.getFloat("mdk", MS_DER_KANAN);
  belokCabangGanjil = p.getBool("bcab", belokCabangGanjil);
  stopDiFinish      = p.getBool("sfin", stopDiFinish);
  p.end();

  hitungTrim();
  bumpConfigRev();
  setLastMsg("Profil %c dimuat ke RAM!", slot);
}

void hapusProfil(char slot) {
  Preferences p;
  p.begin(profNS(slot), false);
  p.clear();
  p.end();
  setLastMsg("Profil %c dihapus.", slot);
}

void cetakSemuaProfilSerial() {
  Serial.println(F("\n----------- ISI SLOT PROFIL NVS (A / B / C) -----------"));
  const char slots[3] = {'A', 'B', 'C'};
  for (int i = 0; i < 3; i++) {
    char s = slots[i];
    Preferences p;
    p.begin(profNS(s), true);
    if (!p.isKey("pw")) {
      Serial.printf("Profil %c : [KOSONG]\n", s);
    } else {
      Serial.printf("Profil %c : PW=%.2f BAL=%+.2f Kp=%.2f Kd=%.2f KT=%.2f MT=%d LR=%d | Luar=%.2f Dalam=%.2f Rem=%dms | Wall=%.1f/%.1fcm\n",
                    s,
                    p.getFloat("pw", 0), p.getFloat("bal", 0),
                    p.getFloat("kp", 0), p.getFloat("kd", 0), p.getFloat("kt", 0),
                    p.getBool("mt", false) ? 1 : 0, p.getBool("lr", false) ? 1 : 0,
                    p.getFloat("lu", 0), p.getFloat("dl", 0), p.getInt("rm", 0),
                    p.getFloat("bdp", 0), p.getFloat("spw", 0));
    }
    p.end();
  }
  Serial.println(F("-------------------------------------------------------\n"));
}
