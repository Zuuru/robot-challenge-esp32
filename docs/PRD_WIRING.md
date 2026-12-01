# PRD: Spesifikasi Wiring & Perangkat Keras Robot Challenge Hybrid (Line + Wall Follower PID)

Berdasarkan implementasi firmware modular pada `firmware/robot_challenge_pid/robot_challenge_pid.ino`, dokumen ini merinci spesifikasi kebutuhan perangkat keras (*hardware*), pemetaan pin (*pinout*), distribusi daya, tata letak fisik sensor untuk misi dorong kotak & hindar obstacle 30 cm, serta prosedur kalibrasi dan verifikasi rangkaian berbasis **ESP32 (30-Pin)**.

---

## 1. Ringkasan Sistem (Hardware Overview)
Sistem ini adalah robot *Hybrid Line Follower & Wall Follower* berbasis **ESP32 DevKit V1 (30-pin)** dengan penggerak diferensial menggunakan **Driver Motor L298N**, navigasi garis menggunakan **3x Line Sensor Analog (ADC1)**, dan deteksi/susur obstacle 30 cm menggunakan **2x Sensor Ultrasonik HC-SR04** (Depan & Kiri).

### Daftar Komponen Utama (Bill of Materials - Wiring)
1. **Mikrokontroler:** ESP32 DevKit V1 (30-Pin)
2. **Driver Motor:** Modul L298N Dual H-Bridge
3. **Aktuator:** 2x Motor DC Gearbox (Kiri & Kanan) + Roda + *Caster Wheel*
4. **Sensor Garis:** 3x Sensor Garis IR Analog (misal TCRT5000 Analog / QTR-3A — Kiri, Tengah, Kanan)
5. **Sensor Jarak:** 2x Sensor Ultrasonik HC-SR04 (Posisi **Depan** & **Kiri**)
6. **Bumper Depan (Mekanis):** Penampang rata/pendorong kotak di bagian depan bawah sasis
7. **Catu Daya (Power Supply):** Baterai Li-Ion / Li-Po (7.4V – 12V, disarankan 2S 7.4V atau 3S 11.1V) + Saklar Utama
8. **Komponen Proteksi & Stabilitas (Disarankan):**
   - 2x Rangkaian Pembagi Tegangan (*Voltage Divider*: Resistor 1kΩ & 2kΩ) untuk pin `ECHO` kedua sensor HC-SR04 (konversi 5V ke 3.3V).
   - 1x Kapasitor Elektrolit 470µF – 1000µF (16V/25V) pada jalur `5V` dan `GND` dekat ESP32.
   - 2x Kapasitor Keramik 100nF (0.1µF) pada terminal masing-masing Motor DC.

---

## 2. Arsitektur & Diagram Koneksi (Wiring Diagram)

```mermaid
flowchart LR
    subgraph POWER["Catu Daya (Baterai 7.4V - 12V)"]
        BAT_POS["(+) Baterai"]
        BAT_GND["(-) GND Bersama (Common GND)"]
    end

    subgraph ESP32["ESP32 DevKit V1 (30-Pin)"]
        VIN["VIN / 5V"]
        V33["3V3 (Output 3.3V)"]
        EGND["GND"]
        
        subgraph P_MOTOR["Pin Kontrol Motor (PWM & Arah)"]
            GPIO14["GPIO 14 (ENA - PWM Kanan)"]
            GPIO27["GPIO 27 (IN1)"]
            GPIO26["GPIO 26 (IN2)"]
            GPIO13["GPIO 13 (ENB - PWM Kiri)"]
            GPIO25["GPIO 25 (IN3)"]
            GPIO33["GPIO 33 (IN4)"]
        end

        subgraph P_LINE["Pin 3x Line Sensor Analog (ADC1 - Sesuai v41)"]
            GPIO32["GPIO 32 (LINE_KIRI_A0)"]
            GPIO34["GPIO 34 (LINE_TENGAH_A0)"]
            GPIO35["GPIO 35 (LINE_KANAN_A0)"]
        end

        subgraph P_US["Pin 2x Sensor Ultrasonik"]
            GPIO5["GPIO 5 (TRIG_DEPAN)"]
            GPIO18["GPIO 18 (ECHO_DEPAN)"]
            GPIO19["GPIO 19 (TRIG_KIRI)"]
            GPIO21["GPIO 21 (ECHO_KIRI)"]
        end
    end

    subgraph L298N["Driver Motor L298N"]
        L_12V["12V / VMS"]
        L_GND["GND"]
        L_5V["5V Output (Regulator)"]
        L_ENA["ENA"]
        L_IN1["IN1"]
        L_IN2["IN2"]
        L_ENB["ENB"]
        L_IN3["IN3"]
        L_IN4["IN4"]
        OUT_R["OUT1 & OUT2"]
        OUT_L["OUT3 & OUT4"]
    end

    subgraph MOTORS["Motor DC"]
        M_KANAN["Motor Kanan"]
        M_KIRI["Motor Kiri"]
    end

    subgraph LINESENS["3x Modul Line Sensor Analog"]
        LS_L["Line Sensor Kiri (AO)"]
        LS_C["Line Sensor Tengah (AO)"]
        LS_R["Line Sensor Kanan (AO)"]
    end

    subgraph SENSORS["2x Sensor HC-SR04"]
        US_D["HC-SR04 Depan"]
        US_L["HC-SR04 Kiri"]
    end

    %% Power Routing
    BAT_POS --> L_12V
    BAT_GND --> L_GND
    BAT_GND --> EGND
    L_5V --> VIN
    L_5V --> US_D & US_L
    V33 --> LS_L & LS_C & LS_R

    %% Motor Control Routing
    GPIO14 --> L_ENA
    GPIO27 --> L_IN1
    GPIO26 --> L_IN2
    GPIO13 --> L_ENB
    GPIO25 --> L_IN3
    GPIO33 --> L_IN4

    OUT_R --> M_KANAN
    OUT_L --> M_KIRI

    %% Analog Line Sensor Routing
    LS_L --> GPIO32
    LS_C --> GPIO34
    LS_R --> GPIO35

    %% Ultrasonic Routing
    GPIO5 --> US_D
    US_D --> GPIO18
    GPIO19 --> US_L
    US_L --> GPIO21
```

