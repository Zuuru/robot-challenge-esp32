#include "wifi_portal.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include "config.h"
#include "robot_state.h"
#include "motor_driver.h"
#include "line_follower.h"
#include "mission_fsm.h"
#include "storage_nvs.h"
#include "serial_cli.h"
#include "web_ui.h"

static WebServer webServer(80);
static bool isApMode = false;

static void sendCmdAckJson() {
  char json[220];
  snprintf(json, sizeof(json),
    "{\"ok\":true,\"run\":%s,\"man\":%s,\"rev\":%lu,\"msg\":\"%s\"}",
    robotAktif ? "true" : "false",
    modeManual ? "true" : "false",
    (unsigned long)configRev,
    lastLogMsg
  );
  webServer.send(200, "application/json", json);
}

static void handleRoot() {
  webServer.send_P(200, "text/html", PAGE_HTML);
}

// Payload /status dengan mapping lengkap sensor & kecepatan roda kiri/kanan
static void handleStatus() {
  int rssi = isApMode ? 0 : WiFi.RSSI();
  float extraSpeedCm = constrain((POWER_GARIS - 0.36f) * 15.0f, 0.0f, 6.0f);
  float batasEfektif = batasDepanWall + extraSpeedCm;
  char json[480];
  snprintf(json, sizeof(json),
    "{\"run\":%s,\"man\":%s,\"st\":\"%s\",\"sub\":\"%s\",\"zn\":%d,\"pos\":%.2f,"
    "\"hit\":%d,\"obs\":%d,\"pl\":%d,\"pr\":%d,"
    "\"g\":[%d,%d,%d],\"m\":[%d,%d,%d],\"adc\":[%d,%d,%d],"
    "\"ud\":%.1f,\"udr\":%.1f,\"uh\":%d,\"ub\":%.1f,\"uk\":%.1f,"
    "\"rssi\":%d,\"rev\":%lu,\"msg\":\"%s\"}",
    robotAktif ? "true" : "false",
    modeManual ? "true" : "false",
    statusLabelUI, subStatusGaris, (int)zonaGaris, posGarisCm,
    hitCount, obstaclePassCount,
    lastPwmL, lastPwmR,
    (int)(gelapVal[0] * 100.0f), (int)(gelapVal[1] * 100.0f), (int)(gelapVal[2] * 100.0f),
    (int)(mentah[0] * 100.0f), (int)(mentah[1] * 100.0f), (int)(mentah[2] * 100.0f),
    rawADC[0], rawADC[1], rawADC[2],
    distDepan, rawDistDepan, hitDepan, batasEfektif, distKiri,
    rssi, (unsigned long)configRev, lastLogMsg
  );
  webServer.send(200, "application/json", json);
}

// Payload /config hanya dipanggil saat halaman dibuka atau saat rev berubah
static void handleConfig() {
  float pwA = 0, kpA = 0, kdA = 0;
  float pwB = 0, kpB = 0, kdB = 0;
  float pwC = 0, kpC = 0, kdC = 0;
  bool adaA = profilRingkasan('A', pwA, kpA, kdA);
  bool adaB = profilRingkasan('B', pwB, kpB, kdB);
  bool adaC = profilRingkasan('C', pwC, kpC, kdC);

  char json[840];
  snprintf(json, sizeof(json),
    "{\"rev\":%lu,\"pw\":%.2f,\"bal\":%.2f,\"kp\":%.2f,\"kd\":%.2f,\"kt\":%.2f,"
    "\"lr\":%d,\"mt\":%d,\"lu\":%.2f,\"dl\":%.2f,\"rm\":%d,\"mkf\":%.2f,"
    "\"bdp\":%.1f,\"tout\":%d,\"tpas\":%d,\"ws1\":%.0f,\"ws2\":%.0f,\"ws3\":%.0f,\"spw\":%.1f,\"wspd\":%d,\"kpw\":%.2f,\"kdw\":%.2f,"
    "\"tpush\":%d,\"tmund\":%d,\"mdk\":%.2f,\"bcab\":%d,\"sfin\":%d,"
    "\"cw\":[%d,%d,%d],\"cb\":[%d,%d,%d],"
    "\"prof\":[%d,%d,%d],"
    "\"pinfo\":[\"pw:%.2f kp:%.2f kd:%.2f\",\"pw:%.2f kp:%.2f kd:%.2f\",\"pw:%.2f kp:%.2f kd:%.2f\"]}",
    (unsigned long)configRev,
    POWER_GARIS, BALANS, Kp, Kd, KT,
    LURUS_RATA ? 1 : 0, MODE_TENGAH ? 1 : 0,
    LUAR_TIKUN, DALAM_TIKUN, REM_MS, MIN_KANAN_FAKTOR,
    batasDepanWall, avoidOutMs, avoidPassMs, wallSudut1, wallSudut2, wallSudut3, setpointWall, wallSpeed, KpWall, KdWall,
    pushKotakMs, mundurGanjilMs, MS_DER_KANAN,
    belokCabangGanjil ? 1 : 0, stopDiFinish ? 1 : 0,
    calW[0], calW[1], calW[2], calB[0], calB[1], calB[2],
    adaA ? 1 : 0, adaB ? 1 : 0, adaC ? 1 : 0,
    pwA, kpA, kdA, pwB, kpB, kdB, pwC, kpC, kdC
  );
  webServer.send(200, "application/json", json);
}

