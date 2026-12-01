# Robot Mobil Challenge (ESP32 Hybrid Line + Wall Follower PID)

Repositori firmware dan dokumentasi perangkat keras untuk **Robot Mobil Otonom Berbasis ESP32** yang menyelesaikan lintasan *Hybrid Line Follower + Wall Follower* dengan misi dorong 2 kotak, deteksi palang hitam Ganjil/Genap, dan penghindaran obstacle merah 30 cm.

---

## Fitur Utama

- **Mesin Stabilitas Garis (`v41/v42`):** Oversampling ADC 8x, *deadband* 18%, `LURUS_RATA` (kunci lurus saat sensor tengah hitam), poros sensor tengah (`MODE_TENGAH`), *slew-rate* asimetris, dan **Rem Aktif L298N (`80 ms`)** saat keluar tikungan tajam.
- **Wall Follower PID Obstacle 30 cm:** Menghindari dinding/obstacle merah 30 cm secara otomatis saat berangkat (lewat sisi atas) maupun pulang (lewat sisi bawah) menggunakan 2 sensor ultrasonik (`Depan` & `Kiri`).
- **Logika Misi Kotak Ganjil / Genap:**
  - **Hitungan Ganjil (`#1`):** Dorong Kotak 1 masuk area target → Mundur lurus → Belok kiri masuk cabang jalur atas.
  - **Hitungan Genap (`#2`):** Dorong Kotak 2 masuk area target → Mundur aman sedikit → Putar balik `180°` → Pulang ke rute merah hingga berhenti otomatis di titik **Finish**.
- **Smart-Lock WiFi (`19.5 dBm`, Bebas Putus Jarak Jauh):** Otomatis mengunci ke Hotspot HP atau AP murni `RobotChallenge-ESP32` (Channel 6) tanpa *background scanning* & tanpa *modem sleep*.
- **Web UI Tuning Terpadu:** Dilengkapi Wizard Persiapan 2 Langkah, keterangan bahasa awam di setiap slider, Panduan Gejala kontekstual, Slot Profil `A/B/C`, dan D-Pad Manual.

---

## Struktur Repositori

```text
.
├── README.md                              # Dokumentasi utama repositori
├── .gitignore                             # Filter file build sementara
├── docs/
│   ├── PRD_WIRING.md                      # Spesifikasi wiring, pinout ESP32 & proteksi elektrikal
│   └── PANDUAN_TUNING.md                  # Panduan kalibrasi & tabel solusi gejala di lapangan
├── firmware/
│   └── robot_challenge_pid/               # Buka robot_challenge_pid.ino di Arduino IDE
│       ├── robot_challenge_pid.ino        # Entry point (setup & loop)
│       ├── config.h                       # Definisi pin GPIO & konstanta default
│       ├── robot_state.h / .cpp           # Struct state misi & variabel konfigurasi
│       ├── motor_driver.h / .cpp          # Driver PWM L298N, trim balans & rem aktif
│       ├── sensors.h / .cpp               # 3x TCRT5000 Analog (AO) & 2x HC-SR04
│       ├── line_follower.h / .cpp         # Mesin stabilitas garis PD + mode TIKUN
│       ├── wall_follower.h / .cpp         # Kontrol PID susur dinding 30 cm
│       ├── mission_fsm.h / .cpp           # Finite State Machine misi lengkap
│       ├── storage_nvs.h / .cpp           # Penyimpanan NVS Flash & Profil A/B/C
│       ├── serial_cli.h / .cpp            # Perintah cepat Serial Monitor (115200 baud)
│       ├── wifi_portal.h / .cpp           # Smart-Lock WiFi & REST API ringan
│       └── web_ui.h                       # Antarmuka Web UI terpadu
└── legacy/
    └── wall_follower_pid/
        └── wall_follower_pid.ino          # Arsip kode wall follower awal
```

---

## Ringkasan Pinout ESP32 (30-Pin)

| Komponen | Pin Modul | Pin ESP32 | Keterangan |
| :--- | :--- | :---: | :--- |
| **Motor Kanan (L298N)** | `ENA`, `IN1`, `IN2` | `GPIO 14`, `27`, `26` | PWM 1000 Hz, 8-bit |
| **Motor Kiri (L298N)** | `ENB`, `IN3`, `IN4` | `GPIO 13`, `25`, `33` | PWM 1000 Hz, 8-bit |
| **Line Sensor Kiri** | `AO` | `GPIO 32` | ADC1_CH4 (Aman bersama WiFi) |
| **Line Sensor Tengah** | `AO` | `GPIO 34` | ADC1_CH6 (Input Only) |
| **Line Sensor Kanan** | `AO` | `GPIO 35` | ADC1_CH7 (Input Only) |
| **Ultrasonik Depan** | `TRIG`, `ECHO` | `GPIO 5`, `18` | Deteksi Wall Merah 30 cm |
| **Ultrasonik Kiri** | `TRIG`, `ECHO` | `GPIO 19`, `21` | PID susur Wall Merah 30 cm |

Detail skema kabel, *voltage divider*, dan distribusi daya tersedia di [docs/PRD_WIRING.md](docs/PRD_WIRING.md).

---

## Cara Upload & Menjalankan

1. **Buka di Arduino IDE:** Buka file `firmware/robot_challenge_pid/robot_challenge_pid.ino`. Semua file `.h` dan `.cpp` akan muncul otomatis sebagai tab.
2. **Pilih Board:** `ESP32 Dev Module` (ESP32 Arduino Core 2.x atau 3.x didukung penuh), lalu klik **Upload**.
3. **Koneksi ke Web Tuning:**
   - **Via Hotspot HP:** Nyalakan hotspot bernama `KucingGanas` (pass: `kucing22`, dapat diubah di `config.h`), lalu buka `http://robot.local` di browser.
   - **Tanpa Hotspot (AP Langsung):** Hubungkan WiFi HP/Laptop ke **`RobotChallenge-ESP32`** (password: **`12345678`**), lalu buka **`http://192.168.4.1`**.
4. **Persiapan Sebelum Start:**
   - Di Tab **1. Awal & Lurus**, jalankan **① Kalibrasi Garis (6d)** lalu **② Tes Jalan Lurus (2d)** untuk menyetel *Balans*.
   - Klik **💾 Simpan Permanen ke Robot**, letakkan robot di titik Start, lalu tekan **START**.
   - Panduan lengkap mengatasi kendala di arena dapat dibaca di [docs/PANDUAN_TUNING.md](docs/PANDUAN_TUNING.md).
