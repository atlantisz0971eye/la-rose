// Admin page served at "/". Plain HTML + JS, talks to the /api endpoints.
#pragma once
#include <Arduino.h>

const char ADMIN_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="zh">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>La Rose 设备后台</title>
<style>
  :root { --bg:#f6f5f2; --card:#fff; --ink:#1d1d1f; --mute:#6b6b70; --line:#e3e1dc; --accent:#b3263a; }
  @media (prefers-color-scheme: dark) {
    :root { --bg:#161617; --card:#222224; --ink:#f2f2f3; --mute:#a0a0a6; --line:#38383c; --accent:#ef6b7d; }
  }
  * { box-sizing: border-box; }
  body { margin:0; padding:16px; background:var(--bg); color:var(--ink);
         font:15px/1.5 -apple-system, "PingFang SC", system-ui, sans-serif; }
  main { max-width:720px; margin:0 auto; display:grid; gap:14px; }
  h1 { font-size:20px; margin:4px 0; }
  h2 { font-size:13px; margin:0 0 10px; color:var(--mute); font-weight:600; letter-spacing:.04em; }
  section { background:var(--card); border:1px solid var(--line); border-radius:12px; padding:14px 16px; }
  dl { display:grid; grid-template-columns:auto 1fr; gap:4px 16px; margin:0; }
  dt { color:var(--mute); } dd { margin:0; text-align:right; font-variant-numeric:tabular-nums; word-break:break-all; }
  .row { display:flex; flex-wrap:wrap; gap:8px; align-items:center; }
  select, input, button { font:inherit; padding:7px 10px; border-radius:8px; border:1px solid var(--line);
                          background:var(--bg); color:var(--ink); }
  input { flex:1; min-width:140px; }
  button { background:var(--accent); border-color:var(--accent); color:#fff; cursor:pointer; }
  button:disabled { opacity:.5; cursor:default; }
  .imu { display:grid; grid-template-columns:repeat(3,1fr); gap:8px; }
  .imu div { background:var(--bg); border-radius:8px; padding:8px 10px; }
  .imu b { display:block; font-size:12px; color:var(--mute); font-weight:500; }
  .imu span { font-variant-numeric:tabular-nums; font-size:17px; }
  #shot { display:block; width:100%; max-width:480px; border-radius:8px; background:var(--bg);
          aspect-ratio:4/3; object-fit:contain; margin-bottom:10px; }
  label.check { display:flex; align-items:center; gap:6px; }
  label.check input { flex:none; min-width:0; }
  .dot { display:inline-block; width:8px; height:8px; border-radius:50%; background:#999; margin-right:6px; }
  .dot.on { background:#2e9e5b; }
  p.note { color:var(--mute); margin:8px 0 0; font-size:13px; }
  ul { margin:0; padding-left:18px; }
  ul.saved { list-style:none; padding:0; margin:0 0 10px; }
  ul.saved li { display:flex; align-items:center; gap:8px; padding:6px 0; border-bottom:1px solid var(--line); }
  ul.saved span { flex:1; word-break:break-all; }
  ul.saved small { color:var(--mute); }
  ul.saved button { padding:3px 10px; background:transparent; color:var(--accent); }
</style>
</head>
<body>
<main>
  <h1>La Rose 设备后台</h1>

  <section>
    <h2>设备</h2>
    <dl id="info"></dl>
  </section>

  <section>
    <h2>IMU 实时读数</h2>
    <div class="imu" id="imu"></div>
    <p class="note" id="imuNote"></p>
  </section>

  <section>
    <h2>环境感知</h2>
    <dl id="ambient"></dl>
    <div class="row" style="margin-top:12px">
      <button id="ambientRead" type="button">读取一次</button>
      <label class="check"><input type="checkbox" id="ambientAuto">每 2 秒刷新</label>
    </div>
    <p class="note">这些数值在板子上算出来，画面和声音本身不会发出去。亮度和响度是相对值，色温是未校准的估算，适合看变化和比较。</p>
  </section>

  <section>
    <h2>媒体功能</h2>
    <dl id="media"></dl>
    <div class="row" style="margin-top:12px">
      <select id="mediaMinutes" aria-label="开启时长">
        <option value="10">开启 10 分钟</option>
        <option value="30">开启 30 分钟</option>
        <option value="60">开启 60 分钟</option>
      </select>
      <button id="mediaOn" type="button">开启</button>
      <button id="mediaOff" type="button">立即关闭</button>
      <label class="check"><input type="checkbox" id="mediaRemote">允许从网页远程开启</label>
    </div>
    <p class="note">媒体功能指会把画面或声音原样发出板子的功能：网页触发的拍照、实时画面。每次开机默认关闭，到时间自动关回。这里的本地拍照预览不受影响。</p>
  </section>

  <section id="cameraBox">
    <h2>摄像头</h2>
    <img id="shot" alt="摄像头画面">
    <div class="row">
      <select id="shotSize">
        <option value="QVGA">320 × 240</option>
        <option value="VGA" selected>640 × 480</option>
        <option value="SVGA">800 × 600</option>
      </select>
      <button id="shoot">拍一张</button>
      <label class="check"><input type="checkbox" id="live">实时预览</label>
    </div>
    <p class="note" id="shotNote"></p>
  </section>

  <section>
    <h2>功能配置</h2>
    <dl id="active"></dl>
    <p class="note">各项目的需求：</p>
    <ul id="demands"></ul>
    <div class="row" style="margin-top:12px">
      <label for="mode">IMU 上报</label>
      <select id="mode">
        <option value="auto">自动（按项目需求）</option>
        <option value="on">强制开启</option>
        <option value="off">强制关闭</option>
      </select>
      <select id="rate">
        <option value="10">10 Hz</option>
        <option value="50">50 Hz</option>
        <option value="100">100 Hz</option>
      </select>
      <button id="apply">应用</button>
    </div>
    <p class="note" id="cfgNote"></p>
  </section>

  <section>
    <h2>电池（估算）</h2>
    <dl id="battery"></dl>
    <div class="row" style="margin-top:12px">
      <button id="batteryFull" type="button">电池已充满，重新计数</button>
      <input id="capacity" type="number" min="50" max="20000" step="50" aria-label="电池容量 mAh" style="flex:0 0 110px">
      <button id="saveCapacity" type="button">保存容量</button>
    </div>
    <p class="note">板子读不到电池电压，这里是按各工作状态的典型耗电累加出来的估算值，误差可能很大。充满电后点一次"电池已充满"，估算才有起点。用充电头充电时板子无法察觉，估算不会回升。</p>
    <p class="note" id="batteryNote"></p>
  </section>

  <section>
    <h2>WiFi 设置</h2>
    <p class="note" id="joinNote" hidden></p>
    <ul class="saved" id="saved"></ul>
    <div class="row" style="margin-bottom:8px">
      <button id="scan" type="button">扫描附近的 WiFi</button>
      <select id="networks" hidden aria-label="扫描到的网络"></select>
    </div>
    <div class="row">
      <input id="ssid" placeholder="网络名称（仅支持 2.4G）" autocomplete="off">
      <input id="pass" type="password" placeholder="密码" autocomplete="new-password">
      <button id="saveWifi">保存并重启</button>
    </div>
    <p class="note" id="wifiNote">保存后设备会重启并优先连接新网络，之前保存的网络会保留。</p>
    <p class="note">最多保存 5 个网络。掉线约 20 秒后，设备会自动搜索并连接信号范围内的已保存网络，排在前面的优先。</p>
  </section>
</main>

<script>
const $ = id => document.getElementById(id);
const api = async (url, options) => (await fetch(url, options)).json();

function fillList(el, rows) {
  el.replaceChildren();
  for (const [k, v] of rows) {
    const dt = document.createElement('dt'); dt.textContent = k;
    const dd = document.createElement('dd'); dd.textContent = v;
    el.append(dt, dd);
  }
}

function uptime(s) {
  const h = Math.floor(s / 3600), m = Math.floor(s % 3600 / 60);
  return (h ? h + ' 小时 ' : '') + m + ' 分 ' + (s % 60) + ' 秒';
}

let formDirty = false;
$('mode').onchange = $('rate').onchange = () => { formDirty = true; };

async function refresh() {
  try {
    const [info, cfg] = await Promise.all([api('/api/info'), api('/api/config')]);
    fillList($('info'), [
      ['设备 ID', info.id],
      ['固件版本', info.fw],
      ['运行时间', uptime(info.uptime)],
      ['网络', info.wifi.mode === 'ap' ? '配网热点 ' + info.wifi.ssid : info.wifi.ssid],
      ['IP 地址', info.wifi.ip],
      ['信号强度', info.wifi.mode === 'ap' ? '—' : info.wifi.rssi + ' dBm'],
      ['MQTT', (info.mqtt.connected ? '已连接 ' : '未连接 ') + info.mqtt.host],
      ['电量（估算）', '约 ' + info.battery.percent + '%' + (info.battery.external ? '，USB 已连接电脑' : '')],
      ['IMU', info.imu.present
        ? '已识别（0x' + info.imu.address.toString(16) + '）' + (info.imu.resets ? '，掉电复位 ' + info.imu.resets + ' 次' : '')
        : '未找到'],
      ['摄像头', info.camera.present ? '已识别（' + info.camera.sensor + '）' : '未找到'],
      ['可用内存', Math.round(info.heap / 1024) + ' KB'],
    ]);

    const m = info.media;
    fillList($('media'), [
      ['当前状态', m.enabled ? '已开启，剩余 ' + Math.ceil(m.remainingSec / 60) + ' 分钟' : '关闭'],
      ['远程开启', m.remoteAllowed ? '允许' : '禁止（只能在这里开启）'],
    ]);
    if (document.activeElement !== $('mediaRemote')) $('mediaRemote').checked = m.remoteAllowed;

    const b = info.battery;
    const rows = [
      ['剩余电量', '约 ' + b.percent + '%' + (b.low ? '（电量低）' : '')],
      ['已用 / 容量', b.usedMah + ' / ' + b.capacityMah + ' mAh'],
      ['供电', b.external ? 'USB 已连接电脑，按充电计算' : '按电池供电计算，当前约 ' + b.drawMa + ' mA'],
    ];
    if (b.hoursLeft !== undefined) rows.push(['按当前耗电还能用', '约 ' + b.hoursLeft + ' 小时']);
    if (b.brownouts) {
      rows.push(['低电压重启', b.brownouts + ' 次' + (b.usedAtLastBrownout !== undefined ? '，最近一次时估算已用 ' + b.usedAtLastBrownout + ' mAh' : '')]);
    }
    fillList($('battery'), rows);
    if (document.activeElement !== $('capacity')) $('capacity').value = b.capacityMah;

    const reasons = {
      not_found: '找不到这个网络。名称必须逐字符一致（注意撇号、大小写、空格），并且是 2.4G。建议用下面的扫描来选择。',
      wrong_password: '密码不正确。',
      failed: '连接失败。',
    };
    const joinNote = $('joinNote');
    joinNote.hidden = !info.wifi.joinError;
    if (info.wifi.joinError) {
      joinNote.textContent = '上次连接“' + info.wifi.wanted + '”失败：' + (reasons[info.wifi.joinError] || info.wifi.joinError);
    }

    renderSaved(info.wifi);

    cameraReady = info.camera.present;
    if (!cameraReady) $('shotNote').textContent = '没有检测到摄像头。';

    const imuOn = cfg.active.imu;
    fillList($('active'), [
      ['IMU 上报', imuOn ? '开启，设定 ' + imuOn.rate + ' Hz，实际 ' + imuOn.measured + ' Hz' : '关闭'],
      ['IMU 控制方式', { auto: '自动', on: '手动强制开启', off: '手动强制关闭' }[cfg.manual.imu.mode]],
      ['实时画面推送', cfg.active.camera
        ? '开启，' + cfg.active.camera.size + '，设定 ' + cfg.active.camera.fps + ' 帧/秒，实际 ' + cfg.active.camera.measured + ' 帧/秒'
        : '关闭'],
    ]);
    const list = $('demands');
    list.replaceChildren();
    if (cfg.demands.length === 0) {
      const li = document.createElement('li'); li.textContent = '当前没有项目声明需求'; list.append(li);
    }
    for (const d of cfg.demands) {
      const li = document.createElement('li');
      const wants = [];
      if (d.need.imu) wants.push('IMU ' + d.need.imu.rate + ' Hz');
      if (d.need.camera) wants.push('实时画面 ' + d.need.camera.size + ' ' + d.need.camera.fps + ' 帧/秒');
      li.textContent = d.project + '：' + wants.join('，') + '，剩余 ' + d.ttlLeft + ' 秒';
      list.append(li);
    }
    if (!formDirty) {
      $('mode').value = cfg.manual.imu.mode;
      $('rate').value = cfg.manual.imu.rate;
    }
  } catch (e) {
    $('cfgNote').textContent = '读取设备信息失败：' + e.message;
  }
}

async function refreshImu() {
  try {
    const s = await api('/api/imu');
    const box = $('imu');
    box.replaceChildren();
    if (!s.ok) { $('imuNote').textContent = '读不到 IMU，请检查接线。'; return; }
    $('imuNote').textContent = '加速度单位 g，角速度单位 °/s。';
    for (const key of ['ax', 'ay', 'az', 'gx', 'gy', 'gz']) {
      const cell = document.createElement('div');
      const label = document.createElement('b'); label.textContent = key;
      const value = document.createElement('span'); value.textContent = s[key].toFixed(key[0] === 'a' ? 3 : 1);
      cell.append(label, value);
      box.append(cell);
    }
  } catch (e) { /* next tick retries */ }
}

// Camera preview: each frame is requested only after the previous one
// finished, so a slow link never piles up requests on the board.
let cameraReady = false;
let shotBusy = false;

function loadShot() {
  if (!cameraReady || shotBusy) return;
  shotBusy = true;
  $('shoot').disabled = true;
  $('shoot').textContent = '拍照中…';
  const started = performance.now();
  const img = new Image();
  const done = () => {
    shotBusy = false;
    $('shoot').disabled = false;
    $('shoot').textContent = '拍一张';
  };
  img.onload = () => {
    $('shot').src = img.src;
    $('shotNote').textContent = '已更新 ' + new Date().toLocaleTimeString() + '，' + img.naturalWidth + ' × ' + img.naturalHeight
      + '，耗时 ' + Math.round(performance.now() - started) + ' ms';
    done();
    if ($('live').checked) setTimeout(loadShot, 150);
  };
  img.onerror = () => {
    $('shotNote').textContent = '拍照失败（' + new Date().toLocaleTimeString() + '）。';
    done();
    if ($('live').checked) setTimeout(loadShot, 1500);
  };
  img.src = '/snapshot?size=' + $('shotSize').value + '&t=' + Date.now();
}

$('shoot').onclick = () => {
  if (!cameraReady) { $('shotNote').textContent = '摄像头还没准备好，请稍等或刷新页面。'; return; }
  loadShot();
};
$('live').onchange = () => { if ($('live').checked) loadShot(); };

$('apply').onclick = async () => {
  const body = { imu: { mode: $('mode').value, rate: Number($('rate').value) } };
  const res = await api('/api/config', { method: 'PUT', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
  $('cfgNote').textContent = res.ok ? '已应用。' : '应用失败：' + (res.error || '');
  formDirty = false;
  refresh();
};

async function postMedia(body) {
  await api('/api/media', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
  refresh();
}
$('mediaOn').onclick = () => postMedia({ enabled: true, minutes: Number($('mediaMinutes').value) });
$('mediaOff').onclick = () => postMedia({ enabled: false });
$('mediaRemote').onchange = () => postMedia({ allowRemote: $('mediaRemote').checked });

let ambientBusy = false;
async function readAmbient() {
  if (ambientBusy) return;
  ambientBusy = true;
  try {
    const a = await api('/api/ambient');
    const rows = [];
    if (a.light) {
      rows.push(['亮度（相对值）', a.light.level === null ? '这个摄像头型号不支持' : a.light.level]);
      rows.push(['色温（估算）', a.light.cct === null ? '画面太暗或实时画面占用中' : '约 ' + a.light.cct + ' K']);
    } else {
      rows.push(['光线', '没有摄像头或读取失败']);
    }
    if (a.sound) {
      rows.push(['响度（相对值）', a.sound.db + ' dB']);
      rows.push(['主频率', a.sound.peakHz === null ? '没有明显的音调' : a.sound.peakHz + ' Hz']);
      rows.push(['频谱重心', a.sound.centroidHz === null ? '—' : a.sound.centroidHz + ' Hz']);
    } else {
      rows.push(['声音', '没有麦克风或读取失败']);
    }
    rows.push(['读取时间', new Date().toLocaleTimeString()]);
    fillList($('ambient'), rows);
  } catch (e) { /* the next read retries */ }
  ambientBusy = false;
}
$('ambientRead').onclick = readAmbient;
setInterval(() => { if ($('ambientAuto').checked) readAmbient(); }, 2000);

async function postBattery(body, done) {
  const res = await api('/api/battery', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
  $('batteryNote').textContent = res.ok ? done : '操作失败：' + (res.error || '');
  refresh();
}
$('batteryFull').onclick = () => postBattery({ action: 'full' }, '已从 100% 重新开始计数。');
$('saveCapacity').onclick = () => postBattery({ capacityMah: Number($('capacity').value) }, '容量已保存。');

$('scan').onclick = async () => {
  const button = $('scan');
  button.disabled = true;
  button.textContent = '扫描中…';
  try {
    const res = await api('/api/wifi/scan');
    const select = $('networks');
    select.replaceChildren();
    if (!res.ok || res.networks.length === 0) {
      $('wifiNote').textContent = res.ok ? '没有扫描到网络。' : '扫描失败，请重试。';
      select.hidden = true;
    } else {
      select.append(new Option('选择一个网络（共 ' + res.networks.length + ' 个）', ''));
      for (const n of res.networks) {
        select.append(new Option(n.ssid + '　' + n.rssi + ' dBm' + (n.secure ? '' : '　开放'), n.ssid));
      }
      select.hidden = false;
      $('wifiNote').textContent = '从列表里选择后，名称会自动填好，只需要输入密码。';
    }
  } catch (e) {
    // The board's radio leaves the channel while scanning, so the request can drop
    $('wifiNote').textContent = '扫描时连接中断，请再点一次。';
  } finally {
    button.disabled = false;
    button.textContent = '扫描附近的 WiFi';
  }
};

let savedKey = '';
function renderSaved(wifi) {
  const saved = wifi.saved || [];
  // Rebuild only on change, so a button is not replaced while being pressed
  const key = JSON.stringify([saved, wifi.mode, wifi.ssid]);
  if (key === savedKey) return;
  savedKey = key;
  const list = $('saved');
  list.replaceChildren();
  for (const n of saved) {
    const li = document.createElement('li');
    const name = document.createElement('span');
    name.textContent = n.ssid;
    li.append(name);
    const tags = [];
    if (wifi.mode === 'sta' && wifi.ssid === n.ssid) tags.push('已连接');
    if (n.builtin) tags.push('固件内置');
    if (tags.length) {
      const tag = document.createElement('small');
      tag.textContent = tags.join(' · ');
      li.append(tag);
    }
    if (!n.builtin) {
      const forget = document.createElement('button');
      forget.type = 'button';
      forget.textContent = '忘记';
      forget.onclick = async () => {
        if (!confirm('忘记“' + n.ssid + '”？设备之后不会再自动连接它。')) return;
        const res = await api('/api/wifi/forget', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ ssid: n.ssid }) });
        $('wifiNote').textContent = res.ok ? '已忘记“' + n.ssid + '”。' : '操作失败：' + (res.error || '');
        refresh();
      };
      li.append(forget);
    }
    list.append(li);
  }
}

$('networks').onchange = () => {
  if (!$('networks').value) return;
  $('ssid').value = $('networks').value;
  $('pass').focus();
};

$('saveWifi').onclick = async () => {
  const ssid = $('ssid').value.trim();
  if (!ssid) { $('wifiNote').textContent = '请填写网络名称。'; return; }
  const res = await api('/api/wifi', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ ssid, pass: $('pass').value }) });
  $('wifiNote').textContent = res.ok ? '已保存，设备正在重启。连不上时它会改连其他已保存的网络，都连不上才开启配网热点。' : '保存失败：' + (res.error || '');
};

refresh(); refreshImu();
setInterval(refresh, 2000);
setInterval(refreshImu, 500);
</script>
</body>
</html>
)HTML";
