// Admin page served at "/". Plain HTML + JS, talks to the /api endpoints.
// Self-contained: it must work on the setup hotspot, where there is no internet.
#pragma once
#include <Arduino.h>

const char ADMIN_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="zh">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>La Rose 设备后台</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'%3E%3Ccircle cx='16' cy='16' r='15' fill='%23b3263a'/%3E%3Cpath d='M16 9a6 6 0 1 1-6 6 4 4 0 1 1 8 0 2 2 0 1 1-4 0' fill='none' stroke='%23fff' stroke-width='2' stroke-linecap='round'/%3E%3C/svg%3E">
<style>
  :root {
    --bg:#f4f1ec; --card:#fffdfa; --soft:#f1ece5; --ink:#1c1a19; --mute:#6f6a65; --faint:#9b958f;
    --line:#e4ddd4; --accent:#b3263a; --accent-ink:#fff;
    --ok:#2f8a55; --ok-soft:rgba(47,138,85,.11); --warn:#b7791f; --warn-soft:rgba(183,121,31,.12);
    --shadow:0 1px 2px rgba(40,30,20,.04), 0 4px 16px rgba(40,30,20,.04);
    --mono:ui-monospace, "SF Mono", Menlo, monospace;
  }
  @media (prefers-color-scheme: dark) {
    :root {
      --bg:#121112; --card:#1b191a; --soft:#242122; --ink:#f3efec; --mute:#a59e98; --faint:#77716c;
      --line:#302c2d; --accent:#ef6b7d; --accent-ink:#1b0a0d;
      --ok:#5fcf8c; --ok-soft:rgba(95,207,140,.12); --warn:#e0a84a; --warn-soft:rgba(224,168,74,.13);
      --shadow:none;
    }
  }
  * { box-sizing:border-box; }
  [hidden] { display:none !important; }
  body { margin:0; background:var(--bg); color:var(--ink);
         font:15px/1.55 -apple-system, "PingFang SC", "Helvetica Neue", system-ui, sans-serif; -webkit-font-smoothing:antialiased; }
  h1, h2, h3, p { margin:0; }
  input, select, button { font:inherit; font-size:14px; padding:7px 11px; border-radius:9px;
                          border:1px solid var(--line); background:var(--card); color:var(--ink); min-width:0; }
  select { padding-right:28px; appearance:none; cursor:pointer;
           background-image:linear-gradient(45deg, transparent 50%, var(--mute) 50%), linear-gradient(135deg, var(--mute) 50%, transparent 50%);
           background-position:calc(100% - 15px) 52%, calc(100% - 10px) 52%; background-size:5px 5px; background-repeat:no-repeat; }
  input:focus-visible, select:focus-visible, button:focus-visible { outline:2px solid var(--accent); outline-offset:1px; }
  button { background:var(--accent); border-color:var(--accent); color:var(--accent-ink); cursor:pointer; font-weight:500; }
  button.ghost { background:transparent; color:var(--ink); border-color:var(--line); }
  button.ghost:hover:not(:disabled) { background:var(--soft); }
  button:disabled { opacity:.45; cursor:default; }
  .field { display:inline-flex; align-items:center; gap:6px; font-size:13px; color:var(--mute); }

  .switch { position:relative; display:inline-flex; align-items:center; gap:9px; cursor:pointer; font-size:14px; user-select:none; }
  .switch input { position:absolute; opacity:0; width:38px; height:22px; margin:0; cursor:inherit; }
  .switch .track { width:38px; height:22px; border-radius:11px; background:var(--line); position:relative; transition:background .15s; flex:none; }
  .switch .track::after { content:""; position:absolute; top:3px; left:3px; width:16px; height:16px; border-radius:50%;
                          background:#fff; box-shadow:0 1px 2px rgba(0,0,0,.25); transition:transform .15s; }
  .switch input:checked + .track { background:var(--ok); }
  .switch input:checked + .track::after { transform:translateX(16px); }
  .switch input:focus-visible + .track { outline:2px solid var(--accent); outline-offset:2px; }

  .dot { display:inline-block; width:8px; height:8px; border-radius:50%; background:var(--faint); flex:none; }
  .dot.on { background:var(--ok); box-shadow:0 0 0 3px var(--ok-soft); }
  .dot.warn { background:var(--warn); }
  .pill { display:inline-flex; align-items:center; gap:7px; padding:4px 11px; border-radius:999px; font-size:13px;
          background:var(--soft); color:var(--mute); white-space:nowrap; }
  .pill.on { background:var(--ok-soft); color:var(--ink); }
  .pill.warn { background:var(--warn-soft); color:var(--ink); }
  .note { color:var(--mute); font-size:13px; }

  .top { position:sticky; top:0; z-index:10; display:flex; flex-wrap:wrap; gap:10px 16px; align-items:center;
         padding:10px max(16px, calc((100vw - 1080px) / 2)); border-bottom:1px solid var(--line);
         background:color-mix(in srgb, var(--bg) 85%, transparent); backdrop-filter:blur(12px); -webkit-backdrop-filter:blur(12px); }
  .brand { display:flex; align-items:center; gap:10px; margin-right:auto; }
  .brand svg { width:30px; height:30px; flex:none; }
  .brand b { display:block; font-size:16px; }
  .brand small { display:block; font-size:12px; color:var(--mute); margin-top:-2px; }

  main { max-width:1080px; margin:0 auto; padding:20px 16px 56px; display:grid; gap:16px; }
  .cols { display:grid; gap:16px; grid-template-columns:1fr; align-items:start; }
  .stack { display:grid; gap:16px; min-width:0; }
  @media (min-width:880px) { .cols { grid-template-columns:1fr 1fr; } }
  section { background:var(--card); border:1px solid var(--line); border-radius:16px; padding:18px 20px; box-shadow:var(--shadow); min-width:0; }
  .head { display:flex; flex-wrap:wrap; align-items:center; gap:8px 10px; }
  .head h2 { font-size:16px; font-weight:600; margin-right:auto; }
  .tag { font:11.5px/1.4 var(--mono); color:var(--mute); background:var(--soft); padding:2px 7px; border-radius:6px; white-space:nowrap; }
  .row { display:flex; flex-wrap:wrap; gap:10px 12px; align-items:center; margin-top:14px; }
  section .note { margin-top:12px; }
  .alert { margin-top:12px; padding:10px 12px; border-radius:10px; background:var(--warn-soft); font-size:14px; }

  .ov-name .eyebrow { font-size:12px; color:var(--mute); }
  .ov-name h1 { font:600 22px/1.25 var(--mono); word-break:break-all; display:flex; flex-wrap:wrap; align-items:center; gap:10px; }
  .stats { display:grid; grid-template-columns:repeat(auto-fit, minmax(140px, 1fr)); gap:10px; margin-top:16px; }
  .tile { background:var(--soft); border-radius:12px; padding:12px 14px; display:grid; gap:2px; align-content:start; min-width:0; }
  .tile b, .tile .k { font-size:12px; color:var(--mute); font-weight:400; }
  .tile span.v, .imu span { font-size:22px; font-weight:600; font-variant-numeric:tabular-nums; line-height:1.3; overflow-wrap:anywhere; }
  .tile .sub { font-size:12px; color:var(--mute); overflow-wrap:anywhere; }
  .meter { height:5px; border-radius:3px; background:var(--line); overflow:hidden; margin:5px 0 3px; }
  .meter i { display:block; height:100%; background:var(--ok); border-radius:3px; }
  .meter.low i { background:var(--accent); }
  .imu { display:grid; grid-template-columns:repeat(3, minmax(0, 1fr)); gap:8px; margin-top:14px; }
  .imu div { background:var(--soft); border-radius:10px; padding:8px 12px; }
  .imu b { display:block; font:12px var(--mono); color:var(--mute); }
  .imu span { font-size:18px; }

  details { margin-top:14px; border-top:1px solid var(--line); padding-top:10px; }
  summary { cursor:pointer; font-size:13px; color:var(--mute); }
  dl { display:grid; grid-template-columns:auto 1fr; gap:6px 18px; margin:12px 0 0; font-size:14px; }
  dt { color:var(--mute); } dd { margin:0; text-align:right; font-variant-numeric:tabular-nums; overflow-wrap:anywhere; }

  section.media { border-width:1.5px; }
  body[data-media="on"] section.media { border-color:var(--ok); }
  #mediaState { display:flex; align-items:center; gap:8px; margin-top:12px; font-size:15px; font-weight:500; }
  .frame { position:relative; margin-top:14px; aspect-ratio:4/3; border-radius:12px; overflow:hidden; background:var(--soft);
           display:grid; place-items:center; color:var(--faint); font-size:13px; }
  #shot { position:absolute; inset:0; width:100%; height:100%; object-fit:contain; background:#000; }
  #shot:not([src]) { display:none; }
  .demands { display:grid; gap:6px; margin-top:12px; }
  .demand { display:flex; flex-wrap:wrap; gap:4px 10px; align-items:center; padding:8px 12px; border:1px solid var(--line); border-radius:10px; font-size:13.5px; }
  .demand b { font:600 13px var(--mono); }
  .demand span { color:var(--mute); }
  .demand .ttl { margin-left:auto; font-variant-numeric:tabular-nums; }
  .saved { display:grid; gap:6px; margin-top:12px; }
  .saved:empty { display:none; }
  .saved .net { display:flex; flex-wrap:wrap; gap:4px 10px; align-items:center; padding:6px 8px 6px 12px; border:1px solid var(--line); border-radius:10px; font-size:14px; }
  .saved .net b { font-weight:500; margin-right:auto; overflow-wrap:anywhere; }
  .saved .net small { color:var(--mute); font-size:12px; }
  .saved .net button { padding:3px 10px; font-size:13px; }
  .wifi-form { display:grid; gap:10px; margin-top:12px; }
  .wifi-form .pair { display:grid; gap:10px; grid-template-columns:1fr 1fr; }
  @media (max-width:520px) { .wifi-form .pair { grid-template-columns:1fr; } section { padding:16px; } }
</style>
</head>
<body data-media="none">

<header class="top">
  <div class="brand">
    <svg viewBox="0 0 32 32" aria-hidden="true"><circle cx="16" cy="16" r="15" fill="var(--accent)"/><path d="M16 9a6 6 0 1 1-6 6 4 4 0 1 1 8 0 2 2 0 1 1-4 0" fill="none" stroke="var(--accent-ink)" stroke-width="2" stroke-linecap="round"/></svg>
    <div><b>La Rose</b><small>设备本地后台</small></div>
  </div>
  <span id="netState" class="pill"><span class="dot"></span>读取中…</span>
</header>

<main>
  <section>
    <div class="ov-name">
      <div class="eyebrow">设备</div>
      <h1><span id="devName">…</span><span id="mqttState" class="pill"><span class="dot"></span>MQTT</span></h1>
    </div>
    <div class="stats" id="stats"></div>
    <p class="alert" id="joinNote" hidden></p>
    <details>
      <summary>全部设备信息</summary>
      <dl id="info"></dl>
    </details>
  </section>

  <div class="cols">
    <div class="stack">
      <section>
        <div class="head"><h2>IMU 实时读数</h2><span class="tag">/api/imu</span></div>
        <div class="imu" id="imu"></div>
        <p class="note" id="imuNote"></p>
      </section>

      <section>
        <div class="head"><h2>环境感知</h2><span class="tag">/api/ambient</span></div>
        <div class="row">
          <button id="ambientRead" type="button" class="ghost">读取一次</button>
          <label class="switch"><input type="checkbox" id="ambientAuto"><span class="track"></span>每 2 秒刷新</label>
        </div>
        <dl id="ambient"></dl>
        <p class="note">这些数值在板子上算出来，画面和声音本身不会发出去。亮度和响度是相对值，色温是未校准的估算，适合看变化和比较。</p>
      </section>

      <section id="cameraBox">
        <div class="head"><h2>摄像头</h2><span class="tag">/snapshot</span></div>
        <div class="row">
          <select id="shotSize" aria-label="照片尺寸">
            <option value="QVGA">320 × 240</option>
            <option value="VGA" selected>640 × 480</option>
            <option value="SVGA">800 × 600</option>
          </select>
          <button id="shoot">拍一张</button>
          <label class="switch"><input type="checkbox" id="live"><span class="track"></span>实时预览</label>
        </div>
        <div class="frame"><img id="shot" alt="摄像头画面">还没有画面</div>
        <p class="note" id="shotNote">本地预览只在这个网络内可见，不受媒体开关限制。</p>
      </section>
    </div>

    <div class="stack">
      <section class="media">
        <div class="head"><h2>媒体总开关</h2><span class="tag">status.media</span></div>
        <div id="mediaState"><span class="dot"></span>读取中…</div>
        <div class="row">
          <select id="mediaMinutes" aria-label="开启时长">
            <option value="10">10 分钟</option>
            <option value="30">30 分钟</option>
            <option value="60">60 分钟</option>
          </select>
          <button id="mediaOn" type="button">开启</button>
          <button id="mediaOff" type="button" class="ghost">立即关闭</button>
        </div>
        <div class="row">
          <label class="switch"><input type="checkbox" id="mediaRemote"><span class="track"></span>允许从网页远程开启</label>
        </div>
        <dl id="media" hidden></dl>
        <p class="note">媒体功能指会把画面或声音原样发出板子的功能：网页触发的拍照、实时画面。每次开机默认关闭，到时间自动关回。</p>
      </section>

      <section>
        <div class="head"><h2>功能配置</h2><span class="tag">/api/config</span></div>
        <dl id="active"></dl>
        <div class="demands" id="demands"></div>
        <div class="row">
          <label class="field" for="mode">IMU 上报</label>
          <select id="mode">
            <option value="auto">自动（按项目需求）</option>
            <option value="on">强制开启</option>
            <option value="off">强制关闭</option>
          </select>
          <select id="rate" aria-label="采样率">
            <option value="10">10 Hz</option>
            <option value="50">50 Hz</option>
            <option value="100">100 Hz</option>
          </select>
          <button id="apply">应用</button>
        </div>
        <p class="note" id="cfgNote"></p>
      </section>

      <section>
        <div class="head"><h2>电池</h2><span class="tag">估算值</span></div>
        <dl id="battery"></dl>
        <div class="row">
          <button id="batteryFull" type="button" class="ghost">电池已充满，重新计数</button>
        </div>
        <div class="row">
          <label class="field">容量
            <input id="capacity" type="number" min="50" max="20000" step="50" aria-label="电池容量 mAh" style="width:100px"> mAh
          </label>
          <button id="saveCapacity" type="button" class="ghost">保存容量</button>
        </div>
        <p class="note">板子读不到电池电压，这里是按各工作状态的典型耗电累加出来的估算值，误差可能很大。充满电后点一次"电池已充满"，估算才有起点。用充电头充电时板子无法察觉，估算不会回升。</p>
        <p class="note" id="batteryNote"></p>
      </section>

      <section>
        <div class="head"><h2>WiFi 设置</h2><span class="tag">仅 2.4G</span></div>
        <div class="saved" id="saved"></div>
        <div class="row">
          <button id="scan" type="button" class="ghost">扫描附近的 WiFi</button>
          <select id="networks" hidden aria-label="扫描到的网络"></select>
        </div>
        <div class="wifi-form">
          <div class="pair">
            <input id="ssid" placeholder="网络名称" autocomplete="off" aria-label="网络名称">
            <input id="pass" type="password" placeholder="密码" autocomplete="new-password" aria-label="密码">
          </div>
          <button id="saveWifi">保存并重启</button>
        </div>
        <p class="note" id="wifiNote">保存后设备会重启并优先连接新网络，之前保存的网络会保留。</p>
        <p class="note">最多保存 5 个网络。掉线约 20 秒后，设备会自动搜索并连接信号范围内的已保存网络，排在前面的优先。</p>
      </section>
    </div>
  </div>
</main>

<script>
const $ = id => document.getElementById(id);
const api = async (url, options) => (await fetch(url, options)).json();

function el(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

function fillList(box, rows) {
  box.replaceChildren();
  for (const [k, v] of rows) box.append(el('dt', '', k), el('dd', '', v));
}

function setPill(box, kind, text) {
  box.className = 'pill' + (kind ? ' ' + kind : '');
  box.replaceChildren(el('span', 'dot' + (kind ? ' ' + kind : '')), text);
}

function tile(label, value, sub, extra) {
  const t = el('div', 'tile');
  t.append(el('span', 'k', label), el('span', 'v', value));
  if (extra) t.append(extra);
  if (sub) t.append(el('span', 'sub', sub));
  return t;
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
    const ap = info.wifi.mode === 'ap';
    $('devName').textContent = info.id;
    document.title = info.id + ' · La Rose 设备后台';
    setPill($('netState'), ap ? 'warn' : 'on', ap ? '配网热点 ' + info.wifi.ssid : info.wifi.ssid + ' · ' + info.wifi.ip);
    setPill($('mqttState'), info.mqtt.connected ? 'on' : '', info.mqtt.connected ? 'MQTT 已连接' : 'MQTT 未连接');

    const b = info.battery;
    const meter = el('div', 'meter' + (b.low ? ' low' : ''));
    const fill = el('i');
    fill.style.width = Math.max(0, Math.min(100, b.percent)) + '%';
    meter.append(fill);
    $('stats').replaceChildren(
      tile('电量 · 估算', b.percent + '%', b.external ? 'USB 已连接电脑' : b.low ? '电量低' : b.hoursLeft !== undefined ? '约剩 ' + b.hoursLeft + ' 小时' : '', meter),
      tile('WiFi 信号', ap ? '热点' : info.wifi.rssi + ' dBm', ap ? '没有连上已保存的网络' : info.wifi.ssid),
      tile('运行时间', uptime(info.uptime).replace(/ \d+ 秒$/, ''), '固件 ' + info.fw),
      tile('可用内存', Math.round(info.heap / 1024) + ' KB', 'IMU ' + (info.imu.present ? '正常' : '未找到') + ' · 摄像头 ' + (info.camera.present ? '正常' : '未找到')),
    );

    fillList($('info'), [
      ['设备 ID', info.id],
      ['固件版本', info.fw],
      ['运行时间', uptime(info.uptime)],
      ['网络', ap ? '配网热点 ' + info.wifi.ssid : info.wifi.ssid],
      ['IP 地址', info.wifi.ip],
      ['信号强度', ap ? '—' : info.wifi.rssi + ' dBm'],
      ['MQTT', (info.mqtt.connected ? '已连接 ' : '未连接 ') + info.mqtt.host],
      ['电量（估算）', '约 ' + b.percent + '%' + (b.external ? '，USB 已连接电脑' : '')],
      ['IMU', info.imu.present
        ? '已识别（0x' + info.imu.address.toString(16) + '）' + (info.imu.resets ? '，掉电复位 ' + info.imu.resets + ' 次' : '')
        : '未找到'],
      ['摄像头', info.camera.present ? '已识别（' + info.camera.sensor + '）' : '未找到'],
      ['可用内存', Math.round(info.heap / 1024) + ' KB'],
    ]);

    const m = info.media;
    document.body.dataset.media = m.enabled ? 'on' : 'off';
    $('mediaState').replaceChildren(el('span', 'dot' + (m.enabled ? ' on' : '')),
      m.enabled ? '已开启，剩余约 ' + Math.ceil(m.remainingSec / 60) + ' 分钟' : '关闭');
    $('mediaOff').disabled = !m.enabled;
    fillList($('media'), [
      ['当前状态', m.enabled ? '已开启，剩余 ' + Math.ceil(m.remainingSec / 60) + ' 分钟' : '关闭'],
      ['远程开启', m.remoteAllowed ? '允许' : '禁止（只能在这里开启）'],
    ]);
    if (document.activeElement !== $('mediaRemote')) $('mediaRemote').checked = m.remoteAllowed;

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
    if (cfg.demands.length === 0) list.append(el('p', 'note', '当前没有项目声明需求。'));
    for (const d of cfg.demands) {
      const wants = [];
      if (d.need.imu) wants.push('IMU ' + d.need.imu.rate + ' Hz');
      if (d.need.camera) wants.push('实时画面 ' + d.need.camera.size + ' ' + d.need.camera.fps + ' 帧/秒');
      if (d.need.ambient) wants.push('环境 每 ' + d.need.ambient.period + ' 秒');
      const row = el('div', 'demand');
      row.append(el('b', '', d.project), el('span', '', wants.join(' · ') || '无'), el('span', 'ttl', '剩 ' + d.ttlLeft + ' 秒'));
      list.append(row);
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
      const cell = el('div');
      cell.append(el('b', '', key), el('span', '', s[key].toFixed(key[0] === 'a' ? 3 : 1)));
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
    const row = document.createElement('div');
    row.className = 'net';
    const name = document.createElement('b');
    name.textContent = n.ssid;
    row.append(name);
    const tags = [];
    if (wifi.mode === 'sta' && wifi.ssid === n.ssid) tags.push('已连接');
    if (n.builtin) tags.push('固件内置');
    if (tags.length) {
      const tag = document.createElement('small');
      tag.textContent = tags.join(' · ');
      row.append(tag);
    }
    if (!n.builtin) {
      const forget = document.createElement('button');
      forget.type = 'button';
      forget.className = 'ghost';
      forget.textContent = '忘记';
      forget.onclick = async () => {
        if (!confirm('忘记“' + n.ssid + '”？设备之后不会再自动连接它。')) return;
        const res = await api('/api/wifi/forget', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ ssid: n.ssid }) });
        $('wifiNote').textContent = res.ok ? '已忘记“' + n.ssid + '”。' : '操作失败：' + (res.error || '');
        refresh();
      };
      row.append(forget);
    }
    list.append(row);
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
