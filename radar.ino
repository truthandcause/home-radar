// HOME RADAR: shows on your phone who is moving in front of the house
// Board: ESP32-C3 SuperMini     Radar module: HLK-LD2451 (24 GHz)
// Wires: VIN > 5V,  GND > G,  TX > 20,  RX > 21

#include <WiFi.h>
#include <WebServer.h>

const char* WIFI_NAME = "Home Radar";    // the WiFi this board makes
const char* WIFI_PASS = "radar1234";     // change it, 8 letters or more

#define RANGE 20       // metres, 10 to 100
#define FLIP 1         // left and right swapped on the phone? write -1

#if RANGE < 10 || RANGE > 100
#error "RANGE must be a number from 10 to 100"
#endif

// ---------- reading the radar module ----------
struct Target { int angle, distance, speed; };   // degrees, metres, km/h
Target target[5];
int  targets = 0;              // how many it sees now
bool coming = false;           // the module says: somebody comes nearer
bool rangeSet = false;         // the module has taken our RANGE
unsigned long lastFrame = 0;   // when it last spoke to us

const byte HEAD[4] = {0xF4, 0xF3, 0xF2, 0xF1};
const byte TAIL[4] = {0xF8, 0xF7, 0xF6, 0xF5};
byte frame[40];
int  got = 0;

// Give it one byte after the other. It says true when a whole, good message is in.
bool readByte(byte b) {
  frame[got++] = b;
  if (got <= 4) {                                  // the head: F4 F3 F2 F1
    if (b != HEAD[got - 1]) {
      got = (b == HEAD[0]) ? 1 : 0;
      frame[0] = b;
    }
    return false;
  }
  if (got < 6) return false;
  int len = frame[4] + frame[5] * 256;             // how long the message is
  if (len > 27) { got = 0; return false; }         // 5 targets are 27 bytes, more is wrong
  if (got < len + 10) return false;
  got = 0;
  if (memcmp(frame + 6 + len, TAIL, 4) != 0) return false;
  int n = len ? frame[6] : 0;
  if (n > 5 || (len && len != 2 + n * 5)) return false;

  targets = 0;
  coming = len && frame[7] == 1;
  for (int i = 0; i < n; i++) {
    byte* p = frame + 8 + i * 5;                   // angle, distance, direction, speed, signal
    if (p[1] > RANGE) continue;
    target[targets++] = { p[0] - 0x80, p[1], p[3] };
  }
  if (targets == 0) coming = false;
  return true;
}

// ---------- telling the module how far to look ----------
bool command(byte word, const byte* value, byte n) {
  const byte start[] = {0xFD, 0xFC, 0xFB, 0xFA, (byte)(n + 2), 0, word, 0};
  const byte end[]   = {4, 3, 2, 1};
  const byte yes[]   = {word, 1, 0, 0};            // the module's "done"
  while (Serial1.available()) Serial1.read();
  Serial1.write(start, 8);
  Serial1.write(value, n);
  Serial1.write(end, 4);
  return Serial1.find(yes, 4);
}

bool setRange() {
  const byte on[]   = {1, 0};
  const byte look[] = {RANGE, 2, 1, 1};            // metres, 2 = both directions, from 1 km/h, forget after 1 s
  bool done = command(0xFF, on, 2) && command(0x02, look, 4);
  command(0xFE, on, 0);                            // back to work
  return done;
}