static void handleSet() {
  String k = webServer.arg("k");
  float  v = webServer.arg("v").toFloat();

  if      (k == "pw")    POWER_GARIS       = constrain(v, 0.18f, 0.65f);
  else if (k == "bal")   { BALANS          = constrain(v, -0.30f, 0.30f); hitungTrim(); }
  else if (k == "mkf")   MIN_KANAN_FAKTOR  = constrain(v, 0.50f, 1.50f);
  else if (k == "kp")    Kp                = constrain(v, 0.10f, 3.00f);
  else if (k == "kd")    Kd                = constrain(v, 0.00f, 3.00f);
  else if (k == "kt")    KT                = constrain(v, 0.00f, 1.00f);
  else if (k == "lr")    LURUS_RATA        = (v > 0.5f);
  else if (k == "mt")    MODE_TENGAH       = (v > 0.5f);
  else if (k == "lu")    LUAR_TIKUN        = constrain(v, 0.40f, 1.50f);
  else if (k == "dl")    DALAM_TIKUN       = constrain(v, 0.00f, 1.20f);
  else if (k == "rm")    REM_MS            = constrain((int)v, 0, 300);
  else if (k == "bdp")   batasDepanWall    = constrain(v, 8.0f, 35.0f);
  else if (k == "tout")  avoidOutMs        = constrain((int)v, 250, 1500);
  else if (k == "tpas")  avoidPassMs       = constrain((int)v, 400, 2200);
  else if (k == "ws1")   wallSudut1        = constrain(v, 30.0f, 135.0f);
  else if (k == "ws2")   wallSudut2        = constrain(v, 30.0f, 135.0f);
  else if (k == "ws3")   wallSudut3        = constrain(v, 30.0f, 135.0f);
  else if (k == "spw")   setpointWall      = constrain(v, 7.0f, 22.0f);
  else if (k == "wspd")  wallSpeed         = constrain((int)v, 45, 160);
  else if (k == "kpw")   KpWall            = constrain(v, 0.10f, 4.00f);
  else if (k == "kdw")   KdWall            = constrain(v, 0.00f, 2.50f);
  else if (k == "tpush") pushKotakMs       = constrain((int)v, 0, 800);
  else if (k == "tmund") mundurGanjilMs    = constrain((int)v, 200, 2000);
  else if (k == "mdk")   MS_DER_KANAN      = constrain(v, 2.00f, 10.00f);
  else if (k == "bcab")  belokCabangGanjil = (v > 0.5f);
  else if (k == "sfin")  stopDiFinish      = (v > 0.5f);

  bumpConfigRev();
  setLastMsg("Diubah: %s = %.2f", k.c_str(), v);
  sendCmdAckJson();
}

