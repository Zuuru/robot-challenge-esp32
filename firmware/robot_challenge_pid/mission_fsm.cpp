#include "mission_fsm.h"
#include "config.h"
#include "motor_driver.h"
#include "sensors.h"
#include "line_follower.h"
#include "wall_follower.h"
#include "storage_nvs.h"

static bool          p180KeluarGaris   = false;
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
  if (next == ST_GENAP_PUTAR_180) {
    p180KeluarGaris = false;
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

      int base = max((int)PWM_MIN_GERAK + 14, (int)(SPEED_MAJU * POWER_MANUVER));
      int kor  = 0;
      if (g[1] < 0.25f) {
        if (g[0] > 0.30f && g[2] < 0.10f)      kor = +9;
        else if (g[2] > 0.30f && g[0] < 0.10f) kor = -9;
      }
      setMotor(-(int)((base + kor) * TRIM_KIRI), -(int)((base - kor) * TRIM_KANAN));

      if (belokCabangGanjil && elapsed > 260 && !cabangGanjilKetemu) {
        if (g[0] > SISI_ON && g[2] < SISI_OFF) {
          cabangGanjilKetemu = true;
          tCabangKetemu      = now;
        }
      }

      bool cukupCabang = (cabangGanjilKetemu && (now - tCabangKetemu >= 105));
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

      bool ketemuCabang = (elapsed >= 200) && (g[1] >= TENGAH_ADA || g[0] >= 0.35f);
      if (ketemuCabang) {
        arahTerakhir   = -1;
        tKebalCrossbar = now + KEBAL_BALIK_MS;
        pindahState(ST_IKUTI_GARIS, now);
        if (g[0] >= 0.35f && g[1] < TENGAH_ADA) zonaGaris = ZONA_SENSOR_A;
        if (REM_MS > 0) { remSampai = now + max(40UL, (unsigned long)(REM_MS * 75 / 100)); remR(); }
      } else if (elapsed >= 1850) {
        // Jika baterai sangat lemah sehingga putaran belum sampai garis, lanjutkan dengan Eco Search!
        arahTerakhir   = -1;
        tKebalCrossbar = now + KEBAL_BALIK_MS;
        pindahState(ST_CARI_GARIS, now);
      }
      break;
    }

    case ST_GENAP_MUNDUR_AMAN: {
      subStatusGaris = "AMAN ";
      statusLabelUI  = "MUNDUR JAGA KOTAK";
      if (elapsed < MUNDUR_AMAN_180_MS) {
        int base = max((int)PWM_MIN_GERAK + 14, (int)(SPEED_MAJU * POWER_MANUVER));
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

      unsigned long tp = elapsed - HENTI_BALIK_MS;
      float g[3];
      bacaGelap(g);

      // Konfirmasi tahap 1: pastikan sensor sudah meninggalkan garis awal dulu
      if (!p180KeluarGaris) {
        if ((tp >= 180 && g[0] < 0.08f && g[1] < 0.08f && g[2] < 0.08f) || tp >= 460) {
          p180KeluarGaris = true;
        }
        putarTempat(ARAH_BALIK);
        break;
      }

      // Konfirmasi tahap 2: berputar sampai sensor menangkap garis balik (otomatis adaptif baterai lemah!)
      unsigned long minPutar = max(400UL, (unsigned long)(msSudut(180.0f, ARAH_BALIK) * 0.55f));
      if (tp < minPutar) {
        putarTempat(ARAH_BALIK);
        break;
      }

      float gLead = (ARAH_BALIK > 0) ? g[2] : g[0];
      bool ketemu = (g[1] >= TENGAH_ADA) || (gLead >= 0.28f);

      if (ketemu) {
        arahTerakhir   = ARAH_BALIK;
        tKebalCrossbar = now + KEBAL_BALIK_MS;
        tKebalHindar   = now + 1000;
        setLastMsg("Putar 180 selesai! Melaju pulang di Rute Merah.");
        pindahState(ST_IKUTI_GARIS, now);
        if (g[1] < TENGAH_ADA) {
          zonaGaris = (ARAH_BALIK > 0) ? ZONA_SENSOR_C : ZONA_SENSOR_A;
        }
        if (REM_MS > 0) { remSampai = now + max(45UL, (unsigned long)(REM_MS * 75 / 100)); remR(); }
        break;
      }

      if (tp >= 2600UL) {
        // Pengaman baterai lemah ekstrem: lanjutkan pencarian hemat daya ke arah putar 180
        arahTerakhir   = ARAH_BALIK;
        tKebalCrossbar = now + KEBAL_BALIK_MS;
        tKebalHindar   = now + 1000;
        pindahState(ST_CARI_GARIS, now);
        break;
      }

      putarTempat(ARAH_BALIK);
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

      bool cukupSudut = (elapsed >= msSudut(72.0f, arahKeluar)) && (distDepan > batasDepanWall + 10.0f);
      if (cukupSudut || elapsed >= 780) {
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
        if (distDepan <= batasDepanWall) {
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
      putarTempat(arahMasuk);

      if (elapsed >= msSudut(75.0f, arahMasuk)) {
        remR();
        delay(45);
        pindahState(ST_AVOID_PASS_PARALLEL, millis());
      }
      break;
    }

    case ST_AVOID_PASS_PARALLEL: {
      subStatusGaris = "AV-PS";
      statusLabelUI  = "LEWATI WALL 30CM";
      float g[3];
      bacaGelap(g);
      if (g[0] <= 0.05f && g[1] <= 0.05f && g[2] <= 0.05f) avoidLineLeft = true;

      setMotorWallHalus(wallSpeed, wallSpeed, 18.0f);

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
        unsigned long tPutarBalik = msSudut(48.0f, arahKeluar);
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

      if (elapsed < msSudut(48.0f, arahMasuk)) {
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
