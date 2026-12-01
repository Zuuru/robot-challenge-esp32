#include "mission_fsm.h"
#include "config.h"
#include "motor_driver.h"
#include "sensors.h"
#include "line_follower.h"
#include "wall_follower.h"
#include "storage_nvs.h"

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
  if (next == ST_AVOID_WALL_PID) {
    resetWallPID();
  }
}

void resetMisiPenuh() {
  hitCount          = 0;
  obstaclePassCount = 0;
  hitDepan          = 0;
  arahTerakhir      = 0;
  tKebalCrossbar    = 0;
  tKebalHindar      = millis() + 800;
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
      subStatusGaris = "PUSH ";
      statusLabelUI  = "DORONG KOTAK";
      if (elapsed < (unsigned long)pushKotakMs) {
        jalanLurus();
      } else if (elapsed < (unsigned long)(pushKotakMs + 90)) {
        remR();
      } else {
        stopR();
        if ((hitCount % 2) == 1) {
          cabangGanjilKetemu = false;
          pindahState(ST_GANJIL_MUNDUR, now);
        } else {
          pindahState(ST_GENAP_MUNDUR_AMAN, now);
        }
      }
      break;
    }

    case ST_GANJIL_MUNDUR: {
      subStatusGaris = "MUND ";
      statusLabelUI  = "MUNDUR GANJIL";
      float g[3];
      bacaGelap(g);

      int base = (int)(SPEED_MAJU * POWER_MANUVER);
      int kor  = 0;
      if (g[1] < 0.25f) {
        if (g[0] > 0.30f && g[2] < 0.10f)      kor = +8;
        else if (g[2] > 0.30f && g[0] < 0.10f) kor = -8;
      }
      setMotor(-(int)((base + kor) * TRIM_KIRI), -(int)((base - kor) * TRIM_KANAN));

      if (belokCabangGanjil && elapsed > 280 && !cabangGanjilKetemu) {
        if (g[0] > SISI_ON && g[2] < SISI_OFF) {
          cabangGanjilKetemu = true;
          tCabangKetemu      = now;
        }
      }

      bool cukupCabang = (cabangGanjilKetemu && (now - tCabangKetemu >= 120));
      bool cukupWaktu  = (elapsed >= (unsigned long)mundurGanjilMs);

      if (cukupCabang || cukupWaktu) {
        remR();
        delay(60);
        stopR();
        if (belokCabangGanjil) {
          pindahState(ST_GANJIL_CABANG_KIRI, now);
        } else {
          tKebalCrossbar = now + KEBAL_BALIK_MS;
          pindahState(ST_IKUTI_GARIS, now);
        }
      }
      break;
    }

    case ST_GANJIL_CABANG_KIRI: {
      subStatusGaris = "CABNG";
      statusLabelUI  = "MASUK CABANG KIRI";
      float g[3];
      bacaGelap(g);
      putarTempat(-1);

      if ((elapsed >= 220 && g[1] >= TENGAH_ADA) || elapsed >= 850) {
        arahTerakhir   = -1;
        tKebalCrossbar = now + KEBAL_BALIK_MS;
        pindahState(ST_IKUTI_GARIS, now);
        if (REM_MS > 0) { remSampai = now + REM_MS; remR(); }
      }
      break;
    }

    case ST_GENAP_MUNDUR_AMAN: {
      subStatusGaris = "AMAN ";
      statusLabelUI  = "MUNDUR JAGA KOTAK";
      if (elapsed < MUNDUR_AMAN_180_MS) {
        int base = (int)(SPEED_MAJU * POWER_MANUVER);
        setMotor(-(int)(base * TRIM_KIRI), -(int)(base * TRIM_KANAN));
      } else {
        remR();
        delay(60);
        stopR();
        pindahState(ST_GENAP_PUTAR_180, now);
      }
      break;
    }

    case ST_GENAP_PUTAR_180: {
      subStatusGaris = "P180 ";
      statusLabelUI  = "PUTAR 180 DERAJAT";
      if (elapsed < HENTI_BALIK_MS) { stopR(); break; }

      unsigned long tp   = elapsed - HENTI_BALIK_MS;
      unsigned long t180 = msSudut(180.0f, ARAH_BALIK);

      if (tp < (unsigned long)(t180 * BALIK_MIN_FRAKSI)) {
        putarTempat(ARAH_BALIK);
        break;
      }

      float g[3];
      bacaGelap(g);
      bool ketemu     = (g[1] >= TENGAH_ADA);
      bool habisWaktu = (tp >= (unsigned long)(t180 * BALIK_MAKS_FRAKSI));

      if (ketemu || habisWaktu) {
        arahTerakhir   = ARAH_BALIK;
        tKebalCrossbar = now + KEBAL_BALIK_MS;
        tKebalHindar   = now + 1000;
        setLastMsg("Putar 180 selesai! Melaju pulang di Rute Merah.");
        pindahState(ST_IKUTI_GARIS, now);
        if (REM_MS > 0) { remSampai = now + REM_MS; remR(); }
        break;
      }
      putarTempat(ARAH_BALIK);
      break;
    }

    case ST_AVOID_TURN_RIGHT: {
      subStatusGaris = "AV-R ";
      statusLabelUI  = "HINDAR WALL (KANAN)";
      if (now - tWallLoop >= WALL_LOOP_MS) {
        tWallLoop = now;
        updateSensorWall();
      }
      float g[3]; bacaGelap(g);
      if (g[0] <= 0.05f && g[1] <= 0.05f && g[2] <= 0.05f) avoidLineLeft = true;

      putarTempat(1);

      bool depanAman = (distDepan > batasDepanWall + 9.0f);
      bool kiriDapat = (distKiri <= 24.0f);
      if ((elapsed >= 260 && depanAman && kiriDapat) || elapsed >= 560) {
        remR();
        delay(50);
        pindahState(ST_AVOID_WALL_PID, millis());
      }
      break;
    }

    case ST_AVOID_WALL_PID: {
      subStatusGaris = "WALL ";
      statusLabelUI  = "SUSUR WALL 30CM";
      float g[3]; bacaGelap(g);
      if (g[0] <= 0.05f && g[1] <= 0.05f && g[2] <= 0.05f) avoidLineLeft = true;

      if (avoidLineLeft && (avoidCorners >= 1 || (now - tAvoidTotalMulai > 1100))) {
        if (g[0] > SISI_ON || g[1] >= TENGAH_ADA || g[2] > SISI_ON) {
          pindahState(ST_AVOID_REJOIN_LINE, now);
          break;
        }
      }

      if (now - tWallLoop >= WALL_LOOP_MS) {
        float dtW = (float)(now - tWallLoop) / 1000.0f;
        tWallLoop = now;
        updateSensorWall();

        if (distDepan <= batasDepanWall) {
          pindahState(ST_AVOID_TURN_RIGHT, now);
          break;
        }

        if (distKiri > 20.0f) {
          if (++cntWallCorner >= 2) {
            pindahState(ST_AVOID_CORNER_LEFT, now);
            break;
          }
        } else {
          cntWallCorner = 0;
        }

        jalankanWallPID(dtW);
      }
      break;
    }

    case ST_AVOID_CORNER_LEFT: {
      subStatusGaris = "AV-L ";
      statusLabelUI  = "BELOK SUDUT WALL";
      float g[3]; bacaGelap(g);
      if (g[0] <= 0.05f && g[1] <= 0.05f && g[2] <= 0.05f) avoidLineLeft = true;

      if (avoidLineLeft && (avoidCorners >= 1 || (now - tAvoidTotalMulai > 1100))) {
        if (g[0] > SISI_ON || g[1] >= TENGAH_ADA || g[2] > SISI_ON) {
          pindahState(ST_AVOID_REJOIN_LINE, now);
          break;
        }
      }

      if (now - tWallLoop >= WALL_LOOP_MS) {
        tWallLoop = now;
        updateSensorWall();

        if (distDepan <= batasDepanWall) {
          pindahState(ST_AVOID_TURN_RIGHT, now);
          break;
        }

        if (elapsed < CLEARANCE_WALL_MS) {
          setMotorWallHalus(wallSpeed, wallSpeed, 16.0f);
          break;
        }

        unsigned long tArc = elapsed - CLEARANCE_WALL_MS;
        int spdLuar  = min(195, wallSpeed + 30);
        int spdDalam = max(PWM_MIN_GERAK, (int)(wallSpeed * faktorDalamWall));
        setMotorWallHalus(spdDalam, spdLuar, 22.0f);

        if (tArc >= 220 && distKiri <= 18.0f) {
          if (++cntWallAda >= 2) {
            avoidCorners++;
            pindahState(ST_AVOID_WALL_PID, now);
            break;
          }
        } else if (distKiri > 18.0f) {
          cntWallAda = 0;
        }

        if (tArc >= (unsigned long)durasiBelokWall) {
          avoidCorners++;
          pindahState(ST_AVOID_WALL_PID, now);
        }
      }
      break;
    }

    case ST_AVOID_REJOIN_LINE: {
      subStatusGaris = "JOIN ";
      statusLabelUI  = "KEMBALI KE GARIS";
      if (elapsed < 100) {
        jalanLurus();
      } else {
        unsigned long tTurn = elapsed - 100;
        float g[3]; bacaGelap(g);
        putarTempat(1);

        if ((tTurn >= 150 && g[1] >= TENGAH_ADA) || tTurn >= 720) {
          obstaclePassCount++;
          tSelesaiAvoid  = now;
          tKebalCrossbar = now + 1200;
          tKebalHindar   = now + 1500;
          arahTerakhir   = 1;
          setLastMsg("Wall 30cm #%d dilewati! Kembali ke Line PID stabil.", obstaclePassCount);
          pindahState(ST_IKUTI_GARIS, now);
          if (REM_MS > 0) { remSampai = now + REM_MS; remR(); }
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
