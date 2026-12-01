#include "serial_cli.h"
#include "config.h"
#include "robot_state.h"
#include "motor_driver.h"
#include "sensors.h"
#include "line_follower.h"
#include "mission_fsm.h"
#include "storage_nvs.h"

void mulaiKalibrasi6Detik(unsigned long now) {
  for (int i = 0; i < 3; i++) {
    calMinTmp[i] = 4095;
    calMaxTmp[i] = 0;
  }
  robotAktif = true;
  pindahState(ST_KALIBRASI, now);
  setLastMsg("KALIBRASI 6 DETIK: Geser sensor melewati garis hitam & lantai putih!");
}

void tampilSetelan() {
  Serial.println(F("\n================ SETELAN ROBOT CHALLENGE v42 ================"));
  Serial.printf("Status       : %s | Mode: %s | Hit:#%d | Wall:#%d\n",
                robotAktif ? "RUN" : "STOP", statusLabelUI, hitCount, obstaclePassCount);
  Serial.printf("Kalibrasi AO : Putih=[%d, %d, %d] | Hitam=[%d, %d, %d]\n",
                calW[0], calW[1], calW[2], calB[0], calB[1], calB[2]);
  Serial.printf("Motor & Bal  : POWER=%.2f | BALANS=%+.2f (Trim L=%.2f R=%.2f) | MinR=%.2f\n",
                POWER_GARIS, BALANS, TRIM_KIRI, TRIM_KANAN, MIN_KANAN_FAKTOR);
  Serial.printf("PD Stabil    : Kp=%.2f | Kd=%.2f | KT=%.2f | Tengah=%s | Rata=%s\n",
                Kp, Kd, KT, MODE_TENGAH ? "ON" : "OFF", LURUS_RATA ? "ON" : "OFF");
  Serial.printf("Tikung & Rem : Luar=%.2f | Dalam=%.2f | Rem=%d ms\n",
                LUAR_TIKUN, DALAM_TIKUN, REM_MS);
  Serial.printf("Wall 30cm    : BatasDepan=%.1fcm | TargetKiri=%.1fcm | KpW=%.2f KdW=%.2f\n",
                batasDepanWall, setpointWall, KpWall, KdWall);
  Serial.printf("Misi Kotak   : Push=%dms | MundurGanjil=%dms | 180=%lums\n",
                pushKotakMs, mundurGanjilMs, msSudut(180.0f, ARAH_BALIK));
  Serial.println(F("Shortcut CLI : [Spasi]=Run/Stop | n=Kalib 6d | p=Cek Garis | s=Cek US | f=Cek Profil"));
  Serial.println(F("               t=Tes Lurus 2d | q/e=Balans | z/x=Power | 1/2=Kp | 7/8=Kd"));
  Serial.println(F("               a/d=LuarTikun | j/l=DalamTikun | c/v=Rem | u=Tes180 | w=Debug"));
  Serial.println(F("=============================================================\n"));
}

void cekSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') continue;

    unsigned long now = millis();
    if (c == ' ') {
      if (!robotAktif && stateMisi == ST_FINISH_STOP) resetMisiPenuh();
      robotAktif = !robotAktif;
      if (!robotAktif) stopR(); else resetPD();
      setLastMsg("Robot: %s", robotAktif ? "RUN" : "STOP");
    } else if (c == 'n' || c == 'N') {
      mulaiKalibrasi6Detik(now);
    } else if (c == 'p' || c == 'P') {
      float g[3]; bacaGelap(g);
      Serial.printf("SENSOR AO | Kiri(32): %d (%.2f) | Tengah(34): %d (%.2f) | Kanan(35): %d (%.2f)\n",
                    rawADC[0], g[0], rawADC[1], g[1], rawADC[2], g[2]);
    } else if (c == 's' || c == 'S') {
      float d  = bacaJarak(TRIG_DEPAN, ECHO_DEPAN, 8000UL); delay(30);
      float ki = bacaJarak(TRIG_KIRI,  ECHO_KIRI,  8000UL);
      Serial.printf("ULTRASONIK | Depan: %.1f cm | Kiri: %.1f cm\n", d, ki);
    } else if (c == 't' || c == 'T') {
      robotAktif = true;
      pindahState(ST_TES_LURUS, now);
      setLastMsg("TES JALAN LURUS 2 detik (serong kanan->'q', serong kiri->'e').");
    } else if (c == 'q' || c == 'Q') {
      BALANS = constrain(BALANS + 0.01f, -0.30f, 0.30f); hitungTrim(); bumpConfigRev();
      setLastMsg("BALANS = %+.2f (Trim L:%.2f R:%.2f)", BALANS, TRIM_KIRI, TRIM_KANAN);
    } else if (c == 'e' || c == 'E') {
      BALANS = constrain(BALANS - 0.01f, -0.30f, 0.30f); hitungTrim(); bumpConfigRev();
      setLastMsg("BALANS = %+.2f (Trim L:%.2f R:%.2f)", BALANS, TRIM_KIRI, TRIM_KANAN);
    } else if (c == 'z' || c == 'Z' || c == 'x' || c == 'X') {
      POWER_GARIS = constrain(POWER_GARIS + ((c == 'x' || c == 'X') ? 0.02f : -0.02f), 0.20f, 0.60f);
      bumpConfigRev();
      setLastMsg("POWER_GARIS = %.2f", POWER_GARIS);
    } else if (c == '1' || c == '2') {
      Kp = constrain(Kp + (c == '2' ? 0.05f : -0.05f), 0.10f, 3.00f); bumpConfigRev();
      setLastMsg("Kp = %.2f", Kp);
    } else if (c == '7' || c == '8') {
      Kd = constrain(Kd + (c == '8' ? 0.05f : -0.05f), 0.00f, 3.00f); bumpConfigRev();
      setLastMsg("Kd = %.2f", Kd);
    } else if (c == 'g' || c == 'G' || c == 'h' || c == 'H') {
      KT = constrain(KT + ((c == 'h' || c == 'H') ? 0.05f : -0.05f), 0.0f, 1.0f); bumpConfigRev();
      setLastMsg("KT = %.2f", KT);
    } else if (c == 'k' || c == 'K') {
      MODE_TENGAH = !MODE_TENGAH; bumpConfigRev();
      setLastMsg("MODE_TENGAH = %s", MODE_TENGAH ? "ON" : "OFF");
    } else if (c == 'o' || c == 'O') {
      LURUS_RATA = !LURUS_RATA; bumpConfigRev();
      setLastMsg("LURUS_RATA = %s", LURUS_RATA ? "ON" : "OFF");
    } else if (c == 'a' || c == 'A' || c == 'd' || c == 'D') {
      LUAR_TIKUN = constrain(LUAR_TIKUN + ((c == 'd' || c == 'D') ? 0.05f : -0.05f), 0.40f, 1.50f); bumpConfigRev();
      setLastMsg("LUAR_TIKUN = %.2f", LUAR_TIKUN);
    } else if (c == 'j' || c == 'J' || c == 'l' || c == 'L') {
      DALAM_TIKUN = constrain(DALAM_TIKUN + ((c == 'l' || c == 'L') ? 0.05f : -0.05f), 0.00f, 1.20f); bumpConfigRev();
      setLastMsg("DALAM_TIKUN = %.2f", DALAM_TIKUN);
    } else if (c == 'c' || c == 'C' || c == 'v' || c == 'V') {
      REM_MS = constrain(REM_MS + ((c == 'v' || c == 'V') ? 20 : -20), 0, 300); bumpConfigRev();
      setLastMsg("REM_MS = %d ms", REM_MS);
    } else if (c == '5' || c == '6') {
      MIN_KANAN_FAKTOR = constrain(MIN_KANAN_FAKTOR + (c == '5' ? 0.05f : -0.05f), 0.50f, 1.50f); bumpConfigRev();
      setLastMsg("MIN_KANAN_FAKTOR = %.2f", MIN_KANAN_FAKTOR);
    } else if (c == 'u' || c == 'U') {
      robotAktif = true;
      pindahState(ST_GENAP_PUTAR_180, now);
      setLastMsg("Tes Putar 180 derajat.");
    } else if (c == 'm' || c == 'M') {
      simpanSemuaKeFlash();
    } else if (c == 'r' || c == 'R') {
      resetKeDefaultV41();
    } else if (c == '0') {
      resetMisiPenuh();
      setLastMsg("Counter Misi di-reset ke 0.");
    } else if (c == 'w' || c == 'W') {
      debugOn = !debugOn;
      setLastMsg("Debug Live = %s", debugOn ? "ON" : "OFF");
    } else if (c == 'b' || c == 'B') {
      tampilSetelan();
    } else if (c == 'f' || c == 'F') {
      cetakSemuaProfilSerial();
    }
  }
}