static void handleCmd() {
  String c = webServer.arg("c");
  unsigned long now = millis();

  if (c == "toggle") {
    if (!robotAktif && stateMisi == ST_FINISH_STOP) resetMisiPenuh();
    robotAktif = !robotAktif;
    if (!robotAktif) stopR();
    else resetPD();
    setLastMsg("Robot: %s", robotAktif ? "BERJALAN (RUN)" : "BERHENTI (STOP)");
  } else if (c == "cal") {
    mulaiKalibrasi6Detik(now);
  } else if (c == "teslurus") {
    robotAktif = true;
    pindahState(ST_TES_LURUS, now);
    setLastMsg("Tes jalan lurus 2 detik...");
  } else if (c == "tes180") {
    robotAktif = true;
    pindahState(ST_PUSH_KOTAK, now);
    setLastMsg("Tes Tanda Khusus: Maju %dms -> Mundur %dms -> Cari Pelan...", pushKotakMs, mundurGanjilMs);
  } else if (c == "tes_av_l") {
    arahHindar = -1;
    avoidLineLeft = false;
    avoidCorners = 0;
    tAvoidTotalMulai = now;
    robotAktif = true;
    pindahState(ST_AVOID_TURN_OUT, now);
    setLastMsg("Tes Hindar KIRI (Luar Arena Start)...");
  } else if (c == "tes_av_r") {
    arahHindar = +1;
    avoidLineLeft = false;
    avoidCorners = 0;
    tAvoidTotalMulai = now;
    robotAktif = true;
    pindahState(ST_AVOID_TURN_OUT, now);
    setLastMsg("Tes Hindar KANAN (Luar Arena Balik)...");
  } else if (c == "rmisi") {
    stopR();
    resetMisiPenuh();
    setLastMsg("Misi diulang dari 0 (Kotak=0, Wall=0).");
  } else if (c == "save") {
    simpanSemuaKeFlash();
  } else if (c == "reset") {
    resetKeDefaultV41();
  } else if (c == "man_on") {
    modeManual = true; manPWM_L = manPWM_R = 0;
    setLastMsg("Mode MANUAL aktif.");
  } else if (c == "man_off") {
    modeManual = false; stopR(); resetPD();
    setLastMsg("Mode AUTO aktif.");
  }
  sendCmdAckJson();
}

static void handleProfile() {
  String a = webServer.arg("a");
  String s = webServer.arg("s");
  char slot = (s.length() > 0) ? toupper(s.charAt(0)) : 'A';
  if (slot != 'A' && slot != 'B' && slot != 'C') slot = 'A';
  if      (a == "save")  simpanProfil(slot);
  else if (a == "load")  muatProfil(slot);
  else if (a == "clear") hapusProfil(slot);
  sendCmdAckJson();
}

static void handleManual() {
  String a = webServer.arg("a");
  tManualCmd = millis();
  robotAktif = true;
  int spd = (int)(SPEED_MAJU * POWER_GARIS);
  int ptr = (int)(SPEED_MAJU * POWER_MANUVER);
  if      (a == "fwd")   { manPWM_L =  spd; manPWM_R =  spd; }
  else if (a == "rev")   { manPWM_L = -spd; manPWM_R = -spd; }
  else if (a == "left")  { manPWM_L = -ptr; manPWM_R =  ptr; }
  else if (a == "right") { manPWM_L =  ptr; manPWM_R = -ptr; }
  else                   { manPWM_L = 0;    manPWM_R = 0; }
  webServer.send(200, "text/plain", "OK");
}

void setupWiFiPortal() {
  // Smart-Lock: matikan modem sleep & maksimalkan TX power (19.5 dBm)
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  WiFi.setHostname(WIFI_HOSTNAME);

  // Coba konek ke Hotspot HP selama 3 detik
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifiSsid, wifiPass);
  Serial.printf("[WIFI] Mencari hotspot '%s'", wifiSsid);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_TIMEOUT_MS) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    isApMode = false;
    WiFi.setSleep(false);
    MDNS.begin(WIFI_HOSTNAME);
    Serial.printf("[WIFI-STA] Terhubung! Buka http://%s atau http://%s.local\n",
                  WiFi.localIP().toString().c_str(), WIFI_HOSTNAME);
  } else {
    // Jika hotspot tidak ada, kunci ke AP murni Channel 6 (bebas background scan!)
    isApMode = true;
    WiFi.disconnect(true);
    delay(50);
    WiFi.mode(WIFI_AP);
    WiFi.setSleep(false);
    WiFi.setTxPower(WIFI_POWER_19_5dBm);
    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS, WIFI_AP_CHANNEL);
    Serial.printf("[WIFI-AP] Smart-Lock AP '%s' (pw: %s, Ch %d) -> http://%s\n",
                  WIFI_AP_SSID, WIFI_AP_PASS, WIFI_AP_CHANNEL, WiFi.softAPIP().toString().c_str());
  }

  webServer.on("/",        HTTP_GET,  handleRoot);
  webServer.on("/status",  HTTP_GET,  handleStatus);
  webServer.on("/config",  HTTP_GET,  handleConfig);
  webServer.on("/set",     HTTP_POST, handleSet);
  webServer.on("/cmd",     HTTP_POST, handleCmd);
  webServer.on("/profile", HTTP_POST, handleProfile);
  webServer.on("/manual",  HTTP_POST, handleManual);
  webServer.enableDelay(false); // TCP_NODELAY agar tombol merespons instan
  webServer.begin();
  wifiOk = true;
}

void handleWiFiPortal() {
  if (wifiOk) {
    webServer.handleClient();
  }
}
