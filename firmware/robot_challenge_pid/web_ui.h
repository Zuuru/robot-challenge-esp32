#ifndef WEB_UI_H
#define WEB_UI_H

#include <Arduino.h>

const char PAGE_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="id"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>Robot Challenge Studio</title>
<style>
  :root{--bg:#0f1116;--sf:#171a21;--sf2:#1f242f;--bd:#2a303d;--tx:#f3f4f6;--mt:#94a3b8;--ac:#3b82f6;--ok:#22c55e;--no:#ef4444;--wn:#f59e0b}
  *{box-sizing:border-box;font-family:system-ui,-apple-system,sans-serif;-webkit-tap-highlight-color:transparent}
  body{margin:0;padding:12px;background:var(--bg);color:var(--tx);font-size:13px}
  .wrap{max-width:460px;margin:0 auto;display:flex;flex-direction:column;gap:9px;padding-bottom:28px}
  .hd{display:flex;justify-content:space-between;align-items:center;gap:8px;padding-bottom:9px;border-bottom:1px solid var(--bd)}
  .title{display:flex;align-items:center;gap:6px;font-weight:700;font-size:15px}
  .dot{width:9px;height:9px;border-radius:50%;background:var(--no)}
  .dot.on{background:var(--ok)}
  .pill{font-size:11px;font-weight:700;padding:2px 8px;border-radius:999px;background:var(--sf);border:1px solid var(--bd);color:var(--ac)}
  .pill.sig{color:var(--ok)}
  .mono{font-family:ui-monospace,SFMono-Regular,monospace;font-variant-numeric:tabular-nums}
  .sub{font-size:11.5px;color:var(--mt);margin-top:2px;line-height:1.4}
  .sub b{color:var(--tx)}
  .opt-note{background:var(--bg);border-left:3px solid var(--ac);border-radius:0 7px 7px 0;padding:6px 8px;margin-top:6px;font-size:11.2px;color:var(--mt);line-height:1.45}
  .opt-note b{color:var(--tx)}
  .opt-note.ok{border-left-color:var(--ok)}
  .opt-note.wn{border-left-color:var(--wn)}
  .btn-run{border:0;border-radius:9px;padding:10px 16px;font-size:13px;font-weight:700;color:#fff;cursor:pointer;background:var(--ok);min-width:84px}
  .btn-run.stop{background:var(--no)}
  .btn-run:disabled,.btn:disabled{opacity:.5;cursor:not-allowed}
  .grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px}
  .grid3{display:grid;grid-template-columns:1fr 1fr 1fr;gap:7px}
  .card{background:var(--sf);border:1px solid var(--bd);border-radius:10px;padding:10px 11px}
  .row{display:flex;justify-content:space-between;align-items:center;gap:6px}
  .lbl{font-weight:600;font-size:12.5px}
  .val{font-weight:700;font-size:13px;color:var(--ac)}
  .bar-bg{height:6px;background:var(--bd);border-radius:99px;margin-top:6px;overflow:hidden}
  .bar{height:100%;background:var(--ac);transition:width .12s}
  .bar.blk{background:var(--wn)}
  .tabs{display:grid;grid-template-columns:repeat(4,1fr);background:var(--sf);border:1px solid var(--bd);border-radius:10px;padding:3px;gap:3px}
  .tab{border:0;background:transparent;color:var(--mt);padding:8px 2px;border-radius:7px;font-size:11.5px;font-weight:700;cursor:pointer}
  .tab.act{background:var(--ac);color:#fff}
  .ctrl{display:flex;flex-direction:column;gap:8px}
  .hide{display:none!important}
  .step{display:flex;align-items:center;gap:6px}
  .step button{width:30px;height:28px;border-radius:7px;border:1px solid var(--bd);background:var(--sf2);color:#fff;font-weight:700;font-size:15px;cursor:pointer}
  .step span{min-width:44px;text-align:center;font-weight:700}
  input[type=range]{width:100%;margin:7px 0 2px;accent-color:var(--ac);height:5px}
  .btn{border:1px solid var(--bd);border-radius:8px;padding:9px 10px;background:var(--sf2);color:var(--tx);font-weight:600;font-size:12px;cursor:pointer}
  .btn.pri{background:var(--ac);border-color:var(--ac);color:#fff}
  .btn.wrn{background:var(--wn);border-color:var(--wn);color:#111;font-weight:700}
  .btn.no{border-color:#7f1d1d;color:#fca5a5}
  .wiz{display:grid;grid-template-columns:1fr 1fr;gap:7px}
  .chk{display:flex;align-items:flex-start;gap:8px;font-size:12px;margin-top:8px;cursor:pointer;line-height:1.35}
  .actbar{display:grid;grid-template-columns:1.3fr 1fr;gap:8px}
  .toast{position:fixed;bottom:14px;left:50%;transform:translateX(-50%);background:#1e293b;border:1px solid var(--ac);color:#fff;padding:7px 14px;border-radius:999px;font-size:12px;font-weight:600;opacity:0;pointer-events:none;transition:opacity .18s;z-index:50;white-space:nowrap}
  .toast.show{opacity:1}
  details{background:var(--sf);border:1px solid var(--bd);border-radius:10px;padding:9px 11px}
  summary{cursor:pointer;font-weight:700;font-size:12px;color:var(--wn);list-style:none;display:flex;justify-content:space-between;align-items:center}
  summary::-webkit-details-marker{display:none}
  .guide{margin:8px 0 0;padding-left:16px;color:var(--mt);font-size:12px;line-height:1.5}
  .guide b{color:var(--tx)}
  .dpad{display:grid;grid-template-columns:repeat(3,64px);gap:7px;justify-content:center;margin:8px 0}
  .gbtn{height:50px;border:1px solid var(--bd);background:var(--sf2);color:#fff;border-radius:10px;font-size:18px;font-weight:700;cursor:pointer;user-select:none;touch-action:none}
  .gbtn:active,.gbtn.on{background:var(--ac)}
  .info-btn{width:30px;height:30px;border-radius:50%;border:1px solid var(--ac);background:#1d4ed822;color:#93c5fd;font-weight:800;font-size:14px;cursor:pointer;display:inline-flex;align-items:center;justify-content:center;flex-shrink:0}
  .modal{position:fixed;inset:0;background:rgba(10,12,18,.88);z-index:80;display:none;align-items:center;justify-content:center;padding:14px}
  .modal.open{display:flex}
  .mbox{background:var(--sf);border:1px solid var(--bd);border-radius:14px;max-width:440px;width:100%;max-height:85vh;overflow-y:auto;padding:14px;display:flex;flex-direction:column;gap:10px}
  .mhd{display:flex;justify-content:space-between;align-items:center;padding-bottom:8px;border-bottom:1px solid var(--bd)}
  .msec{background:var(--bg);border:1px solid var(--bd);border-radius:9px;padding:9px 11px}
  .msec b{color:var(--tx)}
</style></head><body><div class="wrap">

  <!-- HEADER STATUS & KONEKSI -->
  <div class="hd">
    <div>
      <div class="title">
        <span id="dot" class="dot"></span>Robot Challenge
        <span id="bSt" class="pill mono">SIAP</span>
        <span id="bSig" class="pill sig mono">-- ms</span>
      </div>
      <div class="sub mono">Kotak:#<b id="vHit">0</b>/2 · Wall:#<b id="vObs">0</b>/2 · PWM:<span id="pL">0</span>/<span id="pR">0</span></div>
    </div>
    <div style="display:flex;align-items:center;gap:7px">
      <button class="info-btn" onclick="openInfo(true)" title="Panduan Tuning">i</button>
      <button id="btnRun" class="btn-run" onclick="cmd('toggle')">START</button>
    </div>
  </div>

  <!-- KARTU STATUS GARIS & ULTRASONIK -->
  <div class="grid3">
    <div class="card">
      <div class="row"><span class="lbl">Kiri</span><span id="g0" class="val mono">0%</span></div>
      <div class="bar-bg"><div id="b0" class="bar" style="width:0%"></div></div>
      <div class="sub" id="t0">PUTIH</div>
    </div>
    <div class="card">
      <div class="row"><span class="lbl">Tengah</span><span id="g1" class="val mono">0%</span></div>
      <div class="bar-bg"><div id="b1" class="bar" style="width:0%"></div></div>
      <div class="sub" id="t1">PUTIH</div>
    </div>
    <div class="card">
      <div class="row"><span class="lbl">Kanan</span><span id="g2" class="val mono">0%</span></div>
      <div class="bar-bg"><div id="b2" class="bar" style="width:0%"></div></div>
      <div class="sub" id="t2">PUTIH</div>
    </div>
  </div>

  <div class="grid2">
    <div class="card"><div class="row"><span class="lbl">Sensor Depan</span><span id="vUD" class="val mono">-</span></div></div>
    <div class="card"><div class="row"><span class="lbl">Sensor Kiri (Off)</span><span id="vUK" class="val mono" style="color:var(--mt)">BYPASS</span></div></div>
  </div>

  <details>
    <summary style="color:var(--ac);font-weight:600">📖 Cara Membaca Angka Sensor di Atas (Klik untuk buka) <span>▾</span></summary>
    <ul class="guide">
      <li><b>Kiri / Tengah / Kanan (0%–100%):</b> Seberapa gelap lantai di bawah sensor. <b>0%–15% = Putih</b>, <b>&gt;60% (kuning) = Garis Hitam</b>.</li>
      <li><b>Sensor Depan:</b> Jarak hidung mobil ke dinding/box di depan. <b>LAPANG</b> berarti tidak ada halangan dekat.</li>
      <li><b>PWM (Kiri/Kanan):</b> Tenaga putaran motor saat ini (positif = maju, negatif = mundur, 0 = diam).</li>
      <li><b>Kotak &amp; Wall (#0/2):</b> Penghitung kotak yang sudah didorong dan wall 30cm yang dilewati. Klik <b>↺ Ulang Misi (0)</b> untuk mengulang hitungan dari 0.</li>
    </ul>
  </details>

  <div class="row">
    <span id="msgBar" class="sub" style="color:var(--wn);flex:1">Menghubungkan ke ESP32...</span>
    <button class="btn" style="padding:5px 10px;font-size:11.5px" onclick="cmd('rmisi')">↺ Ulang Misi (0)</button>
  </div>

  <!-- NAVIGASI 4 TAB -->
  <div class="tabs">
    <button id="tb1" class="tab act" onclick="tab(1)">1. Awal & Lurus</button>
    <button id="tb2" class="tab" onclick="tab(2)">2. Tikungan</button>
    <button id="tb3" class="tab" onclick="tab(3)">3. Misi & Wall</button>
    <button id="tb4" class="tab" onclick="tab(4)">4. Profil/Manual</button>
  </div>

  <!-- TAB 1: WIZARD PERSIAPAN & LURUS STABIL -->
  <div id="pn1" class="ctrl">
    <div class="card" style="border-color:#3b82f655">
      <div class="lbl" style="margin-bottom:6px">🧭 Langkah Persiapan Wajib Sebelum Jalan</div>
      <div class="wiz">
        <button class="btn wrn" onclick="cmd('cal')">① Kalibrasi Garis (6d)</button>
        <button class="btn" onclick="cmd('teslurus')">② Tes Jalan Lurus (2d)</button>
      </div>
      <div class="opt-note wn">
        <b>① Kalibrasi Garis (6d):</b><br>
        • <b>📌 Dipakai ketika:</b> Baru menyalakan robot, pindah lokasi/cahaya lampu, atau ganti arena.<br>
        • <b>💡 Sebaiknya:</b> <b>Wajib dilakukan di awal!</b> Tekan lalu geser sensor depan bolak-balik di atas hitam &amp; putih selama 6 detik sampai Putih = <b>0%</b> dan Hitam = <b>&gt;80%</b>.<br><br>
        <b>② Tes Jalan Lurus (2d):</b><br>
        • <b>📌 Dipakai ketika:</b> Mobil di jalan lurus terasa selalu miring/condong ke satu sisi.<br>
        • <b>💡 Sebaiknya:</b> Taruh di lantai kosong tanpa garis lalu tekan. Jika serong kanan naikkan <b>Balans (+)</b>, jika serong kiri turunkan <b>Balans (-)</b>.
      </div>
    </div>

    <div class="card">
      <div class="row"><span class="lbl">Kecepatan Jalan</span><div class="step"><button onclick="step('pw',-0.01)">-</button><span id="l_pw" class="mono">0.30</span><button onclick="step('pw',0.01)">+</button></div></div>
      <input id="pw" type="range" min="0.20" max="0.55" step="0.01" oninput="sp('pw',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Baterai baru dicas penuh (mobil terlalu ngebut/bablas di tikungan) atau baterai mulai lemah (mobil terasa pelan/berat).<br>
        <b>💡 Sebaiknya:</b> Standar aman <b>0.30–0.36</b>. Turunkan ke <b>0.26–0.30</b> bila sering bablas di tikungan tajam; naikkan ke <b>0.38–0.44</b> hanya jika jalur sudah stabil.
      </div>
    </div>

    <div class="card">
      <div class="row"><span class="lbl">Keseimbangan Lurus (Balans)</span><div class="step"><button onclick="step('bal',-0.01)">-</button><span id="l_bal" class="mono">0.05</span><button onclick="step('bal',0.01)">+</button></div></div>
      <input id="bal" type="range" min="-0.25" max="0.25" step="0.01" oninput="sp('bal',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Saat diuji dengan tombol <b>② Tes Jalan Lurus</b> di lantai kosong, mobil melenceng sendiri ke kiri atau ke kanan.<br>
        <b>💡 Sebaiknya:</b> Jika serong ke <b>KANAN</b> naikkan <b>(+)</b> bertahap (+0.02); jika serong ke <b>KIRI</b> turunkan <b>(-)</b> sampai jalan lurus tanpa garis.
      </div>
    </div>

    <div class="card">
      <div class="row"><span class="lbl">Kekuatan Belok Garis (Kp)</span><div class="step"><button onclick="step('kp',-0.05)">-</button><span id="l_kp" class="mono">0.60</span><button onclick="step('kp',0.05)">+</button></div></div>
      <input id="kp" type="range" min="0.10" max="2.00" step="0.05" oninput="sp('kp',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Mobil mengayun/zigzag kiri-kanan di lurusan, atau kurang cepat berbelok saat garis bergeser ke sensor pinggir.<br>
        <b>💡 Sebaiknya:</b> Standar 7-Zona <b>0.55–0.60</b>. Turunkan ke <b>0.45–0.50</b> jika masih mengayun di lurusan; naikkan ke <b>0.70–0.85</b> jika kurang responsif di tikungan lengkung.
      </div>
    </div>

    <div class="card">
      <div class="row"><span class="lbl">Balas-Setir / Peredam Zigzag (Kd)</span><div class="step"><button onclick="step('kd',-0.05)">-</button><span id="l_kd" class="mono">1.05</span><button onclick="step('kd',0.05)">+</button></div></div>
      <input id="kd" type="range" min="0.00" max="2.50" step="0.05" oninput="sp('kd',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Mobil memantul kiri-kanan (sensor Kiri &harr; Kanan) setelah kembali ke Tengah, atau bodi bergetar halus.<br>
        <b>💡 Sebaiknya:</b> Standar 7-Zona <b>0.75–1.05</b>. Naikkan ke <b>1.15–1.35</b> jika masih memantul melewati garis tengah; turunkan jika setir terasa kaku/bergetar.
      </div>
    </div>

    <div class="card">
      <div class="row"><span class="lbl">Koreksi Dini Sensor Tengah (KT)</span><div class="step"><button onclick="step('kt',-0.05)">-</button><span id="l_kt" class="mono">0.45</span><button onclick="step('kt',0.05)">+</button></div></div>
      <input id="kt" type="range" min="0.00" max="1.00" step="0.05" oninput="sp('kt',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Garis masih di bawah sensor Tengah tetapi mulai bergeser ke celah kosong kiri/kanan (1,6 / 1,5 cm).<br>
        <b>💡 Sebaiknya:</b> Standar <b>0.45</b>. Turunkan ke <b>0.25–0.35</b> jika di lurusan masih terasa goyang; naikkan ke <b>0.55–0.65</b> agar posisi lebih cepat ditahan di tengah.
      </div>
      <label class="chk"><input type="checkbox" id="lr" checked onchange="sp('lr',this.checked?1:0)"> <span><b>Kunci Lurus Rata</b></span></label>
      <div class="opt-note ok">
        <b>📌 Dipakai ketika:</b> Menginginkan kedua roda berputar sama cepat saat mobil sudah tenang di tengah garis B.<br>
        <b>💡 Sebaiknya:</b> <b>Selalu centang (ON)</b> agar jalan lurus tidak terganggu koreksi kecil.
      </div>
      <label class="chk"><input type="checkbox" id="mt" checked onchange="sp('mt',this.checked?1:0)"> <span><b>Poros Sensor Tengah</b></span></label>
      <div class="opt-note ok">
        <b>📌 Dipakai ketika:</b> Ingin mengoreksi posisi lebih dini sebelum garis jatuh ke celah kosong antar sensor.<br>
        <b>💡 Sebaiknya:</b> <b>Selalu centang (ON)</b> untuk menjaga garis tetap di tengah sensor B.
      </div>
    </div>
  </div>

  <!-- TAB 2: TIKUNGAN & REM PENAHAN -->
  <div id="pn2" class="ctrl hide">
    <div class="card">
      <div class="row"><span class="lbl">Kecepatan Roda Luar Tikungan</span><div class="step"><button onclick="step('lu',-0.05)">-</button><span id="l_lu" class="mono">0.85</span><button onclick="step('lu',0.05)">+</button></div></div>
      <input id="lu" type="range" min="0.40" max="1.40" step="0.05" oninput="sp('lu',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Mobil melebar/meluncur terlalu kencang di tikungan tajam, atau terlalu lambat berputar di belokan 90°.<br>
        <b>💡 Sebaiknya:</b> Standar <b>0.85</b>. Turunkan ke <b>0.65–0.75</b> bila terlalu liar/bablas; naikkan ke <b>0.95–1.10</b> bila lambat berbelok.
      </div>
    </div>

    <div class="card">
      <div class="row"><span class="lbl">Tarikan Mundur Roda Dalam</span><div class="step"><button onclick="step('dl',-0.05)">-</button><span id="l_dl" class="mono">0.00</span><button onclick="step('dl',0.05)">+</button></div></div>
      <input id="dl" type="range" min="0.00" max="1.00" step="0.05" oninput="sp('dl',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Belokan U atau tikungan tajam masih terlalu lebar saat roda dalam hanya diam (`0.00`).<br>
        <b>💡 Sebaiknya:</b> Standar <b>0.00</b>. Naikkan ke <b>0.10–0.25</b> hanya jika belokan U kurang patah dan butuh putaran di tempat.
      </div>
    </div>

    <div class="card">
      <div class="row"><span class="lbl">Lama Rem Penahan Keluar Tikung (ms)</span><div class="step"><button onclick="step('rm',-10)">-</button><span id="l_rm" class="mono">80</span><button onclick="step('rm',10)">+</button></div></div>
      <input id="rm" type="range" min="0" max="240" step="10" oninput="sp('rm',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Keluar dari tikungan tajam bodi mobil masih kelewat jauh/goyang karena sisa putaran.<br>
        <b>💡 Sebaiknya:</b> Standar <b>80 ms</b>. Naikkan ke <b>100–130 ms</b> bila keluar tikungan kebablasan; turunkan ke <b>40–60 ms</b> bila rem terasa terlalu kasar.
      </div>
    </div>

    <div class="card">
      <div class="row"><span class="lbl">Faktor Tenaga Awal Roda Kanan</span><div class="step"><button onclick="step('mkf',-0.05)">-</button><span id="l_mkf" class="mono">1.00</span><button onclick="step('mkf',0.05)">+</button></div></div>
      <input id="mkf" type="range" min="0.60" max="1.40" step="0.05" oninput="sp('mkf',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Roda kanan sering macet/tidak berputar saat berjalan pelan atau saat baterai melemah.<br>
        <b>💡 Sebaiknya:</b> Biarkan <b>1.00</b> jika normal; naikkan ke <b>1.10–1.20</b> bila roda kanan terasa lebih berat dibanding roda kiri.
      </div>
    </div>
  </div>

  <!-- TAB 3: MISI KOTAK & WALL MERAH 30CM -->
  <div id="pn3" class="ctrl hide">
    <div class="card">
      <div class="lbl" style="margin-bottom:6px;color:var(--wn)">🧱 Pengaturan Hindar Wall Merah (30 cm)</div>
      <div class="sub" style="margin-bottom:8px">Trapesium US Depan (tanpa US Kiri): berangkat belok <b>KIRI</b> luar arena, balik belok <b>KANAN</b> luar arena.</div>
      <div class="row"><span class="lbl">Jarak Mulai Belok Depan (cm)</span><div class="step"><button onclick="step('bdp',-0.5)">-</button><span id="l_bdp" class="mono">18.0</span><button onclick="step('bdp',0.5)">+</button></div></div>
      <input id="bdp" type="range" min="10" max="32" step="0.5" oninput="sp('bdp',this.value)">
      <div class="opt-note wn">
        <b>📌 Dipakai ketika:</b> Hidung robot menabrak atau menyerempet sudut depan wall 30cm karena telat belok, atau belok terlalu jauh.<br>
        <b>💡 Sebaiknya:</b> Standar <b>18.0 cm</b>. Naikkan ke <b>20–24 cm</b> bila menyerempet depan wall; turunkan ke <b>14–16 cm</b> bila terlalu cepat menghindar.
      </div>

      <div class="row" style="margin-top:8px"><span class="lbl">Durasi Buka Keluar Arena (ms)</span><div class="step"><button onclick="step('tout',-20)">-</button><span id="l_tout" class="mono">620</span><button onclick="step('tout',20)">+</button></div></div>
      <input id="tout" type="range" min="250" max="1500" step="20" oninput="sp('tout',this.value)">
      <div class="opt-note wn">
        <b>📌 Dipakai ketika:</b> Bodi samping robot menyerempet sisi wall 30cm atau bukaan trapesium terlalu lebar ke luar arena.<br>
        <b>💡 Sebaiknya:</b> Standar <b>620 ms</b>. Tambah +40–80 ms bila menyenggol sisi wall; kurangi -40–60 ms bila terlalu melebar.
      </div>

      <div class="row" style="margin-top:8px"><span class="lbl">Durasi Lurus Lewati Wall 30cm (ms)</span><div class="step"><button onclick="step('tpas',-25)">-</button><span id="l_tpas" class="mono">950</span><button onclick="step('tpas',25)">+</button></div></div>
      <input id="tpas" type="range" min="400" max="2200" step="25" oninput="sp('tpas',this.value)">
      <div class="opt-note wn">
        <b>📌 Dipakai ketika:</b> Saat serong masuk kembali ke garis, roda belakang masih menyenggol sisi belakang wall 30cm.<br>
        <b>💡 Sebaiknya:</b> Standar <b>950 ms</b>. Naikkan ke <b>1050–1200 ms</b> bila menyenggol belakang wall; turunkan bila terlalu jauh melewati wall.
      </div>

      <div class="row" style="margin-top:8px"><span class="lbl">Kecepatan Manuver Hindar</span><div class="step"><button onclick="step('wspd',-2)">-</button><span id="l_wspd" class="mono">78</span><button onclick="step('wspd',2)">+</button></div></div>
      <input id="wspd" type="range" min="48" max="140" step="2" oninput="sp('wspd',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Gerakan memutari wall terasa terlalu pelan (baterai lemah) atau terlalu cepat/liar.<br>
        <b>💡 Sebaiknya:</b> Standar <b>78</b>. Jaga di kisaran <b>72–88</b> agar durasi `tout` dan `tpas` konsisten.
      </div>

      <div class="wiz" style="margin-top:8px">
        <button class="btn" onclick="cmd('tes_av_l')">🧪 Tes Hindar Kiri (Start)</button>
        <button class="btn" onclick="cmd('tes_av_r')">🧪 Tes Hindar Kanan (Balik)</button>
      </div>
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Ingin menguji langsung jalur trapesium hindar wall arah berangkat (Kiri) atau pulang (Kanan) tanpa menunggu sensor ultrasonik.<br>
        <b>💡 Sebaiknya:</b> Tekan setelah mengubah `tout` atau `tpas` untuk melihat hasil putarannya langsung.
      </div>
    </div>

    <div class="card">
      <div class="lbl" style="margin-bottom:6px;color:var(--ac)">📦 Pengaturan Dorong Kotak & Putar 180°</div>
      <div class="row"><span class="lbl">Dorong Ekstra Masuk Kotak (ms)</span><span id="l_tpush" class="val mono">120</span></div>
      <input id="tpush" type="range" min="0" max="600" step="20" oninput="sp('tpush',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Setelah 3 sensor menyentuh palang hitam, kotak berhenti sedikit sebelum masuk penuh ke area target.<br>
        <b>💡 Sebaiknya:</b> Standar <b>120 ms</b>. Tambah +40–80 ms jika kotak kurang masuk; kurangi jika terlalu jauh mendorong.
      </div>

      <div class="row" style="margin-top:8px"><span class="lbl">Durasi Mundur Ganjil (ms)</span><span id="l_tmund" class="val mono">620</span></div>
      <input id="tmund" type="range" min="250" max="1500" step="30" oninput="sp('tmund',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Pada hitungan Ganjil (#1), robot mundur kurang jauh atau terlalu jauh sebelum belok ke cabang kiri.<br>
        <b>💡 Sebaiknya:</b> Standar <b>620 ms</b>. Sesuaikan agar saat berhenti mundur posisi poros roda tepat di depan jalur cabang.
      </div>

      <div class="row" style="margin-top:8px"><span class="lbl">Skala Putar 180° Genap</span><span id="l_mdk" class="val mono">4.44</span></div>
      <input id="mdk" type="range" min="2.50" max="9.00" step="0.10" oninput="sp('mdk',this.value)">
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Pada hitungan Genap (#2), putar balik 180° berhenti terlalu cepat atau kelebihan putaran.<br>
        <b>💡 Sebaiknya:</b> Standar <b>4.44</b>. Gunakan tombol <b>🔄 Uji Putar 180°</b> di bawah: naikkan jika belum sampai 180°, turunkan jika kebablasan.
      </div>
      <div class="sub"><button class="btn" style="padding:4px 9px;font-size:11px;margin-top:4px" onclick="cmd('tes180')">🔄 Uji Putar 180° Sekarang</button></div>

      <label class="chk"><input type="checkbox" id="bcab" checked onchange="sp('bcab',this.checked?1:0)"> <span><b>Otomatis belok kiri masuk cabang atas setelah mundur Ganjil</b></span></label>
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Menentukan apakah setelah mundur Kotak #1 robot otomatis belok kiri masuk jalur cabang atas.<br>
        <b>💡 Sebaiknya:</b> <b>Centang (ON)</b> untuk misi challenge standar.
      </div>
      <label class="chk"><input type="checkbox" id="sfin" checked onchange="sp('sfin',this.checked?1:0)"> <span><b>Berhenti otomatis tepat di garis Finish setelah misi selesai</b></span></label>
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Robot harus berhenti otomatis di zona putih Finish setelah melewati 2 kotak dan 2 wall 30cm.<br>
        <b>💡 Sebaiknya:</b> <b>Centang (ON)</b> saat lomba penuh; matikan hanya saat tes jalur tanpa Finish.
      </div>
    </div>
  </div>

  <!-- TAB 4: PROFIL MEMORI A/B/C & MANUAL D-PAD -->
  <div id="pn4" class="ctrl hide">
    <div class="card">
      <div class="lbl" style="margin-bottom:6px">💾 Slot Profil Eksperimen (A / B / C)</div>
      <div class="opt-note" style="margin-bottom:8px">
        <b>📌 Dipakai ketika:</b> Ingin menyimpan hingga 3 resep setelan berbeda (misal Profil A pelan aman, Profil B ngebut, Profil C baterai lemah) untuk coba-coba.<br>
        <b>💡 Bedanya dengan &quot;Simpan Permanen ke Robot&quot;:</b><br>
        • <b>Simpan di Profil A/B/C:</b> Menyimpan setelan ke <i>laci eksperimen</i>. Klik <b>Muat</b> hanya memuat ke RAM sementara untuk tes jalan <b>tanpa merusak setelan utama</b>.<br>
        • <b>Simpan Permanen ke Robot (Flash Utama):</b> Menjadikan setelan aktif sekarang sebagai <b>setelan default saat robot dinyalakan ulang</b>.
      </div>
      <div id="profList" style="display:flex;flex-direction:column;gap:6px">
        <div class="sub">Memuat daftar profil...</div>
      </div>
    </div>

    <div class="card">
      <div class="row">
        <span class="lbl">🕹 Uji Gerak Manual</span>
        <button id="btnMan" class="btn" style="padding:5px 10px" onclick="toggleMan()">Mode: AUTO</button>
      </div>
      <div class="opt-note">
        <b>📌 Dipakai ketika:</b> Ingin menggerakkan mobil manual seperti RC untuk mengetes dinamo atau mengarahkan mobil ke garis.<br>
        <b>💡 Sebaiknya:</b> Klik tombol hingga <b>Mode: MANUAL</b> untuk memakai D-Pad, lalu <b>wajib kembalikan ke Mode: AUTO</b> sebelum menekan START.
      </div>
      <div class="dpad">
        <div></div><button class="gbtn" data-m="fwd">▲</button><div></div>
        <button class="gbtn" data-m="left">◀</button><button class="gbtn" data-m="stop" style="background:#7f1d1d">■</button><button class="gbtn" data-m="right">▶</button>
        <div></div><button class="gbtn" data-m="rev">▼</button><div></div>
      </div>
      <div class="sub" style="text-align:center">Tahan tombol untuk jalan, lepas untuk berhenti otomatis.</div>
    </div>
  </div>

  <!-- SIMPAN PERMANEN & RESET -->
  <div class="actbar">
    <button class="btn pri" onclick="cmd('save')">💾 Simpan Permanen ke Robot</button>
    <button class="btn no" onclick="if(confirm('Reset ke standar stabil v41?'))cmd('reset')">↺ Reset Standar v41</button>
  </div>
  <div class="opt-note wn">
    <b>📌 Dipakai ketika:</b> Selesai menyetel slider (klik <b>Simpan Permanen</b>) atau ingin mengembalikan semua angka ke standar awal (klik <b>Reset Standar</b>).<br>
    <b>💡 Sebaiknya:</b> <b>Wajib klik Simpan Permanen</b> agar setelan tersimpan di memori robot dan tidak hilang saat baterai dimatikan.
  </div>

  <!-- PANDUAN GEJALA KONTEKSTUAL PER TAB -->
  <details open>
    <summary id="gTitle">🩺 Panduan Cepat Mengatasi Masalah (Tab 1) <span>▾</span></summary>
    <ol id="gList" class="guide"></ol>
  </details>
</div>

<div id="toast" class="toast">✓ Terkirim</div>

<!-- MODAL BULLET INFO PANDUAN TUNING LENGKAP -->
<div id="infoModal" class="modal" onclick="if(event.target===this)openInfo(false)">
  <div class="mbox">
    <div class="mhd">
      <span style="font-weight:700;font-size:14px">ⓘ Panduan Tuning Robot Challenge</span>
      <button class="btn" style="padding:4px 10px" onclick="openInfo(false)">✕ Tutup</button>
    </div>
    <div class="msec">
      <div class="lbl" style="color:var(--wn);margin-bottom:4px">1. Urutan Wajib Sebelum Jalan</div>
      <ol class="guide" style="margin-top:4px">
        <li>Klik <b>① Kalibrasi Garis (6d)</b> di Tab 1, lalu geser sensor depan melintasi garis hitam &amp; lantai putih selama 6 detik. Pastikan di putih = <b>0%</b> dan di hitam = <b>&gt;80%</b>.</li>
        <li>Taruh di lantai kosong, klik <b>② Tes Jalan Lurus (2d)</b>. Jika serong kanan naikkan <b>Balans (+)</b>, jika serong kiri turunkan <b>Balans (-)</b>.</li>
        <li>Klik <b>💾 Simpan Permanen ke Robot</b> agar setelan tidak hilang saat baterai dicabut.</li>
      </ol>
    </div>
    <div class="msec">
      <div class="lbl" style="color:var(--ac);margin-bottom:4px">2. Kamus Gejala &amp; Solusi Cepat</div>
      <ul class="guide" style="margin-top:4px">
        <li><b>Memantul kiri-kanan (a &harr; c) di jalan lurus:</b> Turunkan <b>Kp</b> ke 0.45–0.55 dan naikkan <b>Balas-Setir (Kd)</b> ke 1.15–1.35 agar bodi langsung lurus sebelum menyeberang tengah.</li>
        <li><b>Keluar tikungan tajam goyang/kebablasan:</b> Naikkan <b>Lama Rem Penahan</b> (Tab 2) ke 100–130 ms (otomatis memperkuat <i>Early Brake</i> di sensor tepi!).</li>
        <li><b>Melebar di tikungan U/C:</b> Turunkan <b>Kecepatan Roda Luar</b> (0.75) atau naikkan <b>Tarikan Mundur Roda Dalam</b> (0.15).</li>
        <li><b>Menyerempet sudut depan Wall Merah 30cm:</b> Naikkan <b>Jarak Mulai Belok Depan (bdp)</b> (misal 20 cm) atau tambah <b>Durasi Buka Keluar Arena (tout)</b> (+40–80 ms) di Tab 3.</li>
        <li><b>Menyenggol sisi samping/belakang Wall 30cm saat masuk garis:</b> Naikkan <b>Durasi Lurus Lewati Wall 30cm (tpas)</b> (+50–100 ms) di Tab 3.</li>
        <li><b>Kotak kurang masuk target:</b> Tambah <b>Dorong Ekstra Masuk Kotak</b> (+40 ms) di Tab 3.</li>
        <li><b>Putar 180° kurang/kelebihan:</b> Klik <b>Uji Putar 180°</b> lalu atur <b>Skala Putar 180°</b>.</li>
      </ul>
    </div>
  </div>
</div>

<script>
let isRun=false, isMan=false, curRev=0, activeProf='', busyReq=false, pollTmr=null, slTmr=null, manTmr=null, toastTmr=null;
const GUIDES={
  1:[
    '<b>Wajib sebelum jalan:</b> Tekan <b>① Kalibrasi Garis (6d)</b> dan geser sensor di atas garis hitam & putih agar bar Putih=0% dan Hitam=&gt;80%.',
    '<b>Masih zig-zag di jalan lurus:</b> Pastikan <b>Kunci Lurus Rata</b> aktif, turunkan <b>Kp</b> (-0.10), atau turunkan <b>KT</b> ke 0.35.',
    '<b>Jalan lurus selalu condong ke satu sisi:</b> Lakukan <b>② Tes Jalan Lurus (2d)</b> di lantai kosong lalu atur <b>Balans</b>.'
  ],
  2:[
    '<b>Keluar tikungan langsung goyang/kebablasan:</b> Naikkan <b>Lama Rem Penahan (ms)</b> dari 80 ke 100–120 ms.',
    '<b>Robot melebar/keluar jalur di tikungan huruf U/C:</b> Turunkan <b>Roda Luar</b> (0.75) atau naikkan <b>Tarikan Mundur Roda Dalam</b> (0.15).'
  ],
  3:[
    '<b>Menyerempet sudut depan Wall 30cm:</b> Naikkan <b>Jarak Mulai Belok Depan (bdp)</b> (misal 20 cm) atau tambah <b>Durasi Buka Keluar Arena (tout)</b> agar bukaan trapesium keluar arena lebih lebar.',
    '<b>Menyenggol sisi/belakang Wall 30cm saat kembali ke garis:</b> Naikkan <b>Durasi Lurus Lewati Wall 30cm (tpas)</b> (+50–100 ms). Gunakan tombol <b>🧪 Tes Hindar Kiri/Kanan</b> untuk uji langsung.',
    '<b>Kotak 1/2 belum masuk penuh / Putar 180° meleset:</b> Naikkan <b>Dorong Ekstra Masuk Kotak</b> (+40 ms) atau tekan <b>Uji Putar 180°</b> dan sesuaikan <b>Skala Putar 180°</b>.'
  ],
  4:[
    '<b>Tips aman di lapangan:</b> Simpan setelan yang sudah stabil ke <b>Profil A</b> sebelum mencoba kecepatan lebih tinggi di <b>Profil B</b>.',
    '<b>Jika tombol START tidak merespons:</b> Pastikan mode di kotak Uji Gerak Manual kembali ke <b>Mode: AUTO</b>.'
  ]
};

function openInfo(show){
  document.getElementById('infoModal').classList.toggle('open', show);
}

function showToast(txt, ok=true){
  const t=document.getElementById('toast');
  t.textContent=txt; t.style.borderColor=ok?'var(--ok)':'var(--no)';
  t.classList.add('show'); clearTimeout(toastTmr);
  toastTmr=setTimeout(()=>t.classList.remove('show'),1400);
}

function tab(n){
  for(let i=1;i<=4;i++){
    document.getElementById('tb'+i).classList.toggle('act',i===n);
    document.getElementById('pn'+i).classList.toggle('hide',i!==n);
  }
  document.getElementById('gTitle').innerHTML='🩺 Panduan Cepat (Tab '+n+') <span>▾</span>';
  document.getElementById('gList').innerHTML=GUIDES[n].map(x=>'<li>'+x+'</li>').join('');
}

async function fetchJSON(url, opts={}, timeoutMs=1500, retries=0){
  const ac=new AbortController();
  const tid=setTimeout(()=>ac.abort(), timeoutMs);
  try{
    const r=await fetch(url, {...opts, signal:ac.signal, cache:'no-store'});
    clearTimeout(tid);
    if(!r.ok) throw new Error('HTTP '+r.status);
    return await r.json();
  }catch(e){
    clearTimeout(tid);
    if(retries>0) return fetchJSON(url, opts, timeoutMs, retries-1);
    throw e;
  }
}

function applyStatus(d){
  isRun=!!d.run; isMan=!!d.man;
  document.getElementById('dot').className='dot'+(isRun?' on':'');
  const br=document.getElementById('btnRun');
  br.textContent=isRun?'STOP':'START';
  br.className='btn-run'+(isRun?' stop':'');
  document.getElementById('bSt').textContent=isMan?'MANUAL':d.st;
  document.getElementById('vHit').textContent=d.hit;
  document.getElementById('vObs').textContent=d.obs;
  document.getElementById('pL').textContent=d.pl;
  document.getElementById('pR').textContent=d.pr;
  document.getElementById('msgBar').textContent=d.msg;
  document.getElementById('btnMan').textContent='Mode: '+(isMan?'MANUAL':'AUTO');

  for(let i=0;i<3;i++){
    const v=d.g[i];
    document.getElementById('g'+i).textContent=v+'%';
    const brEl=document.getElementById('b'+i);
    brEl.style.width=v+'%'; brEl.className='bar'+(v>60?' blk':'');
    document.getElementById('t'+i).textContent=v>60?'GARIS HITAM':'PUTIH';
  }
  document.getElementById('vUD').textContent=d.ud>=900?'LAPANG':d.ud.toFixed(1)+' cm';
  document.getElementById('vUK').textContent=d.uk>=900?'BYPASS':d.uk.toFixed(1)+' cm';

  if(d.rev && d.rev!==curRev){
    loadConfig();
  }
}

async function loadConfig(){
  try{
    const c=await fetchJSON('/config',{},2000,1);
    curRev=c.rev;
    ['pw','bal','kp','kd','kt','lu','dl','rm','mkf','bdp','tout','tpas','wspd','tpush','tmund','mdk'].forEach(k=>{
      if(c[k]!==undefined){
        const el=document.getElementById(k); if(el)el.value=c[k];
        const lb=document.getElementById('l_'+k); if(lb)lb.textContent=c[k];
      }
    });
    ['lr','mt','bcab','sfin'].forEach(k=>{if(c[k]!==undefined){const el=document.getElementById(k);if(el)el.checked=!!c[k];}});
    if(c.prof){
      document.getElementById('profList').innerHTML=['A','B','C'].map((s,idx)=>{
        const ada=!!c.prof[idx];
        const info=(ada&&c.pinfo&&c.pinfo[idx])?c.pinfo[idx]:'';
        const akt=(ada&&activeProf===s)?' <span class="pill sig" style="font-size:10px;padding:1px 6px">AKTIF</span>':'';
        return `<div class="row" style="background:var(--bg);border:1px solid ${activeProf===s?'var(--ok)':'var(--bd)'};padding:8px 10px;border-radius:8px">
          <div>
            <div><b>Profil ${s}</b>${akt} <span class="sub">${ada?'✅ Tersimpan':'⬜ Kosong'}</span></div>
            ${info?`<div class="sub mono" style="font-size:10.5px">${info}</div>`:''}
          </div>
          <div style="display:flex;gap:5px;flex-shrink:0">
            <button class="btn" style="padding:5px 8px" onclick="prof('save','${s}')">${ada?'Timpa':'Simpan'}</button>
            <button class="btn pri" style="padding:5px 8px" ${ada?'':'disabled'} onclick="prof('load','${s}')">Muat</button>
            <button class="btn no" style="padding:5px 8px" ${ada?'':'disabled'} onclick="prof('clear','${s}')">Hapus</button>
          </div>
        </div>`;
      }).join('');
    }
  }catch(e){}
}

async function pollLoop(){
  if(!busyReq){
    const t0=Date.now();
    try{
      const d=await fetchJSON('/status',{},1500,0);
      const lat=Math.max(1,Date.now()-t0);
      const sig=document.getElementById('bSig');
      sig.textContent=(d.rssi?d.rssi+'dBm · ':'')+lat+'ms';
      sig.style.color=(lat>450)?'var(--wn)':'var(--ok)';
      applyStatus(d);
    }catch(e){
      document.getElementById('bSig').textContent='Sinyal Lemah';
      document.getElementById('bSig').style.color='var(--no)';
    }
  }
  pollTmr=setTimeout(pollLoop, 320);
}

function step(k,d){
  const el=document.getElementById(k);
  const st=parseFloat(el.step)||0.01;
  const dec=st<0.1?2:(st<1?1:0);
  const nv=Math.max(parseFloat(el.min),Math.min(parseFloat(el.max),parseFloat(el.value)+d)).toFixed(dec);
  el.value=nv; sp(k,nv);
}

function sp(k,v){
  const lb=document.getElementById('l_'+k); if(lb)lb.textContent=v;
  clearTimeout(slTmr);
  slTmr=setTimeout(async()=>{
    busyReq=true;
    try{
      const res=await fetchJSON('/set?k='+encodeURIComponent(k)+'&v='+encodeURIComponent(v),{method:'POST'},1800,1);
      curRev=res.rev||curRev;
      showToast('✓ '+k.toUpperCase()+' = '+v);
    }catch(e){
      showToast('✕ Gagal kirim, sinyal jauh!',false);
    }finally{busyReq=false;}
  },140);
}

async function cmd(c){
  busyReq=true; showToast('Mengirim perintah...');
  try{
    const res=await fetchJSON('/cmd?c='+encodeURIComponent(c),{method:'POST'},2000,1);
    isRun=!!res.run; isMan=!!res.man;
    const br=document.getElementById('btnRun');
    br.textContent=isRun?'STOP':'START';
    br.className='btn-run'+(isRun?' stop':'');
    document.getElementById('msgBar').textContent=res.msg||'OK';
    showToast('✓ '+res.msg);
    if(res.rev && res.rev!==curRev) loadConfig();
  }catch(e){
    showToast('✕ Gagal kirim perintah!',false);
  }finally{busyReq=false;}
}

async function prof(act,slot){
  if(act==='clear' && !confirm('Hapus setelan di Profil '+slot+'?')) return;
  busyReq=true;
  showToast('Memproses Profil '+slot+'...');
  try{
    const res=await fetchJSON('/profile?a='+encodeURIComponent(act)+'&s='+encodeURIComponent(slot),{method:'POST'},2000,1);
    if(act==='save' || act==='load') activeProf=slot;
    else if(act==='clear' && activeProf===slot) activeProf='';
    document.getElementById('msgBar').textContent=res.msg||'OK';
    showToast('✓ '+res.msg);
    curRev=0;
    await loadConfig();
  }catch(e){showToast('✕ Gagal akses profil!',false);}
  finally{busyReq=false;}
}

function toggleMan(){ cmd(isMan?'man_off':'man_on'); }
function sendMan(a){ if(isMan) fetch('/manual?a='+a,{method:'POST',cache:'no-store'}).catch(()=>{}); }
document.querySelectorAll('.gbtn').forEach(b=>{
  const a=b.dataset.m;
  const dn=e=>{e.preventDefault();b.classList.add('on');sendMan(a);clearInterval(manTmr);if(a!=='stop')manTmr=setInterval(()=>sendMan(a),280);};
  const up=e=>{e.preventDefault();b.classList.remove('on');clearInterval(manTmr);sendMan('stop');};
  b.addEventListener('pointerdown',dn); b.addEventListener('pointerup',up);
  b.addEventListener('pointercancel',up); b.addEventListener('pointerleave',up);
});

tab(1); loadConfig(); pollLoop();
</script></body></html>
)rawliteral";

#endif
