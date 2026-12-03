#include "mission_fsm.h"
#include "config.h"
#include "motor_driver.h"
#include "sensors.h"
#include "line_follower.h"
#include "wall_follower.h"
#include "storage_nvs.h"

static bool          diagKoreksiAktif  = false;
static unsigned long tDiagKoreksiMulai = 0;
static uint8_t       diagKoreksiCount  = 0;

void pindahState(StateMisi next, unsigned long now) {
  stateMisi     = next;
  tStateMulai   = now;
  cntWallCorner = 0;
  cntWallAda    = 0;
  if (next == ST_IKUTI_GARIS) {
    resetPD();
    putihSejak       = 0;
    hitamPenuhSejak  = 0;
    finishPutihSejak = 0;
  }
  if (next == ST_AVOID_TURN_OUT) {
    diagKoreksiCount = 0;
  }
  if (next == ST_AVOID_OUT_STRAIGHT || next == ST_AVOID_PASS_PARALLEL || next == ST_AVOID_RETURN_DIAG) {
    pwmWallL = 0.0f;
    pwmWallR = 0.0f;
  }
  if (next == ST_AVOID_RETURN_DIAG) {
    diagKoreksiAktif  = false;
    tDiagKoreksiMulai = 0;
  }
}

void resetMisiPenuh() {
  hitCount          = 0;
  obstaclePassCount = 0;
  hitDepan          = 0;
  arahTerakhir      = 0;
  tKebalCrossbar    = 0;
  tKebalHindar      = millis() + 800;
  modePelanSampai   = 0;
  statusLabelUI     = "LURUS STABIL";
  pindahState(ST_IKUTI_GARIS, millis());
}

