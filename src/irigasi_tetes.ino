#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>

// === WiFi (Mode AP) ===
const char* ssid     = "IRIGASI TETES";
const char* password = "12345678";

// === Perangkat ===
RTC_DS3231 rtc;
LiquidCrystal_I2C lcd(0x27, 20, 4);
WebServer server(80);

// === Pin ===
const int relayPin = 4;

// === Jadwal & Durasi (bisa diubah via web) ===
int jam1 = 8,  menit1 = 0,  durasi1 = 15;
int jam2 = 16, menit2 = 0,  durasi2 = 15;

// === Variabel Pompa ===
bool          pompaNyala        = false;
unsigned long pompaMulaiMillis  = 0;
DateTime      pompaMulaiRTC;
bool          modeManual        = false;
int           pompaDurasiAktif  = 0;
int           lastMinuteChecked = -1;

// === Deklarasi Fungsi ===
void handleStaticFile(String path);

// ─── Fungsi Bantu ───────────────────────────────────────────────
String hariIndo(int dow) {
  const char* hari[] = {"Minggu","Senin","Selasa","Rabu","Kamis","Jumat","Sabtu"};
  return (dow >= 0 && dow <= 6) ? hari[dow] : "Error";
}

void updateLcd(const DateTime& now) {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("IRIGASI TETES");
  lcd.setCursor(0, 1);
  lcd.print(hariIndo(now.dayOfTheWeek()));
  lcd.setCursor(8, 1);
  lcd.print(now.day()); lcd.print("/");
  lcd.print(now.month()); lcd.print("/");
  lcd.print(now.year() % 100);
  lcd.setCursor(0, 2);
  lcd.print("Jam: ");
  if (now.hour()   < 10) lcd.print("0"); lcd.print(now.hour());   lcd.print(":");
  if (now.minute() < 10) lcd.print("0"); lcd.print(now.minute());
  lcd.setCursor(0, 3);
  lcd.print("Pompa: ");
  lcd.print(pompaNyala ? "ON " : "OFF");
  if (pompaNyala && modeManual)  lcd.print("[M]");
  if (pompaNyala && !modeManual) lcd.print("[A]");
}

void matikanPompa() {
  digitalWrite(relayPin, HIGH);
  pompaNyala       = false;
  modeManual       = false;
  pompaDurasiAktif = 0;
}

void nyalakanPompa(bool manual, int durasiMenit) {
  digitalWrite(relayPin, LOW);
  pompaNyala       = true;
  modeManual       = manual;
  pompaDurasiAktif = durasiMenit * 60;
  pompaMulaiMillis = millis();
  pompaMulaiRTC    = rtc.now();
}

// ─── File Statis ────────────────────────────────────────────────
void handleStaticFile(String path) {
  if (!path.startsWith("/")) path = "/" + path;
  String ct = "application/octet-stream";
  if (path.endsWith(".html")) ct = "text/html";
  if (path.endsWith(".css"))  ct = "text/css";
  if (path.endsWith(".js"))   ct = "application/javascript";
  if (path.endsWith(".png"))  ct = "image/png";
  if (path.endsWith(".jpg") || path.endsWith(".jpeg")) ct = "image/jpeg";
  if (path.endsWith(".gif"))  ct = "image/gif";
  if (LittleFS.exists(path)) {
    File f = LittleFS.open(path, "r");
    if (f) { server.streamFile(f, ct); f.close(); }
    else     server.send(500, "text/plain", "Gagal membuka file");
  } else {
    server.send(404, "text/plain", "File tidak ditemukan: " + path);
  }
}

// ─── Web Handlers ───────────────────────────────────────────────
void handleStatus() {
  DateTime now = rtc.now();

  int sisaDetik = 0;
  if (pompaNyala) {
    unsigned long berlalu = (millis() - pompaMulaiMillis) / 1000;
    sisaDetik = (int)pompaDurasiAktif - (int)berlalu;
    if (sisaDetik < 0) sisaDetik = 0;
  }

  String waktu = hariIndo(now.dayOfTheWeek()) + ", " +
    String(now.day()) + "/" + String(now.month()) + "/" + String(now.year()) + " " +
    (now.hour()   < 10 ? "0" : "") + String(now.hour())   + ":" +
    (now.minute() < 10 ? "0" : "") + String(now.minute()) + ":" +
    (now.second() < 10 ? "0" : "") + String(now.second());

  String json = "{";
  json += "\"waktu\":\"" + waktu + "\",";
  json += "\"pompa\":"   + String(pompaNyala ? "true" : "false") + ",";
  json += "\"manual\":"  + String(modeManual ? "true" : "false") + ",";
  json += "\"sisa\":"    + String(sisaDetik) + ",";
  json += "\"j1\":"      + String(jam1)    + ",\"m1\":" + String(menit1) + ",\"d1\":" + String(durasi1) + ",";
  json += "\"j2\":"      + String(jam2)    + ",\"m2\":" + String(menit2) + ",\"d2\":" + String(durasi2);
  json += "}";
  server.send(200, "application/json", json);
}