---

## 3. Tabel Pemetaan Pin (Pin Mapping Specification)

### A. Wiring ESP32 ke Driver Motor L298N
> **Penting:** Cabut *jumper* `ENA` dan `ENB` pada modul L298N, lalu hubungkan pin `ENA` dan `ENB` langsung ke pin GPIO ESP32 untuk kontrol kecepatan PWM (`1000 Hz`, resolusi `8-bit`).

| Fungsi | Pin ESP32 | Pin L298N | Jenis Sinyal | Keterangan Logika Software (`robot_challenge_pid.ino`) |
| :--- | :---: | :---: | :---: | :--- |
| **PWM Motor Kanan** | `GPIO 14` | `ENA` | Output PWM | Kecepatan Motor Kanan (`PWM_CHANNEL_KANAN = 8`, 1000 Hz) |
| **Arah Kanan 1** | `GPIO 27` | `IN1` | Digital Output | Maju = `LOW`, Mundur = `HIGH` |
| **Arah Kanan 2** | `GPIO 26` | `IN2` | Digital Output | Maju = `HIGH`, Mundur = `LOW` |
| **PWM Motor Kiri** | `GPIO 13` | `ENB` | Output PWM | Kecepatan Motor Kiri (`PWM_CHANNEL_KIRI = 9`, 1000 Hz) |
| **Arah Kiri 1** | `GPIO 25` | `IN3` | Digital Output | Maju = `LOW`, Mundur = `HIGH` |
| **Arah Kiri 2** | `GPIO 33` | `IN4` | Digital Output | Maju = `HIGH`, Mundur = `LOW` |

### B. Wiring Output L298N ke Motor DC
* Saat diperintah **MAJU**, kode mengatur `IN1 = LOW, IN2 = HIGH` (Kanan) dan `IN3 = LOW, IN4 = HIGH` (Kiri).
* Saat diperintah **MUNDUR** (Hitungan Ganjil) atau **PUTAR 180°** (Hitungan Genap), logika `IN` dibalik secara otomatis oleh fungsi `setMotorSigned()`.
* Jika saat diuji salah satu roda berputar terbalik, **tukar posisi kabel (+) dan (-) motor tersebut** pada terminal `OUT1/OUT2` (Kanan) atau `OUT3/OUT4` (Kiri).

| Terminal L298N | Tujuan Koneksi | Keterangan |
| :---: | :--- | :--- |
| `OUT1` | Kutub (-) Motor Kanan | Aktif `LOW` saat bergerak maju (`IN1 = LOW`) |
| `OUT2` | Kutub (+) Motor Kanan | Aktif `HIGH` saat bergerak maju (`IN2 = HIGH`) |
| `OUT3` | Kutub (-) Motor Kiri | Aktif `LOW` saat bergerak maju (`IN3 = LOW`) |
| `OUT4` | Kutub (+) Motor Kiri | Aktif `HIGH` saat bergerak maju (`IN4 = HIGH`) |