// ---------- the page on the phone ----------
const char PAGE[] = R"rawliteral(<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>Radar</title>
<meta name="viewport" content="width=device-width,initial-scale=1">
<style>
html,body{margin:0;height:100%;overflow:hidden;background:#08130e}
canvas{display:block}
button{position:fixed;left:14vw;top:42vh;width:72vw;height:24vw;border:0;border-radius:6vw;
background:#46dc82;color:#08130e;font:800 9vw "Open Sans",sans-serif}
</style></head><body><canvas id="c"></canvas><button id="b">START</button>
<script>
const c = document.getElementById('c'), g = c.getContext('2d'), RAD = Math.PI / 180;
const FAN = 20;                       // the module sees 20 degrees to each side
let data = {r:20, ok:1, near:0, t:[]}, began = 0, lastBeep = 0, sound;

b.onclick = () => {                   // a phone allows sound only after one tap
  sound = new (window.AudioContext || window.webkitAudioContext)();
  began = performance.now(); b.remove(); beep();
};
function beep() {
  const o = sound.createOscillator(), v = sound.createGain(), t = sound.currentTime;
  o.frequency.value = 1050; v.gain.setValueAtTime(.4, t); v.gain.exponentialRampToValueAtTime(.001, t + .22);
  o.connect(v); v.connect(sound.destination); o.start(t); o.stop(t + .23);
}
async function ask() {                // four times a second
  try { data = await (await fetch('/targets')).json(); } catch (e) { data.ok = 0; data.t = []; data.near = 0; }
  if (sound && data.near && performance.now() - lastBeep > 900) { lastBeep = performance.now(); beep(); }
  setTimeout(ask, 250);
}
function draw(now) {
  const k = devicePixelRatio, W = innerWidth, H = innerHeight, u = W / 100;
  if (c.width != W * k || c.height != H * k) { c.width = W * k; c.height = H * k; c.style.width = W + 'px'; c.style.height = H + 'px'; }
  g.setTransform(k, 0, 0, k, 0, 0);
  g.fillStyle = '#08130e'; g.fillRect(0, 0, W, H);
  const s = began ? Math.max(0, now - began) / 1000 : 0, open = Math.min(1, s / .6), x0 = W / 2, y0 = H * .84;
  const R = Math.min(H * .62, W * .98), at = (a, r) => [x0 + r * Math.sin(a * RAD), y0 - r * Math.cos(a * RAD)];
  const text = (t, x, y, size, col, al) => { g.font = '800 ' + size * u + 'px "Open Sans",sans-serif'; g.fillStyle = col; g.textAlign = al; g.textBaseline = 'alphabetic'; g.fillText(t, x, y); };
  const wedge = (a, e, r) => { g.beginPath(); g.moveTo(x0, y0); g.arc(x0, y0, r, (a - 90) * RAD, (e - 90) * RAD); g.closePath(); };
  text('RADAR', 6 * u, 15 * u, 7.5, '#46dc82', 'left');
  text(data.r + ' m', 94 * u, 15 * u, 7.5, '#7fa08e', 'right');

  const r = R * open;
  wedge(-FAN, FAN, r); g.fillStyle = 'rgba(70,220,130,.17)'; g.fill();
  g.strokeStyle = '#46dc82'; g.lineWidth = .7 * u; g.stroke();
  const turn = (s / 2.4) % 2, sweep = FAN * (turn < 1 ? 2 * turn - 1 : 3 - 2 * turn), way = turn < 1 ? 1 : -1;
  g.save(); wedge(-FAN, FAN, r); g.clip();
  for (let i = 0; i < 12; i++) { wedge(Math.min(sweep, sweep - way * (i + 1)), Math.max(sweep, sweep - way * (i + 1)), r); g.fillStyle = 'rgba(70,220,130,' + .012 * (12 - i) + ')'; g.fill(); }
  g.beginPath(); g.moveTo(x0, y0); g.lineTo(...at(sweep, r)); g.strokeStyle = '#b4ffce'; g.lineWidth = .8 * u; g.stroke(); g.restore();
  for (let i = 1; i < 5; i++) {       // four distance lines
    const q = R * i / 4; if (q > r + 1) break;
    g.beginPath(); g.arc(x0, y0, q, (-FAN - 90) * RAD, (FAN - 90) * RAD); g.strokeStyle = '#2f9a5c'; g.lineWidth = .5 * u; g.stroke();
    const p = at(FAN, q); text(data.r * i / 4 + (i == 4 ? ' m' : ''), p[0] + 1.6 * u, p[1] + 1.5 * u, 4.2, '#a9d8bb', 'left');
  }
  g.beginPath(); g.arc(x0, y0, 2.4 * u, 0, 7); g.fillStyle = '#46dc82'; g.fill();

  if (began) {
    const n = data.t.length, line = !data.ok ? 'NO DATA: CHECK WIRES' : data.near ? 'SOMEBODY IS COMING' : n ? 'MOVEMENT' : 'ALL CLEAR';
    text(line, x0, y0 - R - 7 * u, 7, !data.ok ? '#ff785a' : data.near ? '#ffd630' : '#a9d8bb', 'center');
    for (const [a, d] of data.t) {
      const p = at(a, R * d / data.r), w = (s * 1.1) % 1;
      g.beginPath(); g.arc(p[0], p[1], (3 + 6 * w) * u, 0, 7); g.strokeStyle = 'rgba(255,214,48,' + (1 - w) + ')'; g.lineWidth = .8 * u; g.stroke();
      g.beginPath(); g.arc(p[0], p[1], 3 * u, 0, 7); g.fillStyle = '#ffd630'; g.fill();
      const left = p[0] > 30 * u; text(d + ' M', p[0] + (left ? -5.5 : 5.5) * u, p[1] + 3.6 * u, 10, '#ffffff', left ? 'right' : 'left');
    }
  }
  requestAnimationFrame(draw);
}
ask(); requestAnimationFrame(draw);
</script></body></html>)rawliteral";

WebServer server(80);

void sendTargets() {
  String s = String("{\"r\":") + RANGE + ",\"ok\":" + (lastFrame && millis() - lastFrame < 5000 ? 1 : 0)
           + ",\"near\":" + (coming ? 1 : 0) + ",\"t\":[";
  for (int i = 0; i < targets; i++) {
    if (i) s += ",";
    s += String("[") + target[i].angle * FLIP + "," + target[i].distance + "," + target[i].speed + "]";
  }
  server.send(200, "application/json", s + "]}");
}

void setup() {
  Serial1.begin(115200, SERIAL_8N1, 20, 21);       // our RX is 20, our TX is 21
  Serial1.setTimeout(500);
  delay(1500);                                     // the module needs a moment to wake up
  for (int i = 0; i < 5 && !rangeSet; i++) rangeSet = setRange();

  WiFi.softAP(WIFI_NAME, WIFI_PASS);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);              // many of these tiny boards are steadier like this
  server.on("/", []() { server.send(200, "text/html", PAGE); });
  server.on("/targets", sendTargets);
  server.begin();                                  // the page: http://192.168.4.1
}

void loop() {
  while (Serial1.available())
    if (readByte(Serial1.read())) lastFrame = millis();
  if (millis() - lastFrame > 3000) { targets = 0; coming = false; }     // silence: nobody there
  server.handleClient();
}