void handleOn() {
  int dur = 15;
  if (server.hasArg("durasi")) dur = server.arg("durasi").toInt();
  dur = constrain(dur, 1, 120);
  nyalakanPompa(true, dur);
  server.send(200, "text/plain", "OK");
}

void handleOff() {
  matikanPompa();
  server.send(200, "text/plain", "OK");
}

void handleSetJadwal() {
  if (server.hasArg("j1")) jam1    = constrain(server.arg("j1").toInt(), 0, 23);
  if (server.hasArg("m1")) menit1  = constrain(server.arg("m1").toInt(), 0, 59);
  if (server.hasArg("d1")) durasi1 = constrain(server.arg("d1").toInt(), 1, 120);
  if (server.hasArg("j2")) jam2    = constrain(server.arg("j2").toInt(), 0, 23);
  if (server.hasArg("m2")) menit2  = constrain(server.arg("m2").toInt(), 0, 59);
  if (server.hasArg("d2")) durasi2 = constrain(server.arg("d2").toInt(), 1, 120);
  Serial.printf("Jadwal diperbarui: %02d:%02d (%d mnt) | %02d:%02d (%d mnt)\n",
    jam1, menit1, durasi1, jam2, menit2, durasi2);
  server.send(200, "text/plain", "OK");
}

