// AUTO-GENERATED from dashboard/index.html by tools/embed_dashboard.py - do not edit by hand.
#pragma once
#include <pgmspace.h>

const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no">
<title>IRIS-CV1 HUD</title>
<style>
:root{--hud:#3dffd0;--hud2:rgba(61,255,208,.4);--hud3:rgba(61,255,208,.13);--amber:#ffc247;--red:#ff4b4b;--glass:rgba(0,0,0,.42);--white:#fff}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;height:100%;background:#000;color:var(--hud);overflow:hidden;
  font:12px/1.3 ui-monospace,"SF Mono",Menlo,Consolas,monospace;letter-spacing:.06em;-webkit-user-select:none;user-select:none;overscroll-behavior:none}
button{font:inherit;letter-spacing:inherit;touch-action:manipulation}

/* ---------- video layer ---------- */
#cam{position:fixed;inset:0;width:100%;height:100%;object-fit:cover;background:transparent;z-index:1}
#cam:not([src]){visibility:hidden}
/* stacking: "no signal" card under the video, HUD over it */
.nosig{z-index:0}
.vignette,.reticle,.ladder,.alert,.mini,.hud{z-index:2}
body.fit #cam{object-fit:contain}
.nosig{position:fixed;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:8px;
  background:repeating-linear-gradient(0deg,#05080a 0 2px,#0a1012 2px 4px);color:var(--hud2);text-align:center;padding:20px}
.nosig b{font-size:22px;letter-spacing:.4em;color:var(--hud)}
.vignette{position:fixed;inset:0;pointer-events:none;
  background:radial-gradient(ellipse at center,transparent 50%,rgba(0,0,0,.7) 100%),repeating-linear-gradient(0deg,rgba(0,0,0,.1) 0 1px,transparent 1px 3px)}
.reticle{position:fixed;left:50%;top:45%;width:110px;height:110px;transform:translate(-50%,-50%);pointer-events:none;opacity:.7}
.ladder{position:fixed;left:16px;top:24%;bottom:38%;width:36px;border-right:1px solid var(--hud2);pointer-events:none;opacity:.7;
  background:repeating-linear-gradient(180deg,var(--hud2) 0 1px,transparent 1px 18px)}
.ladder i{position:absolute;right:-1px;top:var(--pos,0%);transform:translateY(-50%);border:7px solid transparent;border-right-color:var(--hud);transition:top .15s}
.ladder span{position:absolute;right:8px;font-size:9px;opacity:.8}

/* ---------- alerts ---------- */
.alert{position:fixed;left:50%;top:calc(45% + 76px);transform:translateX(-50%);padding:6px 14px;border:1px solid;background:rgba(0,0,0,.6);
  white-space:nowrap;letter-spacing:.2em;display:none}
.alert.show{display:block}
.alert.red{color:var(--red);border-color:var(--red);animation:bl 1s steps(2) infinite}
.alert.amber{color:var(--amber);border-color:var(--amber)}
@keyframes bl{50%{opacity:.35}}

/* ---------- HUD frame ---------- */
.hud{position:fixed;inset:0;padding:12px 16px;display:grid;grid-template-rows:auto 1fr auto;pointer-events:none;text-shadow:0 0 6px rgba(0,0,0,.9)}
.hud>*{pointer-events:auto}
.top{display:grid;grid-template-columns:1fr auto 1fr;align-items:start;gap:10px}
.brand{font-size:15px;font-weight:700;letter-spacing:.25em}
.brand small{display:block;font-size:10px;font-weight:400;opacity:.7;letter-spacing:.15em}
.mode{border:1px solid var(--hud);padding:5px 16px;font-weight:700;letter-spacing:.3em;background:var(--glass);text-align:center}
.mode.auto{border-color:var(--amber);color:var(--amber)}
.topr{display:flex;justify-content:flex-end;gap:10px;align-items:flex-start}
.stat{text-align:right;line-height:1.6}
.stat b{color:var(--white)}
#linkDot{display:inline-block}
#linkDot.ok{animation:bl 1.4s steps(2) infinite}
#linkDot.bad{color:var(--red)}
.ibtn{border:1px solid var(--hud2);background:var(--glass);color:var(--hud);padding:6px 10px;cursor:pointer}
.ibtn.on{background:var(--hud);color:#000}

.bottom{display:grid;grid-template-columns:auto 1fr auto;align-items:end;gap:14px}
.drive{display:flex;align-items:center;gap:10px}
.rotbtn{width:44px;height:118px;border:1px solid var(--hud2);background:var(--glass);color:var(--hud);font-size:22px;cursor:pointer;touch-action:none;
  clip-path:polygon(32% 0,100% 0,100% 100%,32% 100%,0 50%)}
.rotbtn.r{clip-path:polygon(0 0,68% 0,100% 50%,68% 100%,0 100%)}
.rotbtn.held{background:var(--hud3);color:var(--white)}
.joy{position:relative;width:170px;height:170px;border-radius:50%;border:1px solid var(--hud2);touch-action:none;
  background:radial-gradient(circle,rgba(0,0,0,.15) 0,rgba(0,0,0,.55) 100%)}
.joy::before{content:"";position:absolute;inset:22%;border-radius:50%;border:1px dashed var(--hud3)}
.joy::after{content:"";position:absolute;left:50%;top:10%;bottom:10%;width:1px;background:var(--hud3)}
.knob{position:absolute;width:54px;height:54px;left:calc(50% - 27px);top:calc(50% - 27px);border-radius:50%;z-index:1;
  border:2px solid var(--hud);box-shadow:0 0 14px var(--hud2),inset 0 0 10px var(--hud2);pointer-events:none}
.vec{font-size:10px;opacity:.8;margin-top:5px;text-align:center}

.actions{display:flex;justify-content:center;align-items:center;gap:8px;flex-wrap:wrap;padding-bottom:4px}
.chip{border:1px solid var(--hud2);background:var(--glass);color:var(--hud);padding:9px 13px;cursor:pointer;letter-spacing:.2em}
.chip.on{background:var(--hud);color:#000;font-weight:700;box-shadow:0 0 12px var(--hud2)}
.stop{width:78px;height:78px;border:none;background:var(--red);color:#fff;font-weight:700;letter-spacing:.15em;cursor:pointer;
  clip-path:polygon(30% 0,70% 0,100% 30%,100% 70%,70% 100%,30% 100%,0 70%,0 30%)}
.stop:active{filter:brightness(1.3)}

.right{display:flex;gap:12px;align-items:flex-end}
.panel{border-left:1px solid var(--hud2);padding:8px 0 4px 12px;width:178px;background:linear-gradient(90deg,rgba(0,0,0,.55),rgba(0,0,0,.15))}
.lbl{font-size:10px;opacity:.7;letter-spacing:.2em}
.range{font-size:28px;color:var(--white);margin:2px 0 4px}
.range small{font-size:12px;color:var(--hud)}
.range.warn{color:var(--amber)} .range.bad{color:var(--red)}
.rbar{display:flex;gap:2px;margin-bottom:10px}
.rbar i{flex:1;height:7px;background:var(--hud3)}
.rbar i.on{background:var(--hud)} .rbar i.warn{background:var(--amber)} .rbar i.bad{background:var(--red)}
.ir{display:grid;grid-template-columns:repeat(3,1fr);gap:4px;margin:4px 0 8px;font-size:9px;text-align:center;opacity:.9}
.ir span{display:block;height:13px;border:1px solid var(--hud2);margin-bottom:2px}
.ir span.on{background:var(--hud);box-shadow:0 0 8px var(--hud2)}
#car{display:block;width:100%;height:auto}

.gearcol{display:flex;flex-direction:column;align-items:stretch}
.gearbig{text-align:center;margin-bottom:4px}
.gearbig b{display:block;font-size:50px;line-height:1;color:var(--white);text-shadow:0 0 18px var(--hud)}
.gearbox{display:flex;flex-direction:column-reverse;gap:4px}
.gearbox button{width:56px;height:26px;border:1px solid var(--hud2);background:var(--glass);color:var(--hud);cursor:pointer}
.gearbox button.on{background:var(--hud);color:#000;font-weight:700}

/* ---------- camera tilt (servo) ---------- */
.tiltcol{display:flex;flex-direction:column;align-items:center;gap:4px}
.tiltcol .ibtn{width:46px;padding:4px 0;touch-action:none}
.tiltcol .ibtn.held{background:var(--hud3);color:var(--white)}
.ttrack{position:relative;width:46px;height:96px;border:1px solid var(--hud2);background:var(--glass);touch-action:none;cursor:ns-resize}
.ttrack::before{content:"";position:absolute;left:50%;top:6px;bottom:6px;width:1px;background:var(--hud3)}
.tknob{position:absolute;left:4px;right:4px;height:10px;margin-top:-5px;background:var(--hud);box-shadow:0 0 10px var(--hud2);pointer-events:none;transition:top .12s}
.tlane{position:absolute;left:0;right:0;height:0;border-top:2px dashed var(--amber);pointer-events:none;display:none}
.tctr{position:absolute;left:-5px;right:-5px;height:0;border-top:2px solid var(--white);opacity:.7;pointer-events:none}
.calgrid{display:grid;grid-template-columns:1fr 1fr 1fr;gap:6px;margin-top:6px}
.calgrid .ibtn{padding:8px 4px;font-size:11px}
.calvals{display:grid;grid-template-columns:repeat(3,1fr);gap:6px;margin-top:6px;text-align:center;font-size:11px;opacity:.85}
.calvals b{display:block;font-size:16px;color:var(--white)}
.ibtn.warn{border-color:var(--amber);color:var(--amber)}
.ibtn.warn.on{background:var(--amber);color:#000}
#tiltMsg{color:var(--amber);min-height:14px}
.brkrow{display:flex;gap:8px;align-items:center;margin-top:6px}
.brkrow input{width:70px;padding:7px;border:1px solid var(--hud2);background:#000;color:var(--white);font:inherit}
.tval{font-size:11px;color:var(--white)}

/* ---------- drawer: tools + log ---------- */
.drawer{position:fixed;top:0;right:0;bottom:0;width:min(330px,90vw);background:rgba(3,8,9,.92);border-left:1px solid var(--hud2);
  transform:translateX(100%);transition:transform .2s;padding:14px;display:flex;flex-direction:column;gap:12px;z-index:5;backdrop-filter:blur(6px);overflow-y:auto;overscroll-behavior:contain}
.drawer.open{transform:none}
.drawer h3{margin:0;font-size:11px;letter-spacing:.3em;display:flex;justify-content:space-between;align-items:center}
.wt{display:grid;grid-template-columns:auto 1fr 1fr;gap:6px;align-items:center}
.wt button{border:1px solid var(--hud2);background:transparent;color:var(--hud);padding:9px 0;cursor:pointer;touch-action:none}
.wt button.held{background:var(--hud);color:#000}
.hint{font-size:10px;opacity:.6;line-height:1.5}
.log{flex:1 0 140px;overflow:auto;font-size:11px;line-height:1.6;border-top:1px solid var(--hud3);padding-top:6px}
.log div{opacity:.85}.log .t{color:var(--white);opacity:.6;margin-right:6px}
.log .warn{color:var(--amber)}.log .err{color:var(--red)}
.row{display:flex;gap:6px;flex-wrap:wrap}

dialog{background:#050a0b;color:var(--hud);border:1px solid var(--hud);max-width:420px;width:calc(100% - 32px);font:inherit}
dialog::backdrop{background:rgba(0,0,0,.7)}
dialog label{display:block;font-size:10px;opacity:.7;margin:12px 0 4px;letter-spacing:.2em}
dialog input{width:100%;padding:9px;border:1px solid var(--hud2);background:#000;color:var(--white);font:inherit;-webkit-user-select:text;user-select:text}
dialog .row{justify-content:flex-end;margin-top:14px}

/* ---------- responsive ---------- */
@media (max-height:520px){            /* phone landscape */
  .hud{padding:8px 12px}
  .joy{width:130px;height:130px}.knob{width:44px;height:44px;left:calc(50% - 22px);top:calc(50% - 22px)}
  .rotbtn{height:90px;width:38px}
  .panel{width:150px;padding-top:4px}.range{font-size:20px}.rbar{margin-bottom:5px}
  .gearbig b{font-size:34px}.gearbox button{height:20px;width:48px}
  .stop{width:62px;height:62px}.chip{padding:7px 9px}
  .ladder,.reticle,.vec,.brand small{display:none}
  #carWrap{display:none}
  .ttrack{height:58px}.tiltcol .lbl{display:none}
}
@media (max-width:760px){              /* phone portrait */
  .top{grid-template-columns:1fr auto}.mode{grid-column:1/-1;order:3}
  .stat{display:none}
  .bottom{grid-template-columns:1fr auto auto;grid-template-areas:"drive tilt gear" "act act act"}
  .drive{grid-area:drive}.gearcol{grid-area:gear}.actions{grid-area:act}.tiltcol{grid-area:tilt}
  .right{display:contents}.panel{display:none}
  .ladder,.reticle{display:none}
  .bottom{gap:8px}
  .drive{gap:6px}
  .joy{width:124px;height:124px}.knob{width:42px;height:42px;left:calc(50% - 21px);top:calc(50% - 21px)}
  .rotbtn{width:32px;height:96px}
  .vec{display:none}
  .gearbox button{width:48px}
  .tiltcol .ibtn,.ttrack{width:40px}
  .mini{display:block !important}
}
.mini{display:none;position:fixed;left:16px;top:96px;background:var(--glass);border:1px solid var(--hud2);padding:6px 10px}
.mini b{color:var(--white);font-size:16px}
</style>
</head>
<body>
<img id="cam" alt="">
<div class="nosig" id="nosig"><b id="nosigT">NO SIGNAL</b><span id="nosigSub">waiting for camera…</span></div>
<div class="vignette"></div>
<div class="ladder" id="ladder"><i></i><span style="top:0">100</span><span style="top:50%">50</span><span style="bottom:0">0 cm</span></div>
<svg class="reticle" viewBox="0 0 120 120" fill="none" stroke="#3dffd0" stroke-width="1.5" aria-hidden="true">
  <circle cx="60" cy="60" r="34" stroke-dasharray="4 6"/><path d="M60 10v20M60 90v20M10 60h20M90 60h20"/><circle cx="60" cy="60" r="2" fill="#3dffd0"/>
</svg>
<div class="alert red" id="alertLink">LINK LOST · RECONNECTING</div>
<div class="alert amber" id="alertInfo"></div>
<div class="mini" id="mini">RANGE <b id="miniRange">—</b></div>

<div class="hud">
  <div class="top">
    <div class="brand">IRIS-CV1<small id="fw">MECANUM · AUTONOMY READY</small></div>
    <div class="mode" id="mode">—</div>
    <div class="topr">
      <div class="stat"><span id="linkDot">●</span> LINK <b id="link">—</b><br>RTT <b id="rtt">—</b> · STA <b id="sta">—</b><br>CAM <b id="camStat">—</b></div>
      <button class="ibtn" id="drawerBtn" title="Wheel test + event log (T)">TOOLS</button>
      <button class="ibtn" id="settingsBtn" title="Connection settings">⚙</button>
    </div>
  </div>
  <div></div>
  <div class="bottom">
    <div>
      <div class="drive">
        <button class="rotbtn" id="rotL" title="Rotate left (Q)">⟲</button>
        <div class="joy" id="joy"><div class="knob" id="knob"></div></div>
        <button class="rotbtn r" id="rotR" title="Rotate right (E)">⟳</button>
      </div>
      <div class="vec" id="vec">VX +0.00 · VY +0.00 · W +0.00</div>
    </div>
    <div class="actions">
      <button class="chip" id="btnLed" title="L">LED</button>
      <button class="chip" id="btnHorn" title="H">BUZZ</button>
      <button class="chip on" id="btnBrake" title="Self-braking on/off (B)">BRAKE</button>
      <button class="chip modeBtn" data-mode="track">TRACK</button>
      <button class="chip modeBtn" data-mode="avoid">AVOID</button>
      <button class="chip modeBtn" data-mode="follow" title="Follow your hand">FOLLOW</button>
      <button class="chip modeBtn" data-mode="lane" title="Lane follow (runs on the laptop)">LANE FOLLOW</button>
      <button class="chip modeBtn" data-mode="park" title="Find a slot and park (runs on the laptop)">PARK</button>
      <button class="stop" id="btnStop" title="Space">STOP</button>
    </div>
    <div class="right">
      <div class="panel">
        <div class="lbl">RANGE · ULTRASONIC</div>
        <div class="range" id="range">—</div>
        <div class="rbar" id="rbar"></div>
        <div class="lbl">IR LINE · L C R</div>
        <div class="ir"><div><span id="l0"></span><b id="lr0">—</b></div><div><span id="l1"></span><b id="lr1">—</b></div><div><span id="l2"></span><b id="lr2">—</b></div></div>
        <div id="carWrap"><div class="lbl">WHEELS</div><svg id="car" viewBox="0 0 160 120"></svg></div>
      </div>
      <div class="tiltcol" id="tiltcol">
        <span class="lbl">TILT</span>
        <button class="ibtn" id="tiltUp" title="Camera up (R)">▲</button>
        <div class="ttrack" id="ttrack"><div class="tctr" id="tctr"></div><div class="tlane" id="tlane"></div><div class="tknob" id="tknob"></div></div>
        <button class="ibtn" id="tiltDn" title="Camera down (F)">▼</button>
        <span class="tval" id="tval">—</span>
        <button class="ibtn" id="tiltCtr" title="Centre the camera (C)" style="font-size:10px">CTR</button>
      </div>
      <div class="gearcol">
        <div class="gearbig"><span class="lbl">GEAR</span><b id="gearNum">3</b><span class="lbl" id="gearCeil">≤60</span></div>
        <div class="gearbox" id="gears"></div>
      </div>
    </div>
  </div>
</div>

<aside class="drawer" id="drawer">
  <h3>TOOLS <button class="ibtn" id="drawerClose">✕</button></h3>
  <div>
    <div class="lbl">WHEEL TEST · HOLD TO SPIN ONE WHEEL</div>
    <div class="wt" id="wheelTest" style="margin-top:6px"></div>
    <div class="hint">Lift the car first. "FWD" must roll the car forward. If a wheel runs backwards, set it in MOTOR_INVERT (config.h).</div>
  </div>
  <div>
    <div class="lbl">CAMERA</div>
    <div class="row" style="margin-top:6px">
      <button class="ibtn" data-fs="qvga">320×240</button>
      <button class="ibtn" data-fs="vga">640×480</button>
    </div>
    <div class="row" style="margin-top:6px">
      <button class="ibtn" id="flipBtn" title="Upside-down">FLIP ↕</button>
      <button class="ibtn" id="mirrorBtn" title="Swap left/right">MIRROR ↔</button>
    </div>
    <div class="row" style="margin-top:6px">
      <button class="ibtn" id="fitBtn">VIDEO: FILL</button>
      <button class="ibtn" id="camRetry">RELOAD CAMERA</button>
    </div>
    <div class="hint" style="margin-top:6px">The camera serves ONE viewer: the device that opened the video last gets it. 320×240 is smoother; 640×480 is sharper. FLIP/MIRROR show the camera's real setting.</div>
  </div>
  <div>
    <div class="lbl">CAMERA TILT SETUP</div>
    <div class="hint" style="margin-top:4px">1 · UNLOCK  2 · move with the slider / ▲▼ and press SET at each position  3 · LOCK. Saved in the car.</div>
    <div class="row" style="margin-top:6px"><button class="ibtn warn" id="calUnlock">UNLOCK FULL RANGE</button><button class="ibtn" id="calReset">RESET</button></div>
    <div class="calgrid">
      <button class="ibtn" id="calHigh">SET HIGHEST</button>
      <button class="ibtn" id="calCenter">SET STRAIGHT</button>
      <button class="ibtn" id="calLow">SET LOWEST</button>
    </div>
    <div class="calvals"><div>HIGHEST<b id="cvHigh">—</b></div><div>STRAIGHT<b id="cvCtr">—</b></div><div>LOWEST<b id="cvLow">—</b></div></div>
    <div class="hint" id="tiltMsg"></div>
    <div class="row" style="margin-top:4px">
      <button class="ibtn" id="laneGo">GO TO LANE VIEW</button>
      <button class="ibtn" id="laneSave">SAVE AS LANE VIEW</button>
    </div>
    <div class="hint" style="margin-top:4px">Lane view (camera angle for lane-keeping): <b id="laneVal">none</b></div>
  </div>
  <div>
    <div class="lbl">SELF-BRAKING</div>
    <div class="brkrow"><button class="ibtn on" id="brkToggle">ON</button>
      <span>stop forward driving closer than</span><input id="brkCm" type="number" min="5" max="100" value="20"><span>cm</span></div>
    <div class="hint" style="margin-top:4px">Slows from 2× this distance, stops at it. Sideways, rotate and reverse still work.</div>
  </div>
  <div class="lbl">EVENT LOG</div>
  <div class="log" id="log"></div>
</aside>

<dialog id="settings">
  <b>CONNECTION</b>
  <label for="hostIn">CAR ADDRESS (MAIN ESP32)</label>
  <input id="hostIn" placeholder="192.168.4.1">
  <label for="camIn">CAMERA STREAM URL (BLANK = WHAT THE CAR REPORTS)</label>
  <input id="camIn" placeholder="http://192.168.4.100:81/stream">
  <div class="row">
    <button class="ibtn" id="setCancel">CANCEL</button>
    <button class="ibtn on" id="setSave">SAVE + RECONNECT</button>
  </div>
</dialog>

<script>
(() => {
  "use strict";
  const $ = id => document.getElementById(id);
  const store = {
    get(k, d) { try { return localStorage.getItem(k) ?? d; } catch (e) { return d; } },
    set(k, v) { try { localStorage.setItem(k, v); } catch (e) {} }
  };
  const WS_PORT = 81;
  const servedByCar = location.protocol.startsWith("http") && location.hostname;
  let host = store.get("iris.host", servedByCar ? location.hostname : "192.168.4.1");
  let camOverride = store.get("iris.cam", "");
  let camReported = "";

  let ws = null, connected = false, everConnected = false;
  let gear = 3, mode = "", led = false, gearCeil = [20, 40, 60, 80, 100];
  const joy = { x: 0, y: 0 }, keys = new Set();
  let rot = 0, zeroFrames = 0, wheelHold = null, lastTele = 0;

  // ---------------- event log ----------------
  function log(msg, cls = "") {
    const d = document.createElement("div");
    if (cls) d.className = cls;
    d.innerHTML = `<span class="t">${new Date().toTimeString().slice(0, 8)}</span>`;
    d.appendChild(document.createTextNode(msg));
    const l = $("log"); l.prepend(d);
    while (l.children.length > 150) l.lastChild.remove();
  }

  // ---------------- websocket ----------------
  function connect() {
    if (ws) { ws.onclose = null; try { ws.close(); } catch (e) {} }
    $("link").textContent = "…";
    ws = new WebSocket(`ws://${host}:${WS_PORT}/`);
    ws.onopen = () => {
      connected = everConnected = true; setLink(true);
      log("connected to " + host);
      send({ t: "gear", g: gear });
    };
    ws.onclose = () => {
      if (connected) log("link lost", "err");
      connected = false; setLink(false);
    };
    ws.onmessage = ev => {
      let m; try { m = JSON.parse(ev.data); } catch (e) { return; }
      if (m.t === "tele") onTele(m);
      else if (m.t === "hello") onHello(m);
      else if (m.t === "pong") $("rtt").textContent = Math.round(performance.now() - m.id) + "ms";
      else if (m.t === "err") { log("car: " + m.msg, "warn"); $("tiltMsg").textContent = m.msg.toUpperCase(); setTimeout(() => $("tiltMsg").textContent = "", 4000); }
    };
  }
  setInterval(() => { if (!ws || ws.readyState === WebSocket.CLOSED) connect(); }, 2000);
  setInterval(() => send({ t: "ping", id: performance.now() }), 2000);
  setInterval(() => { if (connected && performance.now() - lastTele > 1500) setLink(false, "STALE"); }, 500);

  function send(o) { if (ws && ws.readyState === WebSocket.OPEN) { ws.send(JSON.stringify(o)); return true; } return false; }
  function setLink(ok, txt) {
    $("link").textContent = txt || (ok ? "UP" : "DOWN");
    $("linkDot").className = ok ? "ok" : "bad";
    $("alertLink").classList.toggle("show", !ok && everConnected);
  }

  function onHello(m) {
    if (Array.isArray(m.gears) && m.gears.length === 5) { gearCeil = m.gears; buildGears(); }
    $("fw").textContent = (m.fw || "").toUpperCase();
    if (m.tilt && typeof m.tilt.min === "number") { tiltCfg = m.tilt; }
    if (m.brake) paintBrake(m.brake.on, m.brake.cm, false);
    camReported = m.camIp ? `http://${m.camIp}:81/stream` : "";
    // only reopen if the address actually changed (opening twice jams the one-viewer camera)
    if (camWant && camUrl() !== camActiveUrl) restartCam();
  }

  // ---------------- telemetry ----------------
  const RANGE_SEGS = 20;
  for (let i = 0; i < RANGE_SEGS; i++) $("rbar").appendChild(document.createElement("i"));
  function onTele(m) {
    lastTele = performance.now();
    if ($("link").textContent !== "UP") setLink(true);
    if (m.gear && m.gear !== gear) { gear = m.gear; paintGears(); }
    if (m.mode !== mode) { if (mode) log("mode → " + m.mode); mode = m.mode; }
    const capped = m.effGear !== m.gear;
    $("mode").textContent = m.mode.toUpperCase() + (capped ? ` · G${m.effGear} CAP` : "");
    $("mode").classList.toggle("auto", m.mode !== "manual");
    document.querySelectorAll(".modeBtn").forEach(b => b.classList.toggle("on", b.dataset.mode === m.mode));
    pilotView(m);
    led = !!m.led; $("btnLed").classList.toggle("on", led);
    $("sta").textContent = m.sta;

    const d = m.dist;
    const el = $("range");
    el.className = "range" + (d != null && d < 15 ? " bad" : d != null && d < 30 ? " warn" : "");
    el.innerHTML = d == null ? "CLEAR<small> &gt;4m</small>" : d.toFixed(1) + "<small> cm</small>";
    $("miniRange").textContent = d == null ? "CLEAR" : Math.round(d) + "cm";
    const dd = d == null ? 400 : d;
    const lit = Math.max(0, Math.min(RANGE_SEGS, Math.round(RANGE_SEGS - dd / 5)));
    [...$("rbar").children].forEach((s, i) => s.className = i < lit ? (dd < 15 ? "bad" : dd < 30 ? "warn" : "on") : "");
    document.querySelector("#ladder i").style.setProperty("--pos", (100 - Math.min(100, dd)) + "%");

    for (let i = 0; i < 3; i++) { $("l" + i).classList.toggle("on", !!m.line[i]); $("lr" + i).textContent = m.lineRaw ? m.lineRaw[i] : "—"; }
    const info = m.brk && m.brkOn && ["manual", "auto", "track", "lane"].includes(m.mode) ? "BRAKING · OBSTACLE " + (d != null ? d.toFixed(0) + " cm" : "")
      : m.lifted ? "CAR LIFTED · LINE SENSORS SEE NOTHING" : (d != null && d < 15 ? "OBSTACLE " + d.toFixed(0) + " cm" : "");
    if (m.tiltCal) { tiltCfg = m.tiltCal; paintCal(); }
    if (typeof m.brkOn === "boolean") paintBrake(m.brkOn, m.brkCm, true);
    $("alertInfo").textContent = info; $("alertInfo").classList.toggle("show", !!info);
    drawCar(m.motors || [0, 0, 0, 0]);
    if (typeof m.tilt === "number") onTilt(m.tilt, m.tiltTarget, m.laneTilt);
  }

  // ---------------- wheel diagram ----------------
  function drawCar(ms) {
    const pos = [[14, 10], [14, 66], [124, 10], [124, 66]], lbl = ["FL", "RL", "FR", "RR"];
    let s = `<rect x="44" y="6" width="72" height="104" rx="12" fill="rgba(0,0,0,.35)" stroke="#3dffd0" stroke-opacity=".55"/>
             <path d="M80 16l-7 9h14z" fill="#3dffd0" fill-opacity=".7"/>`;
    // overall motion arrow from the current command
    const c = currentCommand();
    if (c.vx || c.vy) {
      const a = Math.atan2(-c.vy, c.vx), L = 26 * Math.min(1, Math.hypot(c.vx, c.vy));
      const x2 = 80 + L * Math.cos(a), y2 = 62 + L * Math.sin(a);
      s += `<line x1="80" y1="62" x2="${x2}" y2="${y2}" stroke="#fff" stroke-width="3" stroke-linecap="round"/><circle cx="${x2}" cy="${y2}" r="4" fill="#fff"/>`;
    } else if (c.w) {
      s += `<path d="M66 62a14 14 0 1 ${c.w > 0 ? 1 : 0} 28 0" fill="none" stroke="#fff" stroke-width="2.5"/>`;
    } else s += `<circle cx="80" cy="62" r="3" fill="rgba(61,255,208,.4)"/>`;
    ms.forEach((v, i) => {
      const [x, y] = pos[i], col = v === 0 ? "rgba(61,255,208,.3)" : v > 0 ? "#3dffd0" : "#ffc247";
      s += `<rect x="${x}" y="${y}" width="22" height="44" rx="5" fill="${col}" fill-opacity="${v ? .22 : .04}" stroke="${col}"/>`;
      for (let k = 0; k < 4; k++) s += `<line x1="${x + 4}" y1="${y + 8 + k * 9}" x2="${x + 18}" y2="${y + 13 + k * 9}" stroke="${col}" stroke-opacity=".45"/>`;
      if (v) s += `<path d="M${x + 11} ${v > 0 ? y - 1 : y + 45}l-5 ${v > 0 ? 6 : -6}h10z" fill="${col}"/>`;
      s += `<text x="${x + 11}" y="${y + 26}" font-size="9" text-anchor="middle" fill="${v ? "#fff" : col}">${v || lbl[i]}</text>`;
    });
    $("car").innerHTML = s;
  }
  drawCar([0, 0, 0, 0]);

  // ---------------- gears ----------------
  function buildGears() {
    const g = $("gears"); g.innerHTML = "";
    for (let i = 1; i <= 5; i++) {
      const b = document.createElement("button"); b.textContent = "G" + i; b.title = "≤" + gearCeil[i - 1] + " (key " + i + ")";
      b.onclick = () => setGear(i); g.appendChild(b);
    }
    paintGears();
  }
  function paintGears() {
    [...$("gears").children].forEach((b, i) => b.classList.toggle("on", i + 1 === gear));
    $("gearNum").textContent = gear; $("gearCeil").textContent = "≤" + gearCeil[gear - 1];
  }
  function setGear(g) { if (g !== gear) log("gear → " + g); gear = g; paintGears(); send({ t: "gear", g }); }
  buildGears();

  // ---------------- input ----------------
  const joyEl = $("joy"), knob = $("knob"); let jp = null;
  function joyMove(e) {
    const r = joyEl.getBoundingClientRect();
    let x = (e.clientX - r.left - r.width / 2) / (r.width / 2), y = (e.clientY - r.top - r.height / 2) / (r.height / 2);
    const mag = Math.hypot(x, y); if (mag > 1) { x /= mag; y /= mag; }
    joy.x = Math.abs(x) < 0.08 ? 0 : x; joy.y = Math.abs(y) < 0.08 ? 0 : -y;
    knob.style.transform = `translate(${x * r.width * .36}px,${y * r.height * .36}px)`;
  }
  function capture(el, e) { try { el.setPointerCapture(e.pointerId); } catch (err) { /* pointer already gone */ } }
  joyEl.addEventListener("pointerdown", e => { jp = e.pointerId; capture(joyEl, e); joyMove(e); });
  joyEl.addEventListener("pointermove", e => { if (e.pointerId === jp) joyMove(e); });
  const joyEnd = e => { if (e.pointerId !== jp) return; jp = null; joy.x = joy.y = 0; knob.style.transform = ""; };
  joyEl.addEventListener("pointerup", joyEnd); joyEl.addEventListener("pointercancel", joyEnd);

  function holdButton(el, down, up) {
    el.addEventListener("pointerdown", e => { e.preventDefault(); capture(el, e); el.classList.add("held"); down(); });
    const end = () => { el.classList.remove("held"); up(); };
    el.addEventListener("pointerup", end); el.addEventListener("pointercancel", end);
    el.addEventListener("contextmenu", e => e.preventDefault());
  }
  holdButton($("rotL"), () => rot = -1, () => rot = 0);
  holdButton($("rotR"), () => rot = 1, () => rot = 0);

  const KEYMAP = { w: "f", arrowup: "f", s: "b", arrowdown: "b", a: "l", arrowleft: "l", d: "r", arrowright: "r", q: "ccw", e: "cw" };
  addEventListener("keydown", e => {
    if (document.querySelector("dialog[open]")) return;
    const k = e.key.toLowerCase();
    if (KEYMAP[k]) { keys.add(KEYMAP[k]); e.preventDefault(); }
    else if (k >= "1" && k <= "5") setGear(+k);
    else if (k === " ") { e.preventDefault(); stopAll(); }
    else if (k === "l" && !e.repeat) toggleLed();
    else if (k === "h" && !e.repeat) horn();
    else if (k === "t" && !e.repeat) toggleDrawer();
    else if (k === "r") tiltBy(5);
    else if (k === "f") tiltBy(-5);
    else if (k === "c" && !e.repeat) tiltPreset("center");
    else if (k === "b" && !e.repeat) $("btnBrake").click();
  });
  addEventListener("keyup", e => { const k = KEYMAP[e.key.toLowerCase()]; if (k) keys.delete(k); });
  addEventListener("blur", () => { keys.clear(); joy.x = joy.y = 0; rot = 0; wheelHold = null; });

  function currentCommand() {
    let vx = joy.x, vy = joy.y, w = rot;
    if (keys.has("f")) vy += 1; if (keys.has("b")) vy -= 1;
    if (keys.has("r")) vx += 1; if (keys.has("l")) vx -= 1;
    if (keys.has("cw")) w += 1; if (keys.has("ccw")) w -= 1;
    const c = v => Math.max(-1, Math.min(1, v));
    return { vx: c(vx), vy: c(vy), w: c(w) };
  }
  const r2 = v => Math.round(v * 100) / 100, sg = v => (v >= 0 ? "+" : "") + v.toFixed(2);

  // 10 Hz heartbeat while any input is active (the car stops itself 500 ms after the last one)
  setInterval(() => {
    const c = currentCommand();
    $("vec").textContent = `VX ${sg(c.vx)} · VY ${sg(c.vy)} · W ${sg(c.w)}`;
    if (!connected) return;
    if (wheelHold) { send({ t: "wheel", m: wheelHold.m, v: wheelHold.v }); return; }
    const active = c.vx || c.vy || c.w;
    if (active) zeroFrames = 3;
    if (active || zeroFrames > 0) {
      if (!active) zeroFrames--;
      send({ t: "drive", vx: r2(c.vx), vy: r2(c.vy), w: r2(c.w) });
    }
  }, 100);

  // ---------------- actions ----------------
  function stopAll() { joy.x = joy.y = 0; rot = 0; keys.clear(); wheelHold = null; knob.style.transform = ""; send({ t: "stop" }); log("STOP", "warn"); }
  function toggleLed() { send({ t: "led", on: !led }); }
  function horn() { send({ t: "buzz", hz: 880, ms: 250 }); }
  $("btnStop").onclick = stopAll;
  $("btnLed").onclick = toggleLed;
  $("btnHorn").onclick = horn;
  document.querySelectorAll(".modeBtn").forEach(b => b.onclick = () => send({ t: "mode", m: mode === b.dataset.mode ? "manual" : b.dataset.mode }));

  // ---------------- drawer: wheel test + log ----------------
  function toggleDrawer() { $("drawer").classList.toggle("open"); $("drawerBtn").classList.toggle("on", $("drawer").classList.contains("open")); }
  $("drawerBtn").onclick = toggleDrawer; $("drawerClose").onclick = toggleDrawer;
  ["M1 FL", "M2 RL", "M3 FR", "M4 RR"].forEach((name, k) => {
    const lab = document.createElement("span"); lab.textContent = name;
    const f = document.createElement("button"); f.textContent = "FWD ▲";
    const r = document.createElement("button"); r.textContent = "REV ▼";
    holdButton(f, () => wheelHold = { m: k + 1, v: 0.6 }, () => { wheelHold = null; send({ t: "stop" }); });
    holdButton(r, () => wheelHold = { m: k + 1, v: -0.6 }, () => { wheelHold = null; send({ t: "stop" }); });
    $("wheelTest").append(lab, f, r);
  });
  $("fitBtn").onclick = () => { document.body.classList.toggle("fit"); $("fitBtn").textContent = "VIDEO: " + (document.body.classList.contains("fit") ? "FIT" : "FILL"); };
  $("camRetry").onclick = () => restartCam();

  // ---------------- camera ----------------
  // The ESP32-CAM serves ONE stream connection at a time. So: open the stream once,
  // always close our old connection before opening a new one, /kick the camera so a
  // stale viewer can't hold it, and close it when this tab is hidden.
  // A watchdog polls the camera's /status (separate port, always answers) to catch
  // a camera restart, a frozen video, or another device taking the video over.
  const img = $("cam");
  let camTimer = null, camOk = false, camActiveUrl = "", camWant = false;
  let expectedGen = null, srcSetAt = 0, lastFrames = -1, lastUp = 0, statusFails = 0, camOffline = false, takenOver = false;
  function camUrl() { return camOverride || camReported || "http://192.168.4.100:81/stream"; }
  function camBase() { try { const u = new URL(camUrl()); return u.protocol + "//" + u.hostname; } catch (e) { return "http://192.168.4.100"; } }
  function showNoSig(sub, title) {
    $("nosig").style.display = "flex"; $("nosigSub").textContent = sub;
    $("nosigT").textContent = title || "NO SIGNAL";
  }
  // LANE FOLLOW / PARK run on the laptop (tools/autopilot.py), which needs the camera's one
  // video stream. So this page lets go of the video in those modes, shows what the laptop
  // reports, and takes the video back by itself when the mode changes again.
  let laptopVision = false, lastPilotState = "", pilotSince = 0;
  function pilotView(m) {
    const on = m.mode === "lane" || m.mode === "park";
    if (on && !laptopVision) {
      laptopVision = true; pilotSince = Date.now(); lastPilotState = "";
      camWant = false; camOk = false; stopCam();
      log((m.mode === "lane" ? "LANE FOLLOW" : "PARK") + " · video handed to the laptop");
    } else if (!on && laptopVision) {
      laptopVision = false;
      log("autopilot off · taking the video back");
      if (!document.hidden) restartCam();
    }
    if (!on) return;
    const p = m.pilot;
    let sub;
    if (p && p.state) {
      sub = p.state + (p.lines != null ? " · lines " + p.lines : "") + (p.off != null ? " · offset " + (p.off >= 0 ? "+" : "") + p.off.toFixed(2) : "");
      if (p.state !== lastPilotState) { log("autopilot: " + p.state); lastPilotState = p.state; }
    } else {
      sub = Date.now() - pilotSince > 2500 ? "autopilot not running · on the laptop run: python tools/autopilot.py" : "waiting for the laptop…";
    }
    showNoSig(sub + " · STOP or another mode gives the video back", "VIDEO ON LAPTOP");
    $("camStat").textContent = "LAPTOP";
  }
  function timedFetch(url, ms) {
    const ctl = new AbortController();
    const t = setTimeout(() => ctl.abort(), ms);
    return fetch(url, { cache: "no-store", signal: ctl.signal }).finally(() => clearTimeout(t));
  }
  function stopCam() {
    clearTimeout(camTimer);
    img.removeAttribute("src");            // aborts the HTTP request -> frees the camera
    camActiveUrl = "";
  }
  function startCam(delay = 0) {
    stopCam();
    if (laptopVision) return;              // the laptop autopilot has the video
    camWant = true; takenOver = false; camOk = false;
    showNoSig("connecting to " + camUrl());
    $("camStat").textContent = "…";
    camTimer = setTimeout(() => {
      timedFetch(camBase() + "/kick", 1500)
        .then(r => r.text()).then(t => { const g = parseInt(t, 10); expectedGen = Number.isFinite(g) ? g : null; })
        .catch(() => { expectedGen = null; })
        .finally(() => {
          camTimer = setTimeout(() => {
            camActiveUrl = camUrl();
            lastFrames = -1; srcSetAt = Date.now();
            img.src = camActiveUrl + (camActiveUrl.includes("?") ? "&" : "?") + "_=" + Date.now();
          }, 400);
        });
    }, delay);
  }
  function restartCam() { startCam(1200); }
  function camSeen() {
    if (!camOk) log("camera streaming (" + camUrl().replace(/^https?:\/\//, "") + ")");
    camOk = true;
    $("nosig").style.display = "none";
  }
  img.onload = () => { if (img.naturalWidth) camSeen(); };
  // some browsers never fire "load" for a live MJPEG stream - also watch for the first frame
  setInterval(() => {
    if (camActiveUrl && img.naturalWidth > 0) {
      if (!camOk) camSeen();
      $("camStat").textContent = img.naturalWidth + "×" + img.naturalHeight;
    }
  }, 400);
  img.onerror = () => {
    if (!camWant || !camActiveUrl) return;   // our own abort, not a failure
    if (camOk) log("camera lost", "err");
    camOk = false;
    $("camStat").textContent = "DOWN";
    stopCam();
    showNoSig("camera not reachable · retrying");
    camTimer = setTimeout(() => startCam(0), 3000);
  };

  // watchdog: every 2.5 s while we want video
  setInterval(() => {
    if (!camWant || document.hidden) return;
    timedFetch(camBase() + "/status", 2000).then(r => r.json()).then(s => {
      statusFails = 0;
      readOrient(s);
      if (camOffline) { camOffline = false; log("camera back online"); lastUp = s.up || 0; restartCam(); return; }
      if (lastUp && typeof s.up === "number" && s.up < lastUp) {
        lastUp = s.up; log("camera restarted · reconnecting video", "warn"); restartCam(); return;
      }
      lastUp = s.up || lastUp;
      if (!camActiveUrl || takenOver || typeof s.gen !== "number" || expectedGen === null) return;
      const age = Date.now() - srcSetAt;
      if (s.gen === expectedGen) {
        if (s.frames === lastFrames && age > 4000) { log("video froze · reconnecting", "warn"); restartCam(); return; }
        lastFrames = s.frames;
      } else if (s.gen > expectedGen) {
        takenOver = true; camOk = false; stopCam();
        log("video taken by another device", "warn");
        showNoSig("video is open on another device · TOOLS → RELOAD CAMERA to take it back");
      } else if (age > 5000) {
        log("video didn't start · retrying", "warn"); restartCam();
      }
    }).catch(() => {
      statusFails++;
      if (statusFails === 2 && !camOffline) {
        camOffline = true; camOk = false; stopCam();
        log("camera offline", "err");
        showNoSig("camera offline · waiting for it to come back…");
      }
    });
  }, 2500);

  // free the camera when this page is hidden; reconnect when it's back
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) { camWant = false; camOk = false; stopCam(); showNoSig("video paused while this tab is hidden"); }
    else restartCam();
  });
  addEventListener("pagehide", () => { camWant = false; stopCam(); });

  // video size / flip / mirror: the camera applies these to the RUNNING stream,
  // so the video is NOT restarted (restarting is what caused NO SIGNAL before).
  function camControl(q, label) {
    timedFetch(camBase() + "/control?" + q, 2500).then(r => r.json()).then(readOrient)
      .catch(() => log("camera didn't answer (" + label + ")", "err"));
    log("camera → " + label);
  }
  document.querySelectorAll("[data-fs]").forEach(b => b.onclick = () => camControl("framesize=" + b.dataset.fs, b.textContent));
  const orient = { vflip: 1, hmirror: 0 };     // camera firmware defaults
  function paintOrient() {
    $("flipBtn").textContent = "FLIP ↕ " + (orient.vflip ? "ON" : "OFF");
    $("mirrorBtn").textContent = "MIRROR ↔ " + (orient.hmirror ? "ON" : "OFF");
    $("flipBtn").classList.toggle("on", !!orient.vflip);
    $("mirrorBtn").classList.toggle("on", !!orient.hmirror);
  }
  function readOrient(s) {
    if (s && typeof s.vflip === "number") orient.vflip = s.vflip;
    if (s && typeof s.hmirror === "number") orient.hmirror = s.hmirror;
    paintOrient();
  }
  $("flipBtn").onclick = () => { const v = orient.vflip ? 0 : 1; camControl("vflip=" + v, "flip " + (v ? "on" : "off")); };
  $("mirrorBtn").onclick = () => { const v = orient.hmirror ? 0 : 1; camControl("hmirror=" + v, "mirror " + (v ? "on" : "off")); };
  paintOrient();

  // ---------------- camera tilt (servo on pin 26) ----------------
  let tiltCfg = { min: 40, max: 140, center: 90, up: 1, low: 40, high: 140, unlocked: false };
  let tiltShown = null, tiltDragging = false, tiltSendAt = 0, laneSaved = null;
  // "up" fraction 0 (bottom) .. 1 (top) <-> servo angle
  const down = () => (tiltCfg.up ?? (tiltCfg.invert ? -1 : 1)) < 0;   // servo angle up = camera down
  const upFrac = a => { const f = (a - tiltCfg.min) / Math.max(1, tiltCfg.max - tiltCfg.min); return down() ? 1 - f : f; };
  const angleAt = f => Math.round(down() ? tiltCfg.max - f * (tiltCfg.max - tiltCfg.min) : tiltCfg.min + f * (tiltCfg.max - tiltCfg.min));
  function paintCal() {
    $("cvHigh").textContent = tiltCfg.high + "°"; $("cvLow").textContent = tiltCfg.low + "°"; $("cvCtr").textContent = tiltCfg.center + "°";
    const u = $("calUnlock"); u.classList.toggle("on", !!tiltCfg.unlocked); u.textContent = tiltCfg.unlocked ? "LOCK RANGE" : "UNLOCK FULL RANGE";
    $("tctr").style.top = ((1 - Math.max(0, Math.min(1, upFrac(tiltCfg.center)))) * 100) + "%";
  }
  let brkEditing = false;
  function paintBrake(on, cm, fromTele) {
    $("btnBrake").classList.toggle("on", !!on);
    const t = $("brkToggle"); t.classList.toggle("on", !!on); t.textContent = on ? "ON" : "OFF";
    if (typeof cm === "number" && !brkEditing && document.activeElement !== $("brkCm")) $("brkCm").value = cm;
  }
  const brakeSet = o => { send(Object.assign({ t: "brake" }, o)); log("self-braking → " + JSON.stringify(o)); };
  $("btnBrake").onclick = $("brkToggle").onclick = () => brakeSet({ on: !$("brkToggle").classList.contains("on") });
  $("brkCm").addEventListener("change", e => { const v = Math.max(5, Math.min(100, +e.target.value || 20)); e.target.value = v; brakeSet({ cm: v }); });
  $("calUnlock").onclick = () => { const on = !tiltCfg.unlocked; send({ t: "tilt", unlock: on }); log(on ? "tilt range unlocked (setup)" : "tilt range locked"); };
  let tiltTargetNow = null;
  function calSet(which, label) {
    if (!connected) { $("tiltMsg").textContent = "NOT CONNECTED TO THE CAR"; return; }
    send({ t: "tilt", set: which });
    const msg = label + (tiltTargetNow != null ? " = " + tiltTargetNow + "°" : "") + " · SENT";
    $("tiltMsg").textContent = msg; log("tilt: " + msg.toLowerCase());
  }
  $("calHigh").onclick = () => calSet("high", "HIGHEST");
  $("calLow").onclick = () => calSet("low", "LOWEST");
  $("calCenter").onclick = () => calSet("center", "STRAIGHT");
  $("calReset").onclick = () => { if (confirm("Reset the camera tilt calibration to the defaults?")) { send({ t: "tilt", resetCal: true }); log("tilt calibration reset"); } };
  function paintTilt(target) {
    const f = Math.max(0, Math.min(1, upFrac(target)));
    $("tknob").style.top = ((1 - f) * 100) + "%";
  }
  function onTilt(now, target, lane) {
    tiltTargetNow = target;
    $("tval").textContent = now + "°";
    if (!tiltDragging) paintTilt(target);
    laneSaved = (typeof lane === "number") ? lane : null;
    $("laneVal").textContent = laneSaved === null ? "none" : laneSaved + "°";
    const tl = $("tlane");
    if (laneSaved === null) tl.style.display = "none";
    else { tl.style.display = "block"; tl.style.top = ((1 - Math.max(0, Math.min(1, upFrac(laneSaved)))) * 100) + "%"; }
  }
  function tiltBy(d) { send({ t: "tilt", d }); }
  function tiltPreset(p) { send({ t: "tilt", preset: p }); log("tilt → " + p); }
  const tr = $("ttrack");
  function trackAngle(e) {
    const r = tr.getBoundingClientRect();
    const f = 1 - Math.max(0, Math.min(1, (e.clientY - r.top) / r.height));
    return { f, a: angleAt(f) };
  }
  tr.addEventListener("pointerdown", e => {
    tiltDragging = true; capture(tr, e);
    const { f, a } = trackAngle(e); $("tknob").style.top = ((1 - f) * 100) + "%"; send({ t: "tilt", a }); tiltSendAt = Date.now();
  });
  tr.addEventListener("pointermove", e => {
    if (!tiltDragging) return;
    const { f, a } = trackAngle(e); $("tknob").style.top = ((1 - f) * 100) + "%";
    if (Date.now() - tiltSendAt > 90) { send({ t: "tilt", a }); tiltSendAt = Date.now(); }
  });
  const tiltEnd = e => { if (!tiltDragging) return; tiltDragging = false; send({ t: "tilt", a: trackAngle(e).a }); };
  tr.addEventListener("pointerup", tiltEnd);
  tr.addEventListener("pointercancel", () => { tiltDragging = false; });
  // ▲ / ▼: tap = 3°, hold = keeps moving
  let tiltHoldTimer = null;
  function tiltHold(dir) { tiltBy(3 * dir); clearInterval(tiltHoldTimer); tiltHoldTimer = setInterval(() => tiltBy(3 * dir), 120); }
  holdButton($("tiltUp"), () => tiltHold(1), () => clearInterval(tiltHoldTimer));
  holdButton($("tiltDn"), () => tiltHold(-1), () => clearInterval(tiltHoldTimer));
  $("tiltCtr").onclick = () => tiltPreset("center");
  $("laneGo").onclick = () => tiltPreset("lane");
  $("laneSave").onclick = () => { send({ t: "tilt", save: "lane" }); log("lane view saved"); };
  paintCal();

  // ---------------- settings ----------------
  const dlg = $("settings");
  $("settingsBtn").onclick = () => { $("hostIn").value = host; $("camIn").value = camOverride; dlg.showModal(); };
  $("setCancel").onclick = () => dlg.close();
  $("setSave").onclick = () => {
    host = $("hostIn").value.trim() || "192.168.4.1"; camOverride = $("camIn").value.trim();
    store.set("iris.host", host); store.set("iris.cam", camOverride);
    dlg.close(); log("settings saved → " + host); connect(); restartCam();
  };

  // stop the car if the page is hidden (tab switch, phone locked)
  document.addEventListener("visibilitychange", () => { if (document.hidden) stopAll(); });

  log("dashboard loaded");
  connect();
  startCam();
})();
</script>
</body>
</html>
)rawliteral";