---

### C. Wiring ESP32 ke 3x Line Sensor Analog (`analogRead` ADC1 — Identik `line_follower_v41.ino`)
> **Penting:** Urutan pin disamakan persis dengan `line_follower_v41.ino` (`Kiri = 32`, `Tengah = 34`, `Kanan = 35`). Ketiga pin ini berada pada blok **ADC1**, sehingga pembacaan *oversampling* 8x tetap akurat meskipun fitur WiFi Web Tuning App aktif.

| Posisi Line Sensor | Pin Modul IR | Pin ESP32 | Jenis Sinyal | Referensi Kode (`robot_challenge_pid.ino`) |
| :--- | :---: | :---: | :---: | :--- |
| **Line Sensor Kiri** | `VCC` | `3V3` (atau `5V` sesuai v41) | Power | Sesuai wiring eksisting robot v41 |
| | `AO` (Analog Out) | `GPIO 32` | Analog Input (ADC1_CH4) | `#define LINE_KIRI_A0 32` |
| | `GND` | `GND` | Ground | Common Ground |
| **Line Sensor Tengah** | `VCC` | `3V3` (atau `5V` sesuai v41) | Power | Sensor poros tengah (`MODE_TENGAH` & `LURUS_RATA`) |
| | `AO` (Analog Out) | `GPIO 34` | Analog Input (ADC1_CH6) | `#define LINE_TENGAH_A0 34` |
| | `GND` | `GND` | Ground | Common Ground |
| **Line Sensor Kanan** | `VCC` | `3V3` (atau `5V` sesuai v41) | Power | Sensor tepi kanan & deteksi palang hitam 3 sensor |
| | `AO` (Analog Out) | `GPIO 35` | Analog Input (ADC1_CH7) | `#define LINE_KANAN_A0 35` |
| | `GND` | `GND` | Ground | Common Ground |

*(Catatan: Pin `DO` pada modul sensor garis dibiarkan kosong/tidak dihubungkan karena kita membaca pin `AO` secara kontinu menggunakan algoritma Weighted Centroid PID).*

---

### D. Wiring ESP32 ke 2x Sensor Ultrasonik HC-SR04 (Depan & Kiri)
Kedua sensor ultrasonik ditempatkan di **Depan** dan **Kiri**:
* **US Depan:** Mendeteksi **Wall/Obstacle Merah 30 cm** (`batasDepanWall = 18.0 cm`) untuk memicu manuver belok kanan awal.
* **US Kiri:** Menjaga jarak stabil ke sisi Wall Merah 30 cm menggunakan **PID Wall Follower** (`setpointWall = 12.0 cm`), baik saat melewati sisi atas obstacle (Rute Biru berangkat) maupun sisi bawah obstacle (Rute Merah pulang).

| Posisi Sensor | Pin HC-SR04 | Pin ESP32 | Jenis Sinyal | Referensi Kode (`robot_challenge_pid.ino`) |
| :--- | :---: | :---: | :---: | :--- |
| **Sensor Depan** | `VCC` | `5V / VIN` | Power 5V | Wajib 5V agar pantulan ultrasonik stabil |
| | `TRIG` | `GPIO 5` | Digital Output | `#define TRIG_DEPAN 5` |
| | `ECHO` | `GPIO 18` | Digital Input | `#define ECHO_DEPAN 18` |
| | `GND` | `GND` | Ground | Common Ground |
| **Sensor Kiri** | `VCC` | `5V / VIN` | Power 5V | Sensor utama Wall Following PID obstacle 30cm |
| | `TRIG` | `GPIO 19` | Digital Output | `#define TRIG_KIRI 19` |
| | `ECHO` | `GPIO 21` | Digital Input | `#define ECHO_KIRI 21` |
| | `GND` | `GND` | Ground | Common Ground |

---

### E. Wiring Distribusi Daya (Power Distribution)

| Sumber / Pin Asal | Tujuan Koneksi | Tegangan | Catatan Teknis |
| :--- | :--- | :---: | :--- |
| **Baterai (+)** | Saklar Utama -> Terminal `12V / VMS` L298N | 7.4V – 12V | Jangan melebihi 12V agar regulator 5V L298N tidak panas berlebih |
| **Baterai (-)** | Terminal `GND` L298N & Pin `GND` ESP32 | 0V (GND) | **Wajib Common Ground** (seluruh GND menyatu) |
| **Terminal `5V` L298N** | Pin `VIN` (atau `5V`) ESP32 & `VCC` 2x HC-SR04 | 5.0V | *Jumper* regulator `5V_EN` pada L298N harus **terpasang** |
| **Pin `3V3` ESP32** | Pin `VCC` pada 3x Modul Line Sensor Analog | 3.3V | Menjaga sinyal `AO` tetap di rentang `0 – 3.3V` sesuai ADC ESP32 |