void handleSetWaktu() {
  if (server.hasArg("tgl") && server.hasArg("jam")) {
    String tgl = server.arg("tgl"); // YYYY-MM-DD
    String jam = server.arg("jam"); // HH:MM:SS

    int thn = tgl.substring(0, 4).toInt();
    int bln = tgl.substring(5, 7).toInt();
    int hr  = tgl.substring(8, 10).toInt();
    int h   = jam.substring(0, 2).toInt();
    int m   = jam.substring(3, 5).toInt();
    int s   = jam.substring(6, 8).toInt();

    rtc.adjust(DateTime(thn, bln, hr, h, m, s));
    Serial.printf("RTC disetel: %04d-%02d-%02d %02d:%02d:%02d\n", thn, bln, hr, h, m, s);
    server.send(200, "text/plain", "OK");
  } else {
    server.send(400, "text/plain", "Parameter kurang");
  }
}

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="id">
<head>
  <meta charset="UTF-8">
  <title>Irigasi Tetes</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <link href="https://fonts.googleapis.com/css2?family=Plus+Jakarta+Sans:wght@400;500;600;700&display=swap" rel="stylesheet">
  <style>
    :root {
      --hijau:  #1a7c4f;
      --hijau2: #23a96a;
      --hijau3: #d4f5e4;
      --biru:   #1565c0;
      --biru2:  #e8f0fe;
      --merah:  #c62828;
      --merah2: #ffebee;
      --abu:    #f5f7fa;
      --border: #e0e4ea;
      --teks:   #1a2332;
      --sub:    #6b7585;
    }
    * { margin:0; padding:0; box-sizing:border-box; }
    body {
      font-family: 'Plus Jakarta Sans', sans-serif;
      background: var(--abu);
      background-image: url('/bg.jpg');
      background-size: cover;
      background-attachment: fixed;
      background-position: center;
      min-height: 100vh;
      padding: 16px;
      color: var(--teks);
    }
    .overlay {
      position: fixed; inset: 0;
      background: rgba(10,20,10,0.45);
      backdrop-filter: blur(2px);
      z-index: 0;
    }
    .wrap {
      position: relative; z-index: 1;
      max-width: 480px; margin: 0 auto;
      display: flex; flex-direction: column; gap: 14px;
    }
    .header {
      background: rgba(255,255,255,0.96);
      border-radius: 20px;
      padding: 20px;
      display: flex; align-items: center; gap: 16px;
      box-shadow: 0 4px 24px rgba(0,0,0,0.12);
    }
    .header img {
      width: 64px; height: 64px;
      border-radius: 50%; object-fit: cover;
      border: 3px solid var(--hijau3);
    }
    .header-txt h1 { font-size: 1.1rem; font-weight: 700; color: var(--hijau); }
    .header-txt p  { font-size: 0.78rem; color: var(--sub); margin-top: 2px; }
    .card {
      background: rgba(255,255,255,0.96);
      border-radius: 20px;
      padding: 20px;
      box-shadow: 0 4px 24px rgba(0,0,0,0.10);
    }
    .card-title {
      font-size: 0.7rem; font-weight: 700;
      letter-spacing: 0.08em; text-transform: uppercase;
      color: var(--sub); margin-bottom: 12px;
    }
    #waktu {
      font-size: 1.05rem; font-weight: 600;
      color: var(--teks); text-align: center;
      background: var(--hijau3);
      border-radius: 12px; padding: 10px 14px;
    }
    .pompa-status {
      display: flex; align-items: center;
      justify-content: space-between;
      background: var(--merah2);
      border-radius: 14px; padding: 14px 18px;
      transition: background 0.4s;
    }
    .pompa-status.nyala { background: var(--hijau3); }
    .pompa-label { font-size: 0.85rem; color: var(--sub); }
    .pompa-val {
      font-size: 1.4rem; font-weight: 700;
      color: var(--merah); transition: color 0.4s;
    }
    .pompa-status.nyala .pompa-val { color: var(--hijau); }
    .badge-mode {
      font-size: 0.68rem; font-weight: 700;
      padding: 3px 10px; border-radius: 99px;
      background: var(--merah2); color: var(--merah);
      border: 1.5px solid var(--merah);
      transition: all 0.3s;
    }
    .badge-mode.otomatis {
      background: var(--biru2); color: var(--biru);
      border-color: var(--biru);
    }
    .badge-mode.manual {
      background: var(--hijau3); color: var(--hijau);
      border-color: var(--hijau);
    }
    #sisa-wrap {
      text-align: center; font-size: 0.82rem;
      color: var(--sub); margin-top: 6px; min-height: 20px;
    }
    #sisa-wrap span { font-weight: 700; color: var(--hijau); }
    .kontrol-row {
      display: flex; gap: 10px; align-items: flex-end;
    }
    .input-group { flex: 1; }
    .input-group label {
      font-size: 0.72rem; font-weight: 600;
      color: var(--sub); display: block; margin-bottom: 5px;
    }
    input[type=number], input[type=date], input[type=time] {
      width: 100%; padding: 10px 12px;
      border: 1.5px solid var(--border);
      border-radius: 10px; font-size: 0.95rem;
      font-family: inherit; color: var(--teks);
      background: var(--abu);
      transition: border-color 0.2s;
      -moz-appearance: textfield;
    }
    input[type=number]:focus,
    input[type=date]:focus,
    input[type=time]:focus {
      outline: none; border-color: var(--hijau2); background: #fff;
    }
    input::-webkit-inner-spin-button,
    input::-webkit-outer-spin-button { -webkit-appearance: none; }
    .btn {
      padding: 11px 18px;
      border: none; border-radius: 12px;
      font-family: inherit; font-size: 0.9rem;
      font-weight: 700; cursor: pointer;
      transition: all 0.2s; white-space: nowrap;
    }
    .btn:active { transform: scale(0.96); }
    .btn-hijau  { background: var(--hijau2); color: #fff; }
    .btn-hijau:hover { background: var(--hijau); }
    .btn-merah  { background: var(--merah); color: #fff; }
    .btn-merah:hover { filter: brightness(0.9); }
    .btn-full   { width: 100%; padding: 13px; font-size: 1rem; margin-top: 4px; }
    .jadwal-grid {
      display: grid; grid-template-columns: 1fr 1fr; gap: 10px;
    }
    .jadwal-slot {
      background: var(--abu);
      border: 1.5px solid var(--border);
      border-radius: 14px; padding: 14px;
    }
    .jadwal-slot h3 {
      font-size: 0.72rem; font-weight: 700;
      text-transform: uppercase; letter-spacing: 0.06em;
      color: var(--sub); margin-bottom: 10px;
    }
    .field-row { display: flex; gap: 6px; margin-bottom: 8px; }
    .field-row .input-group label { font-size: 0.68rem; }
    .jadwal-slot .simpan-btn { width: 100%; padding: 9px; font-size: 0.82rem; }
    .rtc-row { display: flex; gap: 10px; flex-wrap: wrap; }
    .rtc-row .input-group { flex: 1; min-width: 130px; }
    .rtc-btn-row { display: flex; gap: 10px; margin-top: 10px; }
    .rtc-btn-row .btn { flex: 1; font-size: 0.82rem; padding: 10px; }
    #rtc-info {
      margin-top: 10px; font-size: 0.78rem;
      color: var(--sub); text-align: center; min-height: 18px;
    }
    #toast {
      position: fixed; bottom: 24px; left: 50%;
      transform: translateX(-50%) translateY(80px);
      background: #1a2332; color: #fff;
      padding: 10px 22px; border-radius: 99px;
      font-size: 0.85rem; font-weight: 600;
      box-shadow: 0 4px 20px rgba(0,0,0,0.25);
      transition: transform 0.3s ease; z-index: 99;
      pointer-events: none;
    }
    #toast.show { transform: translateX(-50%) translateY(0); }
    @media(max-width: 400px) {
      .jadwal-grid { grid-template-columns: 1fr; }
      .rtc-btn-row { flex-direction: column; }
    }
  </style>
