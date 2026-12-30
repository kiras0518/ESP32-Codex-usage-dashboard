#include "web_server.h"
#include "../storage/settings.h"
#include "../models/usage_data.h"
#include "../models/dashboard_status.h"
#include "../display/display.h"
#include "../display/mascot.h"
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <Arduino.h>
#include <WiFi.h>
#include <string.h>

static AsyncWebServer g_server(80);
static UsageData      g_usage = {};
static DashboardStatus g_dashboard = {};
static bool g_statusReachable = true;
static bool g_proxyConfigured = false;
static bool g_settingsChanged = false;
static portMUX_TYPE g_dashboardMux = portMUX_INITIALIZER_UNLOCKED;

static constexpr size_t SETTINGS_BODY_MAX = 2200;
static volatile bool g_restartRequested = false;
static volatile uint32_t g_restartRequestedAt = 0;

static constexpr uint32_t PORTAL_IN_USE_MS = 60000;
static volatile bool g_portalUsed = false;
static volatile uint32_t g_portalUsedAt = 0;

struct SettingsPostBody {
    size_t length;
    bool rejected;
    char data[SETTINGS_BODY_MAX + 1];
};

static const char HTML_PAGE[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html lang="zh-Hant">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Codex Dashboard</title>
<style>
*{box-sizing:border-box}
body{margin:auto;max-width:940px;padding:24px 16px 48px;background:#0a1016;color:#edf4ff;font:15px/1.55 system-ui,sans-serif;color-scheme:dark}
header,.row,.toggle,footer{display:flex;align-items:center;justify-content:space-between;gap:10px}
header{margin-bottom:22px;justify-content:flex-start}
b{font:700 22px monospace;background:#8df2da;color:#09251e;padding:11px;border-radius:14px}
h1,h2,p{margin:0}h1{font-size:23px;letter-spacing:-.6px}h2{font-size:17px}
small,p,#ts{color:#a7b8c9;font-size:13px}
main{display:grid;grid-template-columns:1fr 1fr;gap:16px;align-items:start}
section{border:1px solid #263543;background:#121c26;border-radius:19px;padding:19px;margin-bottom:16px;min-width:0}
summary{cursor:pointer;color:#95e8d6;padding:12px 0}
.field,label{display:block;margin-top:14px;font-size:14px}
input,button{font:inherit;border:1px solid #384958;border-radius:10px;padding:11px 12px;min-height:44px}
input{width:100%;margin-top:6px;background:#0a121b;font-size:16px}
:focus-visible{outline:2px solid #8df2da;outline-offset:2px}
input[type=checkbox]{width:22px;height:22px;min-height:0;margin:0;accent-color:#8df2da}
.toggle{flex-direction:row-reverse;min-height:40px;margin-top:5px}
button{cursor:pointer;background:#203040;color:#e9f3ff}
button:disabled{opacity:.5}
#save{background:#8df2da;color:#082b24;font-weight:700;flex:1}
#restartButton{display:none;background:#ffd18b;color:#251908}
#status{margin:10px 0}
canvas{display:block;width:100%;border:5px solid #020609;border-radius:12px;margin:15px 0}
#reset{color:#ffaba5;background:none;border:0}
#ts{margin-top:8px}
@media(max-width:720px){main{display:flex;flex-direction:column;gap:0}article{width:100%}section{padding:16px}body{padding:18px 12px}}
</style></head>
<body>
<header><b aria-hidden="true">&gt;_</b><div><h1>Codex Dashboard</h1><small>ESP32-Codex-Dashboard</small></div></header>
<main>
<article>
<section>
<h2>連接 Wi-Fi</h2>
<p>選用與電腦同一區網的 2.4 GHz 網路。儲存後請重新啟動裝置。</p>
<div id="wifiList"></div>
<details><summary>其他網路（最多 4 組）</summary><div id="extras"></div></details>
<details id="proxySetup"><summary>Codex Proxy 與熱點設定</summary>
<label>代理網址<input id="proxyUrl" type="url" placeholder="http://192.168.x.x:8787/usage"></label>
<label>配對金鑰<input id="proxyToken" type="password" placeholder="留空保留原金鑰"></label>
<p>請勿輸入 OpenAI 登入憑證。</p>
<label>用量更新間隔（秒）<input type="number" id="refreshMs" min="5" step="1"></label>
<label>設定熱點密碼<input type="password" id="apPassword" placeholder="至少 8 個字元，留空不變"></label>
</details>
</section>
<section><h2>螢幕顯示</h2>
<label class="toggle"><input type="checkbox" id="showUsagePct">主要用量百分比</label>
<label class="toggle"><input type="checkbox" id="showProgressBar">進度條</label>
<label class="toggle"><input type="checkbox" id="show7dPct">7 天用量</label>
<label class="toggle"><input type="checkbox" id="showResetTime">額度重置時間</label>
<footer><button id="save" disabled onclick="saveSettings()">儲存設定</button>
<button id="restartButton" onclick="restartDevice()">重新啟動</button></footer>
<div role="status" id="status"></div>
</section>
</article>
<article>
<section><div class="row"><h2>螢幕預覽</h2><button onclick="refreshNow()">更新用量</button></div>
<canvas id="oled" width="640" height="340"></canvas>
<div id="ts">等待裝置回應…</div></section>
<details><summary>裝置管理</summary><button id="reset" onclick="resetSettings()">清除設定並恢復預設值</button></details>
</article></main>
<script>
const S = 2, W = 320, H = 170;
let cfg = {}, live = {};
let touched = false;  // used since the last poll; the device then pauses its Wi-Fi search

function setStatus(msg, ok) {
  const el = document.getElementById('status');
  el.style.color = ok === false ? '#f87171' : '#34d399';
  el.textContent = msg;
  if (ok !== false) setTimeout(() => { el.textContent = ''; }, 3000);
}

function setRestartRequired(required) {
  document.getElementById('restartButton').style.display = required ? 'inline-block' : 'none';
}

async function loadSettings() {
  try {
    const r = await fetch('/api/settings');
    cfg = await r.json();
    document.getElementById('showUsagePct').checked   = !!cfg.showUsagePct;
    document.getElementById('showProgressBar').checked = !!cfg.showProgressBar;
    document.getElementById('show7dPct').checked      = !!cfg.show7dPct;
    document.getElementById('showResetTime').checked  = !!cfg.showResetTime;
    const wifi = cfg.wifi || [];
    const list = document.getElementById('wifiList');
    const extras = document.getElementById('extras');
    list.innerHTML = extras.innerHTML = '';
    for (let i = 0; i < 4; i++) {
      (i ? extras : list).insertAdjacentHTML('beforeend',
        '<div class="field"><span>WiFi ' + (i+1) + '</span>' +
        '<input type="text" id="wifiSsid' + i + '" placeholder="網路名稱 SSID">' +
        '<input type="password" id="wifiPass' + i + '" placeholder="Wi-Fi 密碼，留空不變" style="margin-top:6px">' +
        '</div>');
      document.getElementById('wifiSsid' + i).value = (wifi[i] && wifi[i].ssid) || '';
    }
    document.getElementById('proxyUrl').value    = cfg.proxyUrl   || '';
    document.getElementById('proxyToken').value  = '';
    if (!cfg.proxyUrl) document.getElementById('proxySetup').open = true;  // required on first setup
    document.getElementById('refreshMs').value   = (cfg.refreshMs || 30000) / 1000;
    document.getElementById('apPassword').value  = '';
    document.getElementById('save').disabled = false;
  } catch(e) { setStatus('設定讀取失敗，請重新整理', false); }
}

async function loadStatus() {
  const query = touched ? '?editing=1' : '';
  touched = false;
  try {
    const r = await fetch('/api/status' + query);
    live = await r.json();
    const fh = live.fiveHour || {}, sd = live.sevenDay || {};
    let label = live.valid
      ? (fh.available ? '5 小時 ' + (fh.utilization||0) + '%' : '') +
        (sd.available ? ' · 7 天 ' + sd.utilization + '%' : '') + (live.stale ? ' · 上次資料' : '')
      : '等待用量資料，請確認 Wi-Fi 與代理連線。';
    document.getElementById('ts').textContent = label.trim();
    drawPreview();
  } catch(e) { document.getElementById('ts').textContent = '裝置連線中斷'; }
}

async function saveSettings() {
  const body = {
    showUsagePct:    document.getElementById('showUsagePct').checked,
    showProgressBar: document.getElementById('showProgressBar').checked,
    show7dPct:       document.getElementById('show7dPct').checked,
    showResetTime:   document.getElementById('showResetTime').checked,
    proxyUrl:        document.getElementById('proxyUrl').value.trim(),
    refreshMs:       1000 * Number(document.getElementById('refreshMs').value) || 30000,
  };
  body.wifi = [];
  for (let i = 0; i < 4; i++) {
    const slot = { ssid: document.getElementById('wifiSsid' + i).value.trim() };
    const pw = document.getElementById('wifiPass' + i).value;
    if (pw) slot.password = pw;
    body.wifi.push(slot);
  }
  const ap = document.getElementById('apPassword').value;
  const pt = document.getElementById('proxyToken').value.trim();
  if (ap) body.apPassword   = ap;
  if (pt) body.proxyToken   = pt;

  try {
    const r = await fetch('/api/settings', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body)
    });
    if (r.ok) {
      const result = await r.json();
      cfg = Object.assign(cfg, body);
      setRestartRequired(!!result.restartRequired);
      setStatus(result.restartRequired
        ? '已儲存，請重新啟動以套用網路設定。'
        : '已套用設定');
      drawPreview();
    } else setStatus('儲存失敗，請檢查輸入內容', false);
  } catch(e) { setStatus('儲存失敗，請檢查輸入內容', false); }
}

async function resetSettings() {
  if (!confirm('確定清除所有 Wi-Fi、配對金鑰與顯示設定？')) return;
  try {
    const r = await fetch('/api/reset', { method: 'POST' });
    if (r.ok) {
      const result = await r.json();
      setRestartRequired(!!result.restartRequired);
      setStatus('已清除，請重新啟動。');
      await loadSettings();
    }
    else setStatus('清除失敗', false);
  } catch(e) { setStatus('清除失敗', false); }
}

async function refreshNow() {
  try {
    await fetch('/api/refresh', { method: 'POST' });
    setTimeout(loadStatus, 2000);
  } catch(e) {}
}

async function restartDevice() {
  if (!confirm('確定重新啟動？熱點會暫時中斷。')) return;
  try {
    const r = await fetch('/api/restart', { method: 'POST' });
    touched = false;
    if (r.ok) setStatus('正在重新啟動…');
    else setStatus('重新啟動失敗', false);
  } catch(e) { setStatus('請重新連接設定熱點'); }
}

// Still mascot frames from the device: 8-byte header (w, h, x, y as uint16 LE),
// then big-endian RGB565 on COL_BG, which is cleared here. A failed load is
// retried on a later redraw.
const mascotFrames = {}, MASCOT_RETRY_MS = 5000, MASCOT_BG = 0x1086;
function mascotStill(screen) {
  const name = screen === 'working' ? 'run_right' : screen;
  const entry = mascotFrames[name] || (mascotFrames[name] = { nextTry: 0 });
  if (!entry.frame && Date.now() >= entry.nextTry) {
    entry.nextTry = Infinity;
    loadMascot(name).then(frame => { entry.frame = frame; drawPreview(); })
      .catch(() => { entry.nextTry = Date.now() + MASCOT_RETRY_MS; });
  }
  return entry.frame;
}
async function loadMascot(name) {
  const res = await fetch('/api/mascot?name=' + name);
  if (!res.ok) throw new Error('mascot ' + res.status);
  const data = new DataView(await res.arrayBuffer());
  const w = data.getUint16(0, true), h = data.getUint16(2, true);
  const canvas = document.createElement('canvas');
  canvas.width = w; canvas.height = h;
  const ctx = canvas.getContext('2d'), image = ctx.createImageData(w, h);
  for (let i = 0; i < w * h; i++) {
    const c = data.getUint16(8 + i * 2), r = c >> 11, g = (c >> 5) & 63, b = c & 31;
    image.data.set([r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2, c === MASCOT_BG ? 0 : 255], i * 4);
  }
  ctx.putImageData(image, 0, 0);
  return { canvas, x: data.getUint16(4, true), y: data.getUint16(6, true) };
}

function drawPreview() {
  const canvas = document.getElementById('oled');
  const ctx = canvas.getContext('2d');
  const ACCENT = '#c7a5ff', MUTED = '#bbc5ee', TEXT = '#fff', GREEN = '#59f5c3';
  ctx.fillStyle = '#101330';
  ctx.fillRect(0, 0, W * S, H * S);
  const d = live.dashboard || {}, screen = d.screen || 'idle';
  const fh = live.fiveHour || {}, sd = live.sevenDay || {};
  const options = {
    showUsagePct: document.getElementById('showUsagePct').checked,
    showProgressBar: document.getElementById('showProgressBar').checked,
    show7dPct: document.getElementById('show7dPct').checked,
    showResetTime: document.getElementById('showResetTime').checked,
  };
  const font = (n, bold=false) => ctx.font = (bold ? 'bold ' : '') + (n*S) + 'px monospace';
  const label = (v,x,y,c=TEXT,n=12,b=false) => { ctx.fillStyle=c; font(n,b); ctx.fillText(v || '',x*S,y*S); };
  const usageColor = p => p>80?'#ff668b':p>60?'#ffd45a':p>30?'#65d9ff':GREEN;
  const bar = (x,y,w,p) => { ctx.fillStyle='#292524';ctx.fillRect(x*S,y*S,w*S,7*S);ctx.fillStyle=usageColor(p);ctx.fillRect(x*S,y*S,Math.round(w*Math.min(p||0,100)/100)*S,7*S); };
  const resetAt = block => {
    if (!block || !block.resetsAt) return NaN;
    let at = new Date(block.resetsAt).getTime();
    if (!Number.isFinite(at)) {
      const m = block.resetsAt.match(/^(\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2}):(\d{2})/);
      if (m) at = Date.UTC(+m[1], +m[2]-1, +m[3], +m[4], +m[5], +m[6]);
    }
    return at;
  };
  const reset = block => {
    if (!block || !block.resetsAt) return '';
    const at = resetAt(block);
    if (!Number.isFinite(at)) return '--:--';
    const minutes = Math.max(0, Math.floor((at - Date.now()) / 60000));
    return Math.floor(minutes / 60) + ':' + String(minutes % 60).padStart(2,'0');
  };
  // Same still frame and position as the LCD; drawn once it has loaded.
  const mascot = (dx=0) => {
    const m = mascotStill(screen);
    if (!m) return;
    ctx.imageSmoothingEnabled = false;
    ctx.globalAlpha = screen==='sleep' ? 9/16 : 1;
    ctx.drawImage(m.canvas, (16+dx+m.x)*S, (30+m.y)*S, m.canvas.width*S, m.canvas.height*S);
    ctx.globalAlpha = 1;
    if(screen==='sleep')label('Z z',134,60,MUTED,13,true);
  };
  const title = (suffix) => {ctx.fillStyle='#292524';ctx.fillRect(0,0,W*S,18*S);label((d.project||'CODEX')+'   '+suffix,6,13,MUTED,10,true);if((d.activeCount||0)>1)label('+'+(d.activeCount-1),275,13,ACCENT,10,true);};
  const elapsed = () => {const s=d.elapsedSec||0;return Math.floor(s/60)+':'+String(s%60).padStart(2,'0');};
  const tokens = value => {if(value<1000)return String(value);if(value<1000000)return value%1000===0?(value/1000)+'k':(value/1000).toFixed(1)+'k';return (value/1000000).toFixed(1)+'m';};

  if(screen==='usage') {
    title('USAGE');
    const card = (name,b,y) => {
      const at = resetAt(b), now = Date.now();
      label(name,14,y+13,MUTED,11,true);
      if(options.showResetTime&&b.resetsAt){
        const tz={timeZone:'Asia/Taipei',hourCycle:'h23',hour:'2-digit',minute:'2-digit'};
        if(Number.isFinite(at)&&at-now>=86400000)Object.assign(tz,{month:'2-digit',day:'2-digit'});
        const when=Number.isFinite(at)?new Date(at).toLocaleString('en-US',tz).replace(',',''):'--:--';
        ctx.textAlign='right';label('resets '+when,306,y+13,MUTED,10);
        const sec=Math.max(0,Math.floor((at-now)/1000));
        const cd=!Number.isFinite(at)?'--:--':sec>=86400?Math.floor(sec/86400)+'d '+Math.floor(sec%86400/3600)+'h':Math.floor(sec/3600)+':'+String(Math.floor(sec%3600/60)).padStart(2,'0');
        label(cd,306,y+38,TEXT,11);ctx.textAlign='left';
      }
      const p=b.available?(b.utilization||0):0;
      label(b.available?p+'%':'--',14,y+42,b.available?(usageColor(p)):MUTED,20,true);
      if(options.showProgressBar&&b.available)bar(96,y+29,156,p);
    };
    card('CODEX 5H',fh,26);
    if(options.show7dPct){ctx.fillStyle='#394775';ctx.fillRect(14*S,87*S,292*S,1*S);card('CODEX 7D',sd,92);}
    const sc=live.stale?'#ffd45a':GREEN;ctx.fillStyle=sc;ctx.beginPath();ctx.arc(18*S,162*S,3*S,0,7);ctx.fill();
    label(live.stale?'STALE':'LIVE',26,166,sc,10,true);label('updated '+(live.timestamp||'--:--:--'),76,166,MUTED,10);return;
  }
  if(screen==='sleep'){mascot();label(new Date().toLocaleTimeString([],{hourCycle:'h23',hour:'2-digit',minute:'2-digit'}),172,82,MUTED,32,true);label('Nothing running',172,116,'#909bc5',11);return;}
  title(screen.toUpperCase()); mascot(screen==='thinking'?-10:0);
  if(screen==='idle') {const u=fh.available?fh:sd,p=u.available?(u.utilization||0):0;if(options.showUsagePct){label(fh.available?'5h usage':'7d usage',184,48,MUTED,11);label(u.available?p+'%':'--',184,92,u.available?usageColor(p):MUTED,30,true);}if(options.showProgressBar&&u.available)bar(184,111,112,p);if(options.showResetTime&&u.resetsAt)label('reset in '+reset(u),184,138,MUTED,10);if(live.stale)label('STALE',8,160,'#ffd45a',10,true);}
  if(screen==='thinking'){const stale=(d.metricsAgeSec||0)>300;label('Thinking...',172,47,TEXT,20,true);label('Elapsed',172,78,MUTED,11);label(elapsed(),264,78,TEXT,11);label('Tokens',172,104,MUTED,11);label(d.metricsAvailable?(stale?'~':'')+tokens(d.contextTokens||0):'--',264,104,stale?MUTED:TEXT,11);label('Model',172,130,MUTED,11);label((d.model||'--').slice(0,14),230,130,d.model?TEXT:MUTED,10);}
  if(screen==='working'){label(d.tool||'Tool',172,48,ACCENT,15,true);label((d.target||'').slice(0,20),172,76,TEXT,10);if(d.tasksTotal)label('Tasks '+d.tasksDone+' / '+d.tasksTotal,172,105,MUTED,11);label(elapsed(),264,140,MUTED,10);}
  if(screen==='done'){label('All done',172,61,GREEN,21,true);label('Time  '+elapsed(),172,98,MUTED,11);}
  if(screen==='error'){label('Stopped',172,58,'#ff668b',20,true);label((d.message||'Codex stopped').slice(0,20),172,93,MUTED,10);}
  if(screen==='offline'){label('Proxy offline',172,62,'#ffd45a',18,true);label('Keeping last usage',172,96,MUTED,10);}
}

document.querySelectorAll('input[type=checkbox]').forEach(el => {
  el.addEventListener('change', drawPreview);
});

for (const type of ['pointerdown', 'keydown', 'input'])
  document.addEventListener(type, () => { touched = true; });

loadSettings().then(drawPreview);
loadStatus();
setInterval(loadStatus, 1000);
</script>
</body>
</html>
)rawhtml";

// ── Route handlers ──────────────────────────────────────────────────

static bool isApRequest(AsyncWebServerRequest* req) {
    return req && req->client() && req->client()->localIP() == WiFi.softAPIP();
}

static bool requireApRequest(AsyncWebServerRequest* req) {
    if (isApRequest(req)) return true;
    req->send(403, "application/json",
              "{\"error\":\"configuration portal is only available at 192.168.4.1\"}");
    return false;
}

static void markPortalUsed() {
    g_portalUsedAt = millis();
    g_portalUsed = true;
}

static void handleRoot(AsyncWebServerRequest* req) {
    if (!requireApRequest(req)) return;
    markPortalUsed();
    AsyncWebServerResponse* response = req->beginResponse(200, "text/html", HTML_PAGE);
    response->addHeader("Cache-Control", "no-store");
    req->send(response);
}

static void handleGetMascot(AsyncWebServerRequest* req) {
    if (!requireApRequest(req)) return;
    const uint8_t* data = nullptr;
    size_t len = 0;
    if (!req->hasParam("name") || !mascotStill(req->getParam("name")->value().c_str(), &data, &len)) {
        req->send(404, "application/json", "{\"error\":\"unknown mascot\"}");
        return;
    }
    AsyncWebServerResponse* response = req->beginResponse(200, "application/octet-stream", data, len);
    response->addHeader("Cache-Control", "no-store");
    req->send(response);
}

static void handleGetSettings(AsyncWebServerRequest* req) {
    if (!requireApRequest(req)) return;
    const Settings s = settingsGet();
    JsonDocument doc;
    doc["proxyUrl"]        = s.proxyUrl;
    doc["proxyToken"]      = "";            // never echoed
    JsonArray wifi = doc["wifi"].to<JsonArray>();
    for (int i = 0; i < WIFI_SLOTS; i++) {
        JsonObject o = wifi.add<JsonObject>();
        o["ssid"] = wifiSsidAt(s, i);       // passwords never echoed
    }
    doc["apPassword"]      = "";            // never echoed
    doc["refreshMs"]       = s.refreshMs;
    doc["showUsagePct"]    = s.showUsagePct;
    doc["showProgressBar"] = s.showProgressBar;
    doc["show7dPct"]       = s.show7dPct;
    doc["showResetTime"]   = s.showResetTime;

    String out;
    serializeJson(doc, out);
    AsyncWebServerResponse* response = req->beginResponse(200, "application/json", out);
    response->addHeader("Cache-Control", "no-store");
    req->send(response);
}

static void handleGetStatus(AsyncWebServerRequest* req) {
    if (!requireApRequest(req)) return;
    // The page polls every second, also when nobody looks at it.
    if (req->hasParam("editing")) markPortalUsed();

    UsageData usage;
    DashboardStatus dashboard;
    bool reachable, proxyConfigured;
    portENTER_CRITICAL(&g_dashboardMux);
    usage = g_usage;
    dashboard = g_dashboard;
    reachable = g_statusReachable;
    proxyConfigured = g_proxyConfigured;
    portEXIT_CRITICAL(&g_dashboardMux);

    JsonDocument doc;
    doc["valid"]     = usage.valid;
    doc["timestamp"] = usage.timestamp;
    doc["model"]     = usage.model;
    doc["stale"]     = usage.stale;
    JsonObject d = doc["dashboard"].to<JsonObject>();
    d["screen"] = displayScreenName();
    d["revision"] = dashboard.revision;
    d["state"] = dashboard.state;
    d["project"] = dashboard.project;
    d["tool"] = dashboard.tool;
    d["target"] = dashboard.target;
    d["message"] = dashboard.message;
    d["elapsedSec"] = dashboard.elapsedSec;
    d["model"] = dashboard.model;
    d["contextTokens"] = dashboard.contextTokens;
    d["contextWindow"] = dashboard.contextWindow;
    d["contextPct"] = dashboard.contextPct;
    d["metricsAvailable"] = dashboard.metricsAvailable;
    d["metricsAgeSec"] = dashboard.metricsAgeSec;
    d["tasksDone"] = dashboard.tasksDone;
    d["tasksTotal"] = dashboard.tasksTotal;
    d["activeCount"] = dashboard.activeCount;
    d["reachable"] = reachable;
    d["proxyConfigured"] = proxyConfigured;

    auto addBlock = [&](const char* key, const UsageBlock& b) {
        JsonObject o = doc[key].to<JsonObject>();
        o["utilization"] = b.utilization;
        o["resetsAt"]    = b.resetsAt;
        o["available"]   = b.available;
    };
    addBlock("fiveHour",    usage.fiveHour);
    addBlock("sevenDay",    usage.sevenDay);

    String out;
    serializeJson(doc, out);
    AsyncWebServerResponse* response = req->beginResponse(200, "application/json", out);
    response->addHeader("Cache-Control", "no-store");
    req->send(response);
}

static bool validOptionalString(JsonDocument& doc, const char* key, size_t maxLen,
                                AsyncWebServerRequest* req) {
    if (doc[key].isNull()) return true;
    if (!doc[key].is<const char*>()) {
        String error = String("{\"error\":\"") + key + " must be a string\"}";
        req->send(400, "application/json", error);
        return false;
    }
    const char* value = doc[key].as<const char*>();
    if (!value || strlen(value) > maxLen) {
        String error = String("{\"error\":\"") + key + " is too long\"}";
        req->send(400, "application/json", error);
        return false;
    }
    return true;
}

static bool validOptionalBool(JsonDocument& doc, const char* key,
                              AsyncWebServerRequest* req) {
    if (doc[key].isNull() || doc[key].is<bool>()) return true;
    String error = String("{\"error\":\"") + key + " must be a boolean\"}";
    req->send(400, "application/json", error);
    return false;
}

static void markSettingsChanged() {
    portENTER_CRITICAL(&g_dashboardMux);
    g_settingsChanged = true;
    portEXIT_CRITICAL(&g_dashboardMux);
}

static void applySettingsJson(const char* buf, size_t len, AsyncWebServerRequest* req) {
    JsonDocument doc;
    if (deserializeJson(doc, buf, len)) {
        req->send(400, "application/json", "{\"error\":\"parse error\"}");
        return;
    }

    if (!doc.is<JsonObject>()) {
        req->send(400, "application/json", "{\"error\":\"JSON object required\"}");
        return;
    }
    if (!validOptionalString(doc, "proxyUrl", sizeof(Settings::proxyUrl) - 1, req)
        || !validOptionalString(doc, "proxyToken", sizeof(Settings::proxyToken) - 1, req)
        || !validOptionalString(doc, "apPassword", sizeof(Settings::apPassword) - 1, req)
        || !validOptionalBool(doc, "showUsagePct", req)
        || !validOptionalBool(doc, "showProgressBar", req)
        || !validOptionalBool(doc, "show7dPct", req)
        || !validOptionalBool(doc, "showResetTime", req))
        return;

    if (!doc["proxyUrl"].isNull()) {
        const char* url = doc["proxyUrl"].as<const char*>();
        if (url[0] && strncmp(url, "http://", 7) != 0 && strncmp(url, "https://", 8) != 0) {
            req->send(400, "application/json",
                      "{\"error\":\"proxyUrl must use http:// or https://\"}");
            return;
        }
    }
    if (!doc["apPassword"].isNull()) {
        const char* password = doc["apPassword"].as<const char*>();
        if (password[0] && strlen(password) < 8) {
            req->send(400, "application/json",
                      "{\"error\":\"apPassword must be at least 8 characters\"}");
            return;
        }
    }
    if (!doc["refreshMs"].isNull()) {
        if (!doc["refreshMs"].is<uint32_t>()) {
            req->send(400, "application/json", "{\"error\":\"refreshMs must be an integer\"}");
            return;
        }
        uint32_t refreshMs = doc["refreshMs"].as<uint32_t>();
        if (refreshMs < 5000 || refreshMs > 3600000) {
            req->send(400, "application/json",
                      "{\"error\":\"refreshMs must be between 5000 and 3600000\"}");
            return;
        }
    }
    if (!doc["wifi"].isNull()) {
        if (!doc["wifi"].is<JsonArray>() || doc["wifi"].size() > WIFI_SLOTS) {
            req->send(400, "application/json", "{\"error\":\"wifi must contain at most 4 entries\"}");
            return;
        }
        for (JsonVariant entry : doc["wifi"].as<JsonArray>()) {
            if (!entry.is<JsonObject>()) {
                req->send(400, "application/json", "{\"error\":\"invalid wifi entry\"}");
                return;
            }
            JsonObject wifi = entry.as<JsonObject>();
            if ((!wifi["ssid"].isNull()
                 && (!wifi["ssid"].is<const char*>() || strlen(wifi["ssid"].as<const char*>()) > 63))
                || (!wifi["password"].isNull()
                    && (!wifi["password"].is<const char*>() || strlen(wifi["password"].as<const char*>()) > 63))) {
                req->send(400, "application/json", "{\"error\":\"invalid wifi field\"}");
                return;
            }
        }
    }

    Settings s = settingsGet();
    bool restartRequired = false;

    if (!doc["proxyUrl"].isNull())
        snprintf(s.proxyUrl, sizeof(s.proxyUrl), "%s", doc["proxyUrl"].as<const char*>());
    if (!doc["proxyToken"].isNull()) {
        const char* pt = doc["proxyToken"].as<const char*>();
        if (pt && strlen(pt) > 0)
            snprintf(s.proxyToken, sizeof(s.proxyToken), "%s", pt);
    }
    if (doc["wifi"].is<JsonArray>()) {
        JsonArray wifi = doc["wifi"].as<JsonArray>();
        for (int i = 0; i < WIFI_SLOTS && i < (int)wifi.size(); i++) {
            JsonObject o = wifi[i].as<JsonObject>();
            if (o.isNull()) continue;
            if (!o["ssid"].isNull()) {                  // SSID set even if empty (clears slot)
                const char* ssid = o["ssid"].as<const char*>();
                if (strcmp(wifiSsidAt(s, i), ssid) != 0) restartRequired = true;
                wifiSetSsidAt(s, i, ssid);
            }
            const char* pw = o["password"].as<const char*>();
            if (pw && strlen(pw) > 0) {                 // password only if provided
                if (strcmp(wifiPassAt(s, i), pw) != 0) restartRequired = true;
                wifiSetPassAt(s, i, pw);
            }
        }
    }
    if (!doc["apPassword"].isNull()) {
        const char* pw = doc["apPassword"].as<const char*>();
        if (pw && strlen(pw) >= 8) {
            if (strcmp(s.apPassword, pw) != 0) restartRequired = true;
            snprintf(s.apPassword, sizeof(s.apPassword), "%s", pw);
        }
    }
    if (!doc["refreshMs"].isNull())
        s.refreshMs = doc["refreshMs"].as<uint32_t>();
    if (!doc["showUsagePct"].isNull())    s.showUsagePct    = doc["showUsagePct"].as<bool>();
    if (!doc["showProgressBar"].isNull()) s.showProgressBar = doc["showProgressBar"].as<bool>();
    if (!doc["show7dPct"].isNull())       s.show7dPct       = doc["show7dPct"].as<bool>();
    if (!doc["showResetTime"].isNull())   s.showResetTime   = doc["showResetTime"].as<bool>();

    settingsSave(s);
    markSettingsChanged();
    req->send(200, "application/json", restartRequired
        ? "{\"ok\":true,\"restartRequired\":true}"
        : "{\"ok\":true,\"restartRequired\":false}");
}

static void handlePostSettingsBody(AsyncWebServerRequest* req, uint8_t* data,
                                   size_t len, size_t index, size_t total) {
    if (!isApRequest(req)) {
        if (index == 0) requireApRequest(req);
        return;
    }

    SettingsPostBody* body = static_cast<SettingsPostBody*>(req->_tempObject);
    if (index == 0) {
        body = static_cast<SettingsPostBody*>(calloc(1, sizeof(SettingsPostBody)));
        if (!body) {
            req->send(503, "application/json", "{\"error\":\"out of memory\"}");
            return;
        }
        req->_tempObject = body;
        if (total > SETTINGS_BODY_MAX) {
            body->rejected = true;
            req->send(413, "application/json", "{\"error\":\"request body too large\"}");
            return;
        }
    }
    if (!body || body->rejected) return;
    if (index != body->length || len > SETTINGS_BODY_MAX - body->length) {
        body->rejected = true;
        req->send(400, "application/json", "{\"error\":\"invalid request body\"}");
        return;
    }
    memcpy(body->data + body->length, data, len);
    body->length += len;
    if (index + len >= total) {
        body->data[body->length] = '\0';
        req->_tempObject = nullptr;
        applySettingsJson(body->data, body->length, req);
        free(body);
    }
}

static void handleReset(AsyncWebServerRequest* req) {
    if (!requireApRequest(req)) return;
    settingsReset();
    markSettingsChanged();
    req->send(200, "application/json", "{\"ok\":true,\"restartRequired\":true}");
}

static void handleRefresh(AsyncWebServerRequest* req) {
    if (!requireApRequest(req)) return;
    extern volatile bool g_forceRefresh;
    g_forceRefresh = true;
    req->send(200, "application/json", "{\"ok\":true}");
}

static void handleRestart(AsyncWebServerRequest* req) {
    if (!requireApRequest(req)) return;
    g_restartRequestedAt = millis();
    g_restartRequested = true;
    req->send(202, "application/json", "{\"ok\":true}");
}

// ── Public ──────────────────────────────────────────────────────────

void webServerStart(UsageData& usageData) {
    portENTER_CRITICAL(&g_dashboardMux);
    g_usage = usageData;
    portEXIT_CRITICAL(&g_dashboardMux);

    g_server.on("/",             HTTP_GET, handleRoot);
    g_server.on("/api/settings", HTTP_GET, handleGetSettings);
    g_server.on("/api/status",   HTTP_GET, handleGetStatus);
    g_server.on("/api/mascot",   HTTP_GET, handleGetMascot);

    g_server.on("/api/settings", HTTP_POST,
        [](AsyncWebServerRequest* req) {
            if (req->contentLength() == 0 && requireApRequest(req))
                req->send(400, "application/json", "{\"error\":\"request body required\"}");
        },
        nullptr,
        handlePostSettingsBody);

    g_server.on("/api/reset", HTTP_POST,
        [](AsyncWebServerRequest* req) { handleReset(req); });

    g_server.on("/api/refresh", HTTP_POST,
        [](AsyncWebServerRequest* req) { handleRefresh(req); });

    g_server.on("/api/restart", HTTP_POST,
        [](AsyncWebServerRequest* req) { handleRestart(req); });

    g_server.onNotFound([](AsyncWebServerRequest* req) {
        if (requireApRequest(req)) req->send(404);
    });
    g_server.begin();
    Serial.println("[Web] Server started on port 80");
}

void webServerUpdateDashboard(const UsageData& usage, const DashboardStatus& status,
                              bool reachable, bool proxyConfigured) {
    portENTER_CRITICAL(&g_dashboardMux);
    g_usage = usage;
    g_dashboard = status;
    g_statusReachable = reachable;
    g_proxyConfigured = proxyConfigured;
    portEXIT_CRITICAL(&g_dashboardMux);
}

bool webServerConsumeSettingsChanged() {
    portENTER_CRITICAL(&g_dashboardMux);
    bool changed = g_settingsChanged;
    g_settingsChanged = false;
    portEXIT_CRITICAL(&g_dashboardMux);
    return changed;
}

bool webServerPortalInUse() {
    return g_portalUsed && millis() - g_portalUsedAt < PORTAL_IN_USE_MS;
}

void webServerTick() {
    if (g_restartRequested && millis() - g_restartRequestedAt >= 750) ESP.restart();
}