---

## 4. Persyaratan Elektrikal & Tata Letak Mekanis (Challenge Specific)

### 1. Tinggi Pemasangan Sensor Ultrasonik vs Kotak Objek
* **US Depan (`GPIO 5/18`)** dipasang menghadap lurus ke depan ($0^\circ$) pada ketinggian **di atas tinggi kotak yang didorong**, namun **lebih rendah dari tinggi Wall Merah 30 cm**.
* Dengan posisi ini, saat robot mendorong Kotak 1 dan Kotak 2 di jalur garis, `US Depan` tidak terhalang kotak (tetap lurus mendorong kotak dengan Line PID), tetapi langsung mendeteksi Wall Merah 30 cm untuk menghindar.
* **US Kiri (`GPIO 19/21`)** dipasang di sisi kiri depan menghadap tegak lurus ke kiri ($90^\circ$) atau serong sedikit ke depan ($\approx 5^\circ$).

### 2. Jarak & Kerapatan 3x Line Sensor Analog
* Pasang ketiga sensor menghadap ke bawah di bagian depan bawah sasis (di belakang sedikit dari bumper pendorong kotak) dengan ketinggian ideal **3 mm – 6 mm** dari permukaan lantai arena.
* Jarak antar sensor (Kiri – Tengah – Kanan): sesuaikan sekitar **1.2 cm – 1.8 cm** per sensor (sedikit lebih lebar dari tebal lakban garis hitam, namun ketiganya pasti terkena hitam bersamaan saat melintasi **palang hitam tegak lurus `|`** di depan kotak).

### 3. Proteksi Tegangan Pin ECHO HC-SR04 (5V ke 3.3V)
* Gunakan *voltage divider* pada jalur `ECHO_DEPAN` (`GPIO 18`) dan `ECHO_KIRI` (`GPIO 21`):
  ```text
  [Pin ECHO HC-SR04] --- [Resistor 1kΩ] ---+--- [Pin GPIO ESP32 (18 / 21)]
                                           |
                                    [Resistor 2kΩ]
                                           |
                                         [GND]
  ```

---

## 5. Prosedur Kalibrasi & Tuning via Web UI Terpadu

1. **Buka Web UI Tuning di Browser HP / Laptop:**
   * **Via Hotspot HP:** Nyalakan hotspot sesuai konfigurasi di `config.h` (`KucingGanas`), lalu buka `http://robot.local`.
   * **Tanpa Hotspot (AP Smart-Lock Channel 6):** Sambungkan WiFi ke **`RobotChallenge-ESP32`** (password: **`12345678`**) lalu buka **`http://192.168.4.1`**.
2. **Kalibrasi Sensor Garis 6 Detik (Otomatis Impor `lf14` / Kalibrasi Ulang):**
   * Firmware secara otomatis mengimpor kalibrasi terakhir dari memori `line_follower_v41` (`lf14`).
   * Untuk kalibrasi ulang di arena baru: pada Tab **1. Awal & Lurus** klik **① Kalibrasi Garis (6d)** (atau tekan `n` di Serial Monitor), lalu geser ujung depan robot ke kiri-kanan melewati **garis hitam** dan **lantai putih** selama 6 detik.
3. **Setel Keseimbangan Lurus (`② Tes Jalan Lurus 2d`):**
   * Taruh robot di lantai kosong tanpa garis, klik **② Tes Jalan Lurus (2d)** (atau tekan `t`).
   * Jika robot menyerong ke **kanan**, naikkan **Balans (+)**; jika menyerong ke **kiri**, turunkan **Balans (-)**, lalu klik **💾 Simpan Permanen ke Robot**.
4. **Verifikasi Palang Ganjil & Genap:**
   * Letakkan ketiga sensor di atas garis palang hitam `|`: pastikan ketiganya menyala kuning (`> 60%`) di aplikasi.
   * Pada deteksi palang ke-1 (**Ganjil**): robot mendorong sebentar (`Push`), **Mundur** lurus, lalu belok kiri masuk cabang atas (+ rem aktif `REM_MS`).
   * Pada deteksi palang ke-2 (**Genap**): robot mendorong sebentar (`Push`), mundur pengaman singkat, lalu **Memutar 180°** kembali ke jalur merah hingga berhenti otomatis di titik **Finish**.
