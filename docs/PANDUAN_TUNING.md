# Panduan Kalibrasi & Tuning Robot Challenge (7-Zone Wide Array 7 cm)

Dokumen ini menjelaskan cara kerja **Observer 7-Zona + Counter-Steer PD** untuk susunan 3 sensor renggang (`a __1.6cm__ b __1.5cm__ c`, bentang `7 cm` di atas garis hitam `2 cm`) serta solusi cepat saat uji coba di arena.

---

## 1. Memahami Indikator 7 Zona di Web UI

Karena jarak antar mata sensor (`~2,85 cm`) lebih lebar dari garis hitam (`2,0 cm`), robot melacak **7 zona posisi nyata**:

| Badge Status di Web UI | Posisi Garis (`posCm`) | Aksi Kemudi Robot |
| :--- | :---: | :--- |
| **`TENGAH (0.0cm)`** | `-0,8` s/d `+0,8 cm` | Luncur lurus stabil + pulsa *Counter-Steer* (`Kd`) saat baru masuk dari celah |
| **`CELAH KIRI (-1.4cm)`** | `-1,45 cm` (`[0,0,0]`) | Garis ada di celah `a__b` (1,6 cm) → belok kiri halus tanpa mematikan roda |
| **`CELAH KANAN (+1.4cm)`**| `+1,40 cm` (`[0,0,0]`) | Garis ada di celah `b__c` (1,5 cm) → belok kanan halus tanpa mematikan roda |
| **`TEPI KIRI (-2.9cm)`** | `-2,1` s/d `-2,9 cm` | Sensor `a` kena hitam → lengkung kiri proporsional dua roda maju |
| **`TEPI KANAN (+2.8cm)`** | `+2,0` s/d `+2,8 cm` | Sensor `c` kena hitam → lengkung kanan proporsional dua roda maju |
| **`TIKUNG TAJAM KIRI/KANAN`** | `< -3,6` / `> +3,5 cm` | Garis keluar sisi luar `a`/`c` → **0 ms langsung pivot tajam** (roda luar maju + roda dalam mundur aktif) |
| **`REM AWAL TEPI`** | `±2,85 cm` | Sensor luar menangkap garis lebih dulu saat keluar tikungan → rem awal pencegah bablas |
| **`CARI JALUR / SAPU BALIK`** | `[0,0,0]` lepas jauh | *Eco Pulse-and-Coast* (85ms ON / 115–165ms OFF, hemat baterai ~55–65%) menyapu ke arah terakhir → seberang → maju tipis **tanpa pernah mati STOP otomatis** |

*(Catatan: Saat baru dinyalakan, robot berada di mode **STOP** agar hemat baterai. Tekan **START** di Web UI atau `[Spasi]` di Serial untuk mulai jalan).*

---

## 2. Urutan Persiapan Wajib (Sebelum Run Penuh)

1. **Kalibrasi Sensor Garis (`① Kalibrasi Garis 6d`):**
   - Klik tombol kalibrasi, lalu geser ujung depan robot ke kiri-kanan melintasi **garis hitam** dan **lantai putih** secara merata selama 6 detik.
   - Hasil yang benar: saat di lantai putih bar sensor menunjuk **`0% (PUTIH)`**, dan saat tepat di garis hitam menunjuk **`80%–100% (GARIS HITAM)`**.
2. **Kalibrasi Lurus Motor (`② Tes Jalan Lurus 2d`):**
   - Letakkan robot di lantai putih kosong (tanpa garis), klik tes lurus 2 detik:
     - Jika **menyerong ke KANAN** → Naikkan **Balans** (`+0.01` s/d `+0.03`).
     - Jika **menyerong ke KIRI** → Turunkan **Balans** (`-0.01` s/d `-0.03`).
3. **Simpan Permanen:** Klik tombol **💾 Simpan Permanen ke Robot**.

---

## 3. Kamus Diagnosa Gejala & Solusi Cepat

| Gejala Robot di Arena | Penyebab Utama | Solusi di Web UI |
| :--- | :--- | :--- |
| **Masih memantul kiri-kanan (`a ↔ c`) di jalan lurus** | Tarikan `Kp` terlalu kuat atau balas-setir `Kd` kurang besar untuk poros depan/tengah | Turunkan **Kp** ke `0.45–0.55`, dan naikkan **Balas-Setir (`Kd`)** ke `1.15–1.35` agar sudut bodi diluruskan tepat saat masuk tengah `b`. |
| **Keluar dari tikungan U/C langsung goyang atau kebablasan** | Sisa momentum putar bodi saat keluar tikungan tajam | Naikkan **Lama Rem Penahan Keluar Tikung (`REM_MS`)** di Tab 2 dari `80` ke `100–130 ms` (otomatis memperkuat *Early Brake* di sensor tepi). |
| **Melebar / telat belok di tikungan huruf U atau C** | Kecepatan dasar terlalu kencang atau roda dalam kurang menahan | Turunkan **Kecepatan Roda Luar** (`0.75`), atau naikkan **Tarikan Mundur Roda Dalam** ke `0.15–0.25`. |
| **Kotak 1 / 2 berhenti sebelum masuk arena target** | Dorongan ekstra terlalu singkat setelah 3 sensor kena palang hitam | Naikkan **Dorong Ekstra Masuk Kotak** di Tab 3 (`+40` s/d `+80 ms`). |
| **Putar 180° pada hitungan Genap kurang / kelebihan** | Gesekan ban berbeda di lantai arena | Gunakan **🔄 Uji Putar 180°** di Tab 3, lalu sesuaikan **Skala Putar 180°** (`MS_DER_KANAN`). |
| **Menyerempet sudut Wall Merah 30 cm** | Sensor depan terlambat mendeteksi atau jarak susur terlalu dekat | Naikkan **Jarak Mulai Belok Depan** (`20–22 cm`) atau **Jarak Aman Sisi Kiri** (`13–14 cm`). |