</head>
<body>
  <div class="overlay"></div>
  <div class="wrap">

    <!-- Header -->
    <div class="header">
      <img src="/logo.png" onerror="this.style.display='none'">
      <div class="header-txt">
        <h1>Sistem Irigasi Tetes</h1>
      </div>
    </div>

    <!-- Waktu -->
    <div class="card">
      <div class="card-title">Waktu Sekarang</div>
      <div id="waktu">Memuat...</div>
    </div>

    <!-- Status Pompa -->
    <div class="card">
      <div class="card-title">Status Pompa</div>
      <div class="pompa-status" id="pompa-box">
        <div>
          <div class="pompa-label">Kondisi</div>
          <div class="pompa-val" id="pompa-val">MATI</div>
        </div>
        <div id="badge-mode" class="badge-mode">STANDBY</div>
      </div>
      <div id="sisa-wrap"></div>
    </div>

    <!-- Kontrol Manual -->
    <div class="card">
      <div class="card-title">Kontrol Manual</div>
      <div class="kontrol-row">
        <div class="input-group">
          <label>Durasi (menit)</label>
          <input type="number" id="dur-manual" value="15" min="1" max="120">
        </div>
        <button class="btn btn-hijau" onclick="nyalakanManual()">&#9654; Nyalakan</button>
      </div>
      <button class="btn btn-merah btn-full" onclick="matikan()">&#9632; Matikan Pompa</button>
    </div>

    <!-- Jadwal Otomatis -->
    <div class="card">
      <div class="card-title">Jadwal Otomatis</div>
      <div class="jadwal-grid">
        <div class="jadwal-slot">
          <h3>Pagi</h3>
          <div class="field-row">
            <div class="input-group">
              <label>Jam</label>
              <input type="number" id="j1" min="0" max="23">
            </div>
            <div class="input-group">
              <label>Menit</label>
              <input type="number" id="m1" min="0" max="59">
            </div>
          </div>
          <div class="input-group" style="margin-bottom:10px">
            <label>Durasi (menit)</label>
            <input type="number" id="d1" min="1" max="120">
          </div>
          <button class="btn btn-hijau simpan-btn" onclick="simpanJadwal(1)">Simpan</button>
        </div>
        <div class="jadwal-slot">
          <h3>Sore</h3>
          <div class="field-row">
            <div class="input-group">
              <label>Jam</label>
              <input type="number" id="j2" min="0" max="23">
            </div>
            <div class="input-group">
              <label>Menit</label>
              <input type="number" id="m2" min="0" max="59">
            </div>
          </div>
          <div class="input-group" style="margin-bottom:10px">
            <label>Durasi (menit)</label>
            <input type="number" id="d2" min="1" max="120">
          </div>
          <button class="btn btn-hijau simpan-btn" onclick="simpanJadwal(2)">Simpan</button>
        </div>
      </div>
    </div>

    <!-- Sinkronisasi Waktu RTC -->
    <div class="card">
      <div class="card-title">Sinkronisasi Waktu RTC</div>
      <div class="rtc-row">
        <div class="input-group">
          <label>Tanggal</label>
          <input type="date" id="rtc-tgl">
        </div>
        <div class="input-group">
          <label>Jam</label>
          <input type="time" id="rtc-jam" step="1">
        </div>
      </div>
      <div class="rtc-btn-row">
        <button class="btn btn-hijau" onclick="isiWaktuSekarang()">&#8635; Ambil Waktu HP</button>
        <button class="btn btn-hijau" onclick="simpanWaktuRTC()">&#10003; Sinkronkan ke RTC</button>
      </div>
      <div id="rtc-info"></div>
    </div>

  </div><!-- /wrap -->
  <div id="toast"></div>

  <script>
    function toast(msg) {
      const t = document.getElementById('toast');
      t.textContent = msg;
      t.classList.add('show');
      setTimeout(() => t.classList.remove('show'), 2500);
    }

    function formatSisa(detik) {
      if (detik <= 0) return '';
      const m = Math.floor(detik / 60);
      const s = detik % 60;
      return 'Sisa: <span>' + (m > 0 ? m + ' mnt ' : '') + s + ' dtk</span>';
    }

    function updateStatus() {
      fetch('/status')
        .then(r => r.json())
        .then(d => {
          document.getElementById('waktu').innerText = d.waktu;
          const box   = document.getElementById('pompa-box');
          const val   = document.getElementById('pompa-val');
          const badge = document.getElementById('badge-mode');
          const sisa  = document.getElementById('sisa-wrap');
          if (d.pompa) {
            box.className     = 'pompa-status nyala';
            val.textContent   = 'HIDUP';
            badge.textContent = d.manual ? 'MANUAL' : 'OTOMATIS';
            badge.className   = 'badge-mode ' + (d.manual ? 'manual' : 'otomatis');
            sisa.innerHTML    = formatSisa(d.sisa);
          } else {
            box.className     = 'pompa-status';
            val.textContent   = 'MATI';
            badge.textContent = 'STANDBY';
            badge.className   = 'badge-mode';
            sisa.innerHTML    = '';
          }
          if (!window._jadwalLoaded) {
            document.getElementById('j1').value = d.j1;
            document.getElementById('m1').value = String(d.m1).padStart(2,'0');
            document.getElementById('d1').value = d.d1;
            document.getElementById('j2').value = d.j2;
            document.getElementById('m2').value = String(d.m2).padStart(2,'0');
            document.getElementById('d2').value = d.d2;
            window._jadwalLoaded = true;
          }
        })
        .catch(e => console.error(e));
    }

    function nyalakanManual() {
      const dur = parseInt(document.getElementById('dur-manual').value) || 15;
      fetch('/on?durasi=' + dur)
        .then(() => { updateStatus(); toast('Pompa dinyalakan ' + dur + ' menit'); });
    }

    function matikan() {
      fetch('/off').then(() => { updateStatus(); toast('Pompa dimatikan'); });
    }

    function simpanJadwal(no) {
      let url;
      if (no === 1) {
        const j = document.getElementById('j1').value;
        const m = document.getElementById('m1').value;
        const d = document.getElementById('d1').value;
        url = '/jadwal?j1='+j+'&m1='+m+'&d1='+d;
        toast('Jadwal pagi disimpan: ' + j + ':' + String(m).padStart(2,'0') + ' (' + d + ' mnt)');
      } else {
        const j = document.getElementById('j2').value;
        const m = document.getElementById('m2').value;
        const d = document.getElementById('d2').value;
        url = '/jadwal?j2='+j+'&m2='+m+'&d2='+d;
        toast('Jadwal sore disimpan: ' + j + ':' + String(m).padStart(2,'0') + ' (' + d + ' mnt)');
      }
      fetch(url).catch(e => console.error(e));
    }

    function isiWaktuSekarang() {
      const now = new Date();
      const tgl = now.getFullYear() + '-' +
        String(now.getMonth()+1).padStart(2,'0') + '-' +
        String(now.getDate()).padStart(2,'0');
      const jam = String(now.getHours()).padStart(2,'0') + ':' +
        String(now.getMinutes()).padStart(2,'0') + ':' +
        String(now.getSeconds()).padStart(2,'0');
      document.getElementById('rtc-tgl').value = tgl;
      document.getElementById('rtc-jam').value = jam;
      document.getElementById('rtc-info').textContent = 'Waktu HP: ' + tgl + ' ' + jam;
    }

    function simpanWaktuRTC() {
      const tgl = document.getElementById('rtc-tgl').value;
      const jam = document.getElementById('rtc-jam').value;
      if (!tgl || !jam) { toast('Isi tanggal dan jam dulu'); return; }
      const jamLengkap = jam.length === 5 ? jam + ':00' : jam;
      fetch('/setwaktu?tgl=' + tgl + '&jam=' + jamLengkap)
        .then(r => r.text())
        .then(() => {
          toast('RTC berhasil disinkronkan');
          document.getElementById('rtc-info').innerHTML =
            'Disetel ke: <strong>' + tgl + ' ' + jamLengkap + '</strong>';
        })
        .catch(() => toast('Gagal menghubungi ESP32'));
    }

    setInterval(updateStatus, 1000);
    updateStatus();
  </script>