void jalankanMisi(unsigned long now) {
  unsigned long elapsed = now - tStateMulai;

  switch (stateMisi) {
    case ST_IKUTI_GARIS:
      prosesIkutiGaris(now);
      break;

    case ST_CARI_GARIS:
      prosesCariGaris(now, elapsed);
      break;

    case ST_PUSH_KOTAK: {
      subStatusGaris = "MAJU ";
      statusLabelUI  = "TANDA: MAJU (X)";
      if (elapsed < (unsigned long)pushKotakMs) {
        jalanLurus();
      } else if (elapsed < (unsigned long)(pushKotakMs + 90)) {
        remR();
      } else {
        stopR();
        pindahState(ST_TANDA_MUNDUR, now);
      }
      break;
    }

    case ST_TANDA_MUNDUR: {
      subStatusGaris = "MUND ";
      statusLabelUI  = "TANDA: MUNDUR (Y)";
      float g[3];
      bacaGelap(g);

      int base = max((int)PWM_MIN_GERAK + 14, (int)(SPEED_MAJU * POWER_MANUVER));
      int kor  = 0;
      if (g[1] < 0.25f) {
        if (g[0] > 0.30f && g[2] < 0.10f)      kor = +9;
        else if (g[2] > 0.30f && g[0] < 0.10f) kor = -9;
      }
      setMotor(-(int)((base + kor) * TRIM_KIRI), -(int)((base - kor) * TRIM_KANAN));

      if (elapsed >= (unsigned long)mundurGanjilMs) {
        remR();
        delay(60);
        stopR();
        tKebalCrossbar  = now + KEBAL_BALIK_MS;
        modePelanSampai = now + CARI_PELAN_MS_DEF;
        arahTerakhir    = 0;
        pindahState(ST_IKUTI_GARIS, now);
        zonaGaris       = ZONA_TENGAH_B;
        setLastMsg("Mundur %dms selesai! Mode pelan mencari jalur (%dms).",
                   mundurGanjilMs, CARI_PELAN_MS_DEF);
      }
      break;
    }

    case ST_AVOID_TURN_OUT: {
      int8_t arahKeluar = (arahHindar >= 0) ? 1 : -1;
      subStatusGaris = (arahKeluar < 0) ? "AV-OL" : "AV-OR";
      statusLabelUI  = (arahKeluar < 0) ? "HINDAR KIRI (KELUAR)" : "HINDAR KANAN (KELUAR)";
      if (now - tWallLoop >= WALL_LOOP_MS) {
        tWallLoop = now;
        updateSensorWall();
      }

      putarTempat(arahKeluar);

      if (elapsed >= msSudut(wallSudut1, arahKeluar)) {
        remR();
        delay(50);
        pindahState(ST_AVOID_OUT_STRAIGHT, millis());
      }
      break;
    }

    case ST_AVOID_OUT_STRAIGHT: {
      subStatusGaris = "AV-OS";
      statusLabelUI  = "MAJU BUKA JALUR";
      if (now - tWallLoop >= WALL_LOOP_MS) {
        tWallLoop = now;
        updateSensorWall();
        if (distDepan > 0.5f && distDepan <= batasDepanWall) {
          pindahState(ST_AVOID_TURN_OUT, now);
          break;
        }
      }

      setMotorWallHalus(wallSpeed, wallSpeed, 18.0f);

      if (elapsed >= (unsigned long)avoidOutMs) {
        remR();
        delay(40);
        pindahState(ST_AVOID_TURN_PARALLEL, millis());
      }
      break;
    }

    case ST_AVOID_TURN_PARALLEL: {
      int8_t arahMasuk = (arahHindar >= 0) ? -1 : 1;
      subStatusGaris = "AV-TP";
      statusLabelUI  = "SEJAJAR WALL 30CM";
      if (now - tWallLoop >= WALL_LOOP_MS) {
        tWallLoop = now;
        updateSensorWall();
      }
      putarTempat(arahMasuk);

      if (elapsed >= msSudut(wallSudut2, arahMasuk)) {
        remR();
        delay(45);
        pindahState(ST_AVOID_PASS_PARALLEL, millis());
      }
      break;
    }

    case ST_AVOID_PASS_PARALLEL: {
      int8_t arahKeluar = (arahHindar >= 0) ? 1 : -1;
      subStatusGaris = "AV-PS";
      statusLabelUI  = "LEWATI WALL 30CM";
      float g[3];
      bacaGelap(g);
      if (g[0] <= 0.05f && g[1] <= 0.05f && g[2] <= 0.05f) avoidLineLeft = true;

      if (now - tWallLoop >= WALL_LOOP_MS) {
        tWallLoop = now;
        updateSensorWall();
      }

      // Hanya sensor depan: jika menyenggol/menghadap kotak saat sejajar, geser keluar sebentar
      if (distDepan > 0.5f && distDepan <= batasDepanWall - 2.0f) {
        putarTempat(arahKeluar);
      } else {
        setMotorWallHalus(wallSpeed, wallSpeed, 18.0f);
      }

      if (elapsed > (unsigned long)(avoidPassMs * 65 / 100)) {
        if (g[0] > SISI_ON || g[1] >= TENGAH_ADA || g[2] > SISI_ON) {
          pindahState(ST_AVOID_REJOIN_LINE, now);
          break;
        }
      }

      if (elapsed >= (unsigned long)avoidPassMs) {
        pindahState(ST_AVOID_RETURN_DIAG, now);
      }
      break;
    }

    case ST_AVOID_RETURN_DIAG: {
      int8_t arahKeluar = (arahHindar >= 0) ? 1 : -1;
      int8_t arahMasuk  = -arahKeluar;
      subStatusGaris = "AV-DG";
      statusLabelUI  = "KEMBALI KE JALUR";

      float g[3];
      bacaGelap(g);
      if (now - tWallLoop >= WALL_LOOP_MS) {
        tWallLoop = now;
        updateSensorWall();
      }

      if (diagKoreksiAktif) {
        unsigned long tKor        = now - tDiagKoreksiMulai;
        unsigned long tPutarBalik = msSudut(wallSudut3 * 0.5f, arahKeluar);
        if (tKor < tPutarBalik) {
          putarTempat(arahKeluar);
        } else if (tKor < tPutarBalik + 400) {
          setMotorWallHalus(wallSpeed, wallSpeed, 18.0f);
          if (g[0] > SISI_ON || g[1] >= TENGAH_ADA || g[2] > SISI_ON) {
            remR();
            delay(40);
            pindahState(ST_AVOID_REJOIN_LINE, millis());
            break;
          }
        } else {
          remR();
          delay(40);
          pindahState(ST_AVOID_RETURN_DIAG, millis());
        }
        break;
      }

      if (elapsed < msSudut(wallSudut3, arahMasuk)) {
        putarTempat(arahMasuk);
        break;
      }

      if (distDepan <= batasDepanWall && diagKoreksiCount < 3) {
        diagKoreksiCount++;
        diagKoreksiAktif  = true;
        tDiagKoreksiMulai = now;
        pwmWallL          = 0.0f;
        pwmWallR          = 0.0f;
        break;
      }

      setMotorWallHalus(wallSpeed, wallSpeed, 18.0f);

      if (g[0] > SISI_ON || g[1] >= TENGAH_ADA || g[2] > SISI_ON) {
        remR();
        delay(40);
        pindahState(ST_AVOID_REJOIN_LINE, millis());
        break;
      }

      if (elapsed >= 2600UL) {
        arahTerakhir = arahMasuk;
        obstaclePassCount++;
        tSelesaiAvoid = now;
        pindahState(ST_CARI_GARIS, now);
      }
      break;
    }

    case ST_AVOID_REJOIN_LINE: {
      int8_t arahKeluar = (arahHindar >= 0) ? 1 : -1;
      subStatusGaris = "JOIN ";
      statusLabelUI  = "KEMBALI KE GARIS";
      if (elapsed < 85) {
        jalanLurus();
      } else {
        unsigned long tTurn = elapsed - 85;
        float g[3]; bacaGelap(g);
        putarTempat(arahKeluar);

        float gLead = (arahKeluar < 0) ? g[0] : g[2];
        bool ketemuGaris = (tTurn >= 130) && (g[1] >= TENGAH_ADA || gLead >= 0.30f);
        if (ketemuGaris) {
          obstaclePassCount++;
          tSelesaiAvoid  = now;
          tKebalCrossbar = now + 1200;
          tKebalHindar   = now + 1500;
          arahTerakhir   = arahKeluar;
          setLastMsg("Wall 30cm #%d dilewati! Kembali ke Line PID stabil.", obstaclePassCount);
          pindahState(ST_IKUTI_GARIS, now);
          if (g[1] < TENGAH_ADA) zonaGaris = (arahKeluar < 0) ? ZONA_SENSOR_A : ZONA_SENSOR_C;
          if (REM_MS > 0) { remSampai = now + max(40UL, (unsigned long)(REM_MS * 75 / 100)); remR(); }
        } else if (tTurn >= 1500) {
          obstaclePassCount++;
          tSelesaiAvoid  = now;
          tKebalCrossbar = now + 1200;
          tKebalHindar   = now + 1500;
          arahTerakhir   = arahKeluar;
          pindahState(ST_CARI_GARIS, now);
        }
      }
      break;
    }

    case ST_FINISH_STOP:
      subStatusGaris = "FINSH";
      statusLabelUI  = "FINISH SELESAI";
      stopR();
      break;

    case ST_TES_LURUS: {
      subStatusGaris = "TES  ";
      statusLabelUI  = "TES JALAN LURUS";
      if (elapsed < TES_LURUS_MS) {
        jalanLurus();
      } else {
        stopR();
        robotAktif = false;
        setLastMsg("Tes lurus selesai. Serong kanan->BALANS+, serong kiri->BALANS-.");
        pindahState(ST_IKUTI_GARIS, now);
      }
      break;
    }

    case ST_KALIBRASI: {
      subStatusGaris = "KALIB";
      statusLabelUI  = "KALIBRASI 6 DETIK";
      stopR();
      for (int i = 0; i < 3; i++) {
        int a = bacaA(i);
        if (a < calMinTmp[i]) calMinTmp[i] = a;
        if (a > calMaxTmp[i]) calMaxTmp[i] = a;
      }
      if (elapsed >= KALIB_MS) {
        bool ok = true;
        for (int i = 0; i < 3; i++) {
          if (abs(calMaxTmp[i] - calMinTmp[i]) < 200) ok = false;
        }
        if (ok) {
          for (int i = 0; i < 3; i++) {
            calW[i] = calMinTmp[i];
            calB[i] = calMaxTmp[i];
          }
          calOK = true;
          simpanKalibrasiNVS();
          bumpConfigRev();
          setLastMsg("Kalibrasi OK & Tersimpan! P:[%d,%d,%d] H:[%d,%d,%d]",
                     calW[0], calW[1], calW[2], calB[0], calB[1], calB[2]);
        } else {
          setLastMsg("Kalibrasi GAGAL: selisih hitam-putih < 200. Geser lewati garis!");
        }
        robotAktif = false;
        pindahState(ST_IKUTI_GARIS, now);
      }
      break;
    }
  }
}
