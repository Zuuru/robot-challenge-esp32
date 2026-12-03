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
  prefs.putInt("tout", avoidOutMs);
  prefs.putInt("tpas", avoidPassMs);
  prefs.putFloat("ws1", wallSudut1);
  prefs.putFloat("ws2", wallSudut2);
  prefs.putFloat("ws3", wallSudut3);

  prefs.putInt("tpush", pushKotakMs);
  prefs.putInt("tmund", mundurGanjilMs);
  prefs.putBool("bcab", belokCabangGanjil);
  prefs.putBool("sfin", stopDiFinish);

  prefs.putString("ssid", wifiSsid);
  prefs.putString("pass", wifiPass);
  setLastMsg("Setelan & kalibrasi tersimpan permanen ke Flash!");
}

void muatSemuaDariFlash() {
  // Jika namespace v3 belum pernah disimpan, impor kalibrasi & balans mekanis dari v2 / lf14,
  // namun gunakan nilai Kp/Kd/KT baru khusus geometri 7-Zona (7 cm)!
  if (!prefs.isKey("init")) {
    Preferences v2;
    if (v2.begin("rob_chal_v2", true) && v2.isKey("init")) {
      calOK            = v2.getBool("calOK", true);
      calW[0]          = v2.getInt("w0", calW[0]); calW[1] = v2.getInt("w1", calW[1]); calW[2] = v2.getInt("w2", calW[2]);
      calB[0]          = v2.getInt("b0", calB[0]); calB[1] = v2.getInt("b1", calB[1]); calB[2] = v2.getInt("b2", calB[2]);
      BALANS           = v2.getFloat("bal", BALANS_DEFAULT);
      MIN_KANAN_FAKTOR = v2.getFloat("mkf", 1.0f);
      MS_DER_KANAN     = v2.getFloat("mdk", 4.44f);
      v2.end();
      Serial.println(F("[FLASH] Kalibrasi & balans diimpor ke mesin 7-Zona (v3)."));
    } else {
      v2.end();
      Preferences lf;
      if (lf.begin("lf14", true)) {
        if (lf.isKey("ok") && lf.getBool("ok", false)) {
          calW[0] = lf.getInt("w0", calW[0]); calB[0] = lf.getInt("b0", calB[0]);
          calW[1] = lf.getInt("w1", calW[1]); calB[1] = lf.getInt("b1", calB[1]);
          calW[2] = lf.getInt("w2", calW[2]); calB[2] = lf.getInt("b2", calB[2]);
          calOK = true;
        }
        if (lf.isKey("v34tr")) BALANS           = lf.getFloat("v34tr", BALANS_DEFAULT);
        if (lf.isKey("m29kf")) MIN_KANAN_FAKTOR = lf.getFloat("m29kf", 1.0f);
        if (lf.isKey("h19mk")) MS_DER_KANAN     = lf.getFloat("h19mk", MS_DER_KANAN);
        lf.end();
        Serial.println(F("[FLASH] Kalibrasi & balans diimpor dari lf14 ke mesin 7-Zona (v3)."));
      }
    }
    hitungTrim();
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
  MODE_TENGAH       = prefs.getBool("mt", true);
  LURUS_RATA        = prefs.getBool("lr", true);
  LUAR_TIKUN        = prefs.getFloat("lu", LT_DEFAULT);
  DALAM_TIKUN       = prefs.getFloat("dl", DT_DEFAULT);
  REM_MS            = prefs.getInt("rm", RM_DEFAULT);
  POWER_CARI        = prefs.getFloat("pc", 0.22f);
  MS_DER_KANAN      = prefs.getFloat("mdk", 4.44f);

  wallSpeed         = prefs.getInt("wspd", WALL_SPEED_DEF);
  KpWall            = prefs.getFloat("kpw", KP_WALL_DEF);
  KdWall            = prefs.getFloat("kdw", KD_WALL_DEF);
  setpointWall      = prefs.getFloat("spw", SETPOINT_WALL_DEF);
  batasDepanWall    = prefs.getFloat("bdp", BATAS_DEPAN_WALL_DEF);
  durasiBelokWall   = prefs.getInt("tbw", DURASI_BELOK_WALL_DEF);
  avoidOutMs        = prefs.getInt("tout", AVOID_OUT_MS_DEF);
  avoidPassMs       = prefs.getInt("tpas", AVOID_PASS_MS_DEF);
  wallSudut1        = prefs.getFloat("ws1", WALL_SUDUT1_DEF);
  wallSudut2        = prefs.getFloat("ws2", WALL_SUDUT2_DEF);
  wallSudut3        = prefs.getFloat("ws3", WALL_SUDUT3_DEF);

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
  MODE_TENGAH       = true;
  LURUS_RATA        = true;
  LUAR_TIKUN        = LT_DEFAULT;
  DALAM_TIKUN       = DT_DEFAULT;
  REM_MS            = RM_DEFAULT;
  POWER_CARI        = 0.22f;
  MS_DER_KANAN      = 4.44f;

  wallSpeed         = WALL_SPEED_DEF;
  KpWall            = KP_WALL_DEF;
  KdWall            = KD_WALL_DEF;
  setpointWall      = SETPOINT_WALL_DEF;
  batasDepanWall    = BATAS_DEPAN_WALL_DEF;
  durasiBelokWall   = DURASI_BELOK_WALL_DEF;
  avoidOutMs        = AVOID_OUT_MS_DEF;
  avoidPassMs       = AVOID_PASS_MS_DEF;
  wallSudut1        = WALL_SUDUT1_DEF;
  wallSudut2        = WALL_SUDUT2_DEF;
  wallSudut3        = WALL_SUDUT3_DEF;

  pushKotakMs       = PUSH_KOTAK_MS_DEF;
  mundurGanjilMs    = MUNDUR_GANJIL_MS_DEF;
  belokCabangGanjil = true;
  stopDiFinish      = true;

  hitungTrim();
  simpanSemuaKeFlash();
  resetMisiPenuh();
  bumpConfigRev();
  setLastMsg("Semua parameter dikembalikan ke standar stabil v41/v42!");
}

bool profilAda(char slot) {
  Preferences p;
  if (!p.begin(profNS(slot), true)) return false;
  bool ada = p.isKey("pw");
  p.end();
  return ada;
}

bool profilRingkasan(char slot, float &pw, float &kp, float &kd) {
  Preferences p;
  if (!p.begin(profNS(slot), true)) return false;
  bool ada = p.isKey("pw");
  if (ada) {
    pw = p.getFloat("pw", POWER_GARIS);
    kp = p.getFloat("kp", Kp);
    kd = p.getFloat("kd", Kd);
  }
  p.end();
  return ada;
}

void simpanProfil(char slot) {
  Preferences p;
  if (!p.begin(profNS(slot), false)) {
    setLastMsg("Gagal membuka memori Profil %c!", slot);
    return;
  }
  p.putFloat("pw", POWER_GARIS); p.putFloat("bal", BALANS); p.putFloat("mkf", MIN_KANAN_FAKTOR);
  p.putFloat("kp", Kp); p.putFloat("kd", Kd); p.putFloat("kt", KT);
  p.putBool("mt", MODE_TENGAH); p.putBool("lr", LURUS_RATA);
  p.putFloat("lu", LUAR_TIKUN); p.putFloat("dl", DALAM_TIKUN); p.putInt("rm", REM_MS);
  p.putInt("wspd", wallSpeed); p.putFloat("kpw", KpWall); p.putFloat("kdw", KdWall);
  p.putFloat("spw", setpointWall); p.putFloat("bdp", batasDepanWall);
  p.putInt("tout", avoidOutMs); p.putInt("tpas", avoidPassMs);
  p.putFloat("ws1", wallSudut1); p.putFloat("ws2", wallSudut2); p.putFloat("ws3", wallSudut3);
  p.putInt("tpush", pushKotakMs); p.putInt("tmund", mundurGanjilMs); p.putFloat("mdk", MS_DER_KANAN);
  p.putBool("bcab", belokCabangGanjil); p.putBool("sfin", stopDiFinish);
  p.end();
  bumpConfigRev();
  setLastMsg("Profil %c disimpan ke laci eksperimen!", slot);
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
  avoidOutMs        = p.getInt("tout", avoidOutMs);
  avoidPassMs       = p.getInt("tpas", avoidPassMs);
  wallSudut1        = p.getFloat("ws1", wallSudut1);
  wallSudut2        = p.getFloat("ws2", wallSudut2);
  wallSudut3        = p.getFloat("ws3", wallSudut3);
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
  if (p.begin(profNS(slot), false)) {
    p.clear();
    p.end();
  }
  bumpConfigRev();
  setLastMsg("Profil %c dihapus.", slot);
}