</body>
</html>
)rawliteral";
  server.send(200, "text/html", html);
}

// ─── SETUP ──────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  if (!LittleFS.begin()) {
    Serial.println("Gagal mount LittleFS!");
  } else {
    Serial.println("LittleFS OK.");
    File root = LittleFS.open("/");
    File file = root.openNextFile();
    while (file) {
      Serial.printf("  - /%s (%d bytes)\n", file.name(), file.size());
      file = root.openNextFile();
    }
  }

  pinMode(relayPin, OUTPUT);
  digitalWrite(relayPin, HIGH);

  lcd.init();
  lcd.backlight();
  lcd.print("Aktif...");
  delay(1000);

  if (!rtc.begin()) {
    lcd.clear(); lcd.print("ERROR: RTC!");
    Serial.println("RTC tidak terkoneksi");
    while (1) delay(10);
  }

  // rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  WiFi.softAP(ssid, password);
  IPAddress ip = WiFi.softAPIP();

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("IRIGASI TETES");
  lcd.setCursor(0, 1);
  lcd.print("Jadwal: ");
  lcd.print(jam1); lcd.print(":"); if (menit1 < 10) lcd.print("0"); lcd.print(menit1);
  lcd.setCursor(0, 2);
  lcd.print("IP: "); lcd.print(ip);

  Serial.printf("Jadwal 1: %02d:%02d (%d mnt)\n", jam1, menit1, durasi1);
  Serial.printf("Jadwal 2: %02d:%02d (%d mnt)\n", jam2, menit2, durasi2);
  Serial.print("Akses: http://"); Serial.println(ip);

  server.on("/",         handleRoot);
  server.on("/on",       handleOn);
  server.on("/off",      handleOff);
  server.on("/status",   handleStatus);
  server.on("/jadwal",   handleSetJadwal);
  server.on("/setwaktu", handleSetWaktu);

  server.onNotFound([]() {
    String uri = server.uri();
    if (uri != "/on"  && uri != "/off"    && uri != "/status" &&
        uri != "/jadwal" && uri != "/setwaktu")
      handleStaticFile(uri);
    else
      server.send(404, "text/plain", "Not found");
  });

  server.begin();
  Serial.println("Web server dimulai!");
}

// ─── LOOP ───────────────────────────────────────────────────────
void loop() {
  server.handleClient();
  DateTime now = rtc.now();

  // Timer pompa
  if (pompaNyala) {
    if (millis() - pompaMulaiMillis >= (unsigned long)pompaDurasiAktif * 1000UL) {
      matikanPompa();
      Serial.println("Pompa: waktu habis, dimatikan.");
    }
  }

  // Cek jadwal otomatis
  if (!modeManual && now.minute() != lastMinuteChecked) {
    lastMinuteChecked = now.minute();
    if (!pompaNyala) {
      if (now.hour() == jam1 && now.minute() == menit1) {
        nyalakanPompa(false, durasi1);
        Serial.println("Pompa OTOMATIS jadwal 1 aktif");
      } else if (now.hour() == jam2 && now.minute() == menit2) {
        nyalakanPompa(false, durasi2);
        Serial.println("Pompa OTOMATIS jadwal 2 aktif");
      }
    }
  }

  // Update LCD setiap 1 detik
  static unsigned long lastLcd = 0;
  if (millis() - lastLcd > 1000) {
    updateLcd(now);
    lastLcd = millis();
  }
}