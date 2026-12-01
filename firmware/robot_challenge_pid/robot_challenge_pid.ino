// ============================================================================
//     ROBOT CHALLENGE HYBRID (v42 STABLE): 3x TCRT5000 + 2x HC-SR04 (ESP32)
//     Struktur Modular Multi-File | Mesin Stabil v41 | Smart-Lock WiFi 19.5dBm
// ============================================================================
// Buka file ini di Arduino IDE. Seluruh modul (.h / .cpp) akan otomatis
// tampil sebagai tab terpisah yang rapi dan mudah dirawat.
// ============================================================================

#include <Arduino.h>
#include "config.h"
#include "robot_state.h"
#include "motor_driver.h"
#include "sensors.h"
#include "line_follower.h"
#include "mission_fsm.h"
#include "storage_nvs.h"
#include "serial_cli.h"
#include "wifi_portal.h"

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);

  initMotorDriver();
  initSensors();
  initStorageNVS();

  Serial.println(F("\n========================================================"));
  Serial.println(F(" Robot Challenge Hybrid (Modular v42 Stable) Siap!"));
  Serial.println(F("========================================================"));

  setupWiFiPortal();
  tampilSetelan();
  resetMisiPenuh();
}

void loop() {
  cekSerial();
  handleWiFiPortal();

  unsigned long now = millis();

  if (modeManual && robotAktif) {
    if ((manPWM_L != 0 || manPWM_R != 0) && (now - tManualCmd > MANUAL_DEADMAN_MS)) {
      manPWM_L = 0; manPWM_R = 0;
    }
    setMotor(manPWM_L, manPWM_R);
  } else if (robotAktif) {
    jalankanMisi(now);
  } else {
    // Tetap perbarui pembacaan sensor & preview Zona 7-Zona di layar Web UI saat STOP
    static unsigned long tIdleRead = 0;
    if (now - tIdleRead >= 60) {
      tIdleRead = now;
      updateZonaPreviewIdle(now);
      distDepan = bacaJarakEMA(TRIG_DEPAN, ECHO_DEPAN, lastValidDepan, US_TIMEOUT_DEPAN);
      lastValidDepan = (distDepan < 75.0f) ? distDepan : 999.0f;
    }
    stopR();
  }

  if (debugOn && (now - tDbg >= 150)) {
    tDbg = now;
    Serial.printf("[%s] Hit:%d Obs:%d | G:[%.2f,%.2f,%.2f] | Err:%.2f Out:%.2f | PWM:%d/%d\n",
                  subStatusGaris, hitCount, obstaclePassCount,
                  gelapVal[0], gelapVal[1], gelapVal[2],
                  errF, keluaran, lastPwmL, lastPwmR);
  }
}
