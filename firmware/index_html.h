#pragma once
#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no">
<title>F1 CAR // TELEMETRY CONTROL</title>
<style>
  :root{
    /* harbor navy theme */
    --bg:#0a1727;
    --panel:#112238;
    --panel-line:#1f3a58;
    --text:#dbe6f1;
    --dim:#7690ab;
    --white:#f0ece2;      /* off-white (was red) */
    --white-dim:#8f98a2;
    --blue:#7ec8f2;       /* light blue (was yellow) */
    --blue-dim:#2d6a94;
    --green:#28c76f;
    --video-bg:#040b14;
  }
  *{box-sizing:border-box; -webkit-tap-highlight-color:transparent; user-select:none;}
  html,body{
    height:100%; margin:0; background:var(--bg); color:var(--text);
    font-family:'Segoe UI', system-ui, -apple-system, Helvetica, Arial, sans-serif;
    overflow:hidden; touch-action:none;
  }
  .num{ font-family:'Consolas','SF Mono','Courier New',monospace; font-variant-numeric:tabular-nums; }

  /* 100svh sizes to the smallest possible visible viewport (toolbar showing),
     so nothing at the bottom ever gets clipped. */
  #app{ height:100vh; height:100svh; display:flex; flex-direction:column; }

  /* --- top status bar --- */
  #statusbar{
    display:flex; align-items:center; justify-content:space-between;
    padding:8px 14px; border-bottom:1px solid var(--panel-line);
    font-size:12px; letter-spacing:1.5px; color:var(--dim); text-transform:uppercase;
    gap:10px; flex-shrink:0;
  }
  #statusbar .brand{ color:var(--white); font-weight:700; }
  #statusbar .side{ display:flex; align-items:center; }
  #dot{ width:8px; height:8px; border-radius:50%; background:var(--white); display:inline-block; margin-right:6px; }
  #dot.live{ background:var(--green); }

  /* --- main race area: STEERING | VIDEO | TELEMETRY | THROTTLE --- */
  #main{
    flex:1; display:flex; align-items:stretch; justify-content:space-between;
    padding:10px 14px 14px; gap:12px; min-height:0;
  }

  /* --- steering column (far left) ---
     A 3-row grid: [space above] [steering bar] [space below]. The two outer rows
     are equal (minmax(0,1fr)), so the steering bar always sits dead-center and
     is never moved by anything placed above or below it.
     margin-top:-10px lets the column start right at the status bar, so the top
     row is exactly x = (distance from the top bar to the steering bar). */
  #steerCol{
    flex:1 1 0; min-width:120px; margin-top:-10px;
    display:grid; grid-template-rows:minmax(0,1fr) auto minmax(0,1fr);
  }

  /* control buttons: height = x/2 (half the space above the bar), vertically
     centered in that space (so the gap above and below them is x/4), and the
     row spans the full width of the steering bar, one half each. */
  /* the gyro button below the bar uses the exact same rule, so the two button
     rows mirror each other around the steering bar. */
  .btnRow{
    align-self:center; height:50%;
    display:flex; gap:6px;
  }
  .ctrlBtn{
    flex:1 1 0; min-width:0; height:100%;
    display:flex; align-items:center; justify-content:center; text-align:center;
    background:var(--panel); border:1px solid var(--panel-line); color:var(--dim);
    border-radius:6px; padding:0 3px;
    font-family:inherit; font-size:10px; font-weight:700; letter-spacing:.5px;
    line-height:1.15; text-transform:uppercase;
  }
  #revBtn.active{ background:var(--blue); border-color:var(--blue); color:#04182b; }
  #acBtn.active{ background:var(--green); border-color:var(--green); color:#04240f; }

  #steerTrack{
    position:relative; width:100%;
    height:clamp(90px, 38vh, 160px);   /* thick on the y-axis */
    background:var(--panel);
    border:1px solid var(--panel-line); border-radius:10px; overflow:hidden;
    touch-action:none;
  }
  #steerCenterTick{
    position:absolute; left:50%; top:0; bottom:0; width:1px; background:var(--panel-line);
  }
  #steerFill{
    position:absolute; top:0; bottom:0; left:50%; width:0%;
    background:linear-gradient(90deg, var(--blue), var(--blue-dim));
  }
  #steerThumb{
    position:absolute; top:4px; bottom:4px; left:50%; width:18px;
    background:var(--bg); border:2px solid var(--white);
    border-radius:4px; transform:translateX(-50%);
  }

  /* gyro mode: the bar fades and ignores touch, but still moves from the tilt */
  #steerTrack{ transition:opacity .25s; }
  #steerTrack.locked{ opacity:.5; pointer-events:none; }
  #gyroBtn.active{ background:var(--blue); border-color:var(--blue); color:#04182b; }

  /* label / scale / readout now live inside the bar (the space below it
     belongs to the gyro button), drawn on top and ignoring touch */
  #steerHud{
    position:absolute; inset:0; z-index:3; pointer-events:none;
    display:flex; flex-direction:column; justify-content:space-between;
    padding:6px 8px;
    text-shadow:0 0 4px #04182b, 0 0 8px #04182b;
  }
  #steerScale{
    display:flex; justify-content:space-between;
    font-size:9px; letter-spacing:1px; color:var(--text);
  }
  #steerInfo{ display:flex; flex-direction:column; align-items:center; line-height:1.1; }
  #steerLabel{ font-size:9px; letter-spacing:2px; color:var(--text); text-transform:uppercase; }
  #steerReadout{ font-size:16px; color:var(--text); }

  /* --- video column: width is set by JS so the box matches the 4:3 frame --- */
  #videoCol{
    flex:none; width:40%; display:flex; align-items:center; justify-content:center; min-height:0;
  }
  .landbox{
    position:relative; background:var(--video-bg); border:1px solid var(--panel-line);
    border-radius:8px; overflow:hidden; min-height:0;
  }
  #videoBox{
    width:100%; aspect-ratio:4 / 3;   /* JS overrides the height to be exact */
    display:flex; align-items:center; justify-content:center;
  }
  #videoBox .tag{
    position:absolute; top:8px; left:10px; font-size:10px; letter-spacing:2px;
    color:#34506d; text-transform:uppercase; z-index:2; pointer-events:none; transition:color .2s;
  }
  #videoBox .tag.live{ color:var(--green); }
  #camStream{
    position:absolute; inset:0; width:100%; height:100%;
    object-fit:contain; background:var(--video-bg); z-index:1;
  }

  /* --- telemetry column (next to the video) --- */
  #graphBox{
    flex:1.1 1 0; min-width:0; background:var(--panel);
    display:flex; flex-direction:column;
  }
  #graphHead{
    display:flex; flex-wrap:wrap; align-items:center; justify-content:space-between;
    gap:4px 10px; padding:8px 10px 0; flex-shrink:0;
    font-size:10px; letter-spacing:1.5px; color:var(--dim); text-transform:uppercase;
  }
  #graphLegend{ display:flex; gap:10px; letter-spacing:1px; }
  #graphLegend span{ display:inline-flex; align-items:center; gap:5px; }
  #graphLegend i{ width:8px; height:8px; border-radius:50%; display:inline-block; }
  #graphLegend .thr i{ background:var(--white); }
  #graphLegend .str i{ background:var(--blue); }
  #graphWrap{ position:relative; flex:1; min-height:0; }
  #graphCanvas{ position:absolute; inset:0; width:100%; height:100%; display:block; }

  /* --- throttle column (far right) --- */
  #throttleCol{
    display:flex; flex-direction:column; align-items:center;
    width:clamp(90px, 16vw, 130px); flex-shrink:0; min-height:0;
  }
  #throttleLabel{ font-size:11px; letter-spacing:2px; color:var(--dim); text-transform:uppercase; margin-bottom:6px; flex-shrink:0; }
  #throttleReadout{ font-size:20px; margin-bottom:10px; flex-shrink:0; }
  #sliderTrack{
    position:relative; flex:1; min-height:0;
    width:clamp(70px, 12vw, 100px);    /* thick on the x-axis */
    background:var(--panel);
    border:1px solid var(--panel-line); border-radius:10px; overflow:hidden;
    touch-action:none;
  }
  #sliderFill{
    position:absolute; left:0; right:0; bottom:0; height:0%;
    background:linear-gradient(180deg, var(--white), var(--white-dim));
  }
  #sliderFill.rev{ background:linear-gradient(180deg, var(--blue), var(--blue-dim)); }
  #sliderThumb{
    position:absolute; left:4px; right:4px; height:18px; bottom:0%;
    background:var(--bg); border:2px solid var(--white);
    border-radius:4px; transform:translateY(50%);
  }

  /* --- enable-controls overlay --- */
  #overlay{
    position:fixed; inset:0; background:rgba(10,23,39,0.97); display:flex; flex-direction:column;
    align-items:center; justify-content:center; text-align:center; padding:24px; z-index:10;
  }
  #overlay h1{ font-size:20px; letter-spacing:2px; color:var(--white); margin:0 0 6px; text-transform:uppercase; }
  #overlay p{ color:var(--dim); font-size:13px; max-width:280px; line-height:1.5; margin:0 0 20px; }
  #startBtn{
    background:var(--white); color:#0a1727; border:none; padding:14px 32px; border-radius:6px;
    font-size:15px; font-weight:700; letter-spacing:2px; text-transform:uppercase;
  }

  @media (orientation:portrait){
    #rotateHint{ display:flex; }
  }
  #rotateHint{
    display:none; position:fixed; inset:0; background:var(--bg); z-index:20;
    align-items:center; justify-content:center; text-align:center; padding:30px;
    color:var(--dim); font-size:14px; letter-spacing:1px; line-height:1.6;
  }
</style>
</head>
<body>

<div id="rotateHint">ROTATE YOUR PHONE TO LANDSCAPE<br>FOR THE FULL CONTROL LAYOUT</div>

<div id="overlay">
  <h1>F1 Car // Enable Controls</h1>
  <p>Make sure you're connected to the F1_CAR WiFi network first. Steer with the slider on the left, throttle with the slider on the right — tap start to connect.</p>
  <button id="startBtn">Start</button>
</div>

<div id="app">
  <div id="statusbar">
    <div class="side left"><span class="brand">F1_CAR</span>&nbsp;TELEMETRY LINK</div>
    <div class="side right"><span id="dot"></span><span id="connText">CONNECTING</span></div>
  </div>

  <div id="main">
    <!-- 1. steering (buttons above the bar, gyro button below it) -->
    <div id="steerCol">
      <div id="ctrlRow" class="btnRow">
        <button id="revBtn" class="ctrlBtn">Forward</button>
        <button id="acBtn" class="ctrlBtn">Auto-Center: Off</button>
      </div>
      <div id="steerTrack">
        <div id="steerCenterTick"></div>
        <div id="steerFill"></div>
        <div id="steerThumb"></div>
        <div id="steerHud">
          <div id="steerScale"><span>-100</span><span>0</span><span>100</span></div>
          <div id="steerInfo">
            <span id="steerLabel">Steering</span>
            <span id="steerReadout" class="num">0%</span>
          </div>
        </div>
      </div>
      <div id="gyroRow" class="btnRow">
        <button id="gyroBtn" class="ctrlBtn">Gyro: Off</button>
      </div>
    </div>

    <!-- 2. live view -->
    <div id="videoCol">
      <div id="videoBox" class="landbox">
        <span class="tag" id="camTag">CAM // OFFLINE</span>
        <img id="camStream" alt="">
      </div>
    </div>

    <!-- 3. telemetry -->
    <div id="graphBox" class="landbox">
      <div id="graphHead">
        <span>Telemetry Graph</span>
        <div id="graphLegend">
          <span class="thr"><i></i>Throttle</span>
          <span class="str"><i></i>Steering</span>
        </div>
      </div>
      <div id="graphWrap"><canvas id="graphCanvas"></canvas></div>
    </div>

    <!-- 4. throttle -->
    <div id="throttleCol">
      <div id="throttleLabel">Throttle</div>
      <div id="throttleReadout" class="num">0%</div>
      <div id="sliderTrack">
        <div id="sliderFill"></div>
        <div id="sliderThumb"></div>
      </div>
    </div>
  </div>
</div>

<script>
(function(){
  // ---------------- config ----------------
  var ESP_IP = window.location.hostname || '192.168.4.1'; // uses the IP the page was served from (or 192.168.4.1 default)
  var SEND_HZ = 20;
  var HIST_LEN = 150; // ~7.5s of history at SEND_HZ
  var AUTOCENTER_MS = 180; // duration of the snap-back-to-center animation
  var VIDEO_ASPECT = 4 / 3;     // camera frame is 320x240
  var VIDEO_MAX_FRAC = 0.5;     // video box never takes more than this share of the width

  // graph colors (match the CSS theme)
  var COL_THROTTLE = '#f0ece2';
  var COL_STEER = '#7ec8f2';

  // gyro steering
  var GYRO_FULL_DEG = 90;   // wheel angle (degrees) that equals full lock (+-100%)
  var GYRO_DIR = 1;         // set to -1 if tilting right steers left on your phone
  var GYRO_SMOOTH = 0.35;   // 0..1, higher = snappier, lower = smoother
  var GYRO_TIMEOUT_MS = 1500; // no sensor data within this long -> treat as blocked

  // ---------------- state ----------------
  var steerPercent = 0;      // -100..100
  var throttlePercent = 0;   // 0..100 (magnitude only, from slider)
  var throttleSigned = 0;    // -100..100 (signed, for sending + graphing)
  var isReverse = false;
  var autoCenterEnabled = false; // OFF by default = sliders hold position on release

  var ws = null;
  var wsReady = false;

  var steerHist = new Array(HIST_LEN).fill(0);
  var throttleHist = new Array(HIST_LEN).fill(0);

  // ---------------- DOM ----------------
  var overlay = document.getElementById('overlay');
  var startBtn = document.getElementById('startBtn');
  var revBtn = document.getElementById('revBtn');
  var acBtn = document.getElementById('acBtn');
  var gyroBtn = document.getElementById('gyroBtn');
  var dot = document.getElementById('dot');
  var connText = document.getElementById('connText');

  var mainEl = document.getElementById('main');
  var videoCol = document.getElementById('videoCol');
  var videoBox = document.getElementById('videoBox');
  var camStream = document.getElementById('camStream');
  var camTag = document.getElementById('camTag');

  var steerReadout = document.getElementById('steerReadout');
  var steerTrack = document.getElementById('steerTrack');
  var steerFill = document.getElementById('steerFill');
  var steerThumb = document.getElementById('steerThumb');

  var throttleReadout = document.getElementById('throttleReadout');
  var sliderTrack = document.getElementById('sliderTrack');
  var sliderFill = document.getElementById('sliderFill');
  var sliderThumb = document.getElementById('sliderThumb');

  var graphCanvas = document.getElementById('graphCanvas');
  var gctx = graphCanvas.getContext('2d');

  // ---------------- layout: size the video box to the 4:3 frame ----------------
  // The video column is as wide as the available height allows at 4:3 (capped to
  // a share of the screen width), so the picture fills its box with no black bars.
  function fitVideo(){
    var H = videoCol.clientHeight;
    var W = mainEl.clientWidth;
    if (H <= 0 || W <= 0) return;
    var w = Math.min(H * VIDEO_ASPECT, W * VIDEO_MAX_FRAC);
    videoCol.style.width = Math.floor(w) + 'px';
    videoBox.style.height = Math.floor(w / VIDEO_ASPECT) + 'px';
  }

  // ---------------- camera video stream (dedicated port 81) ----------------
  function startStream(){
    camStream.src = 'http://' + ESP_IP + ':81/stream';
    camStream.onload = function(){
      camTag.textContent = 'CAM // LIVE';
      camTag.className = 'tag live';
    };
    camStream.onerror = function(){
      camTag.textContent = 'CAM // RECONNECTING';
      camTag.className = 'tag';
      setTimeout(startStream, 1500);
    };
  }
  startStream();

  // ---------------- websocket (control only — port 80) ----------------
  function connectWS(){
    ws = new WebSocket('ws://' + ESP_IP + '/ws');
    ws.onopen = function(){ wsReady = true; dot.className='live'; connText.textContent='LIVE'; };
    ws.onclose = function(){
      wsReady = false; dot.className=''; connText.textContent='RECONNECTING';
      setTimeout(connectWS, 1000);
    };
    ws.onerror = function(){ try{ ws.close(); }catch(e){} };
  }
  connectWS();


  function sendState(){
    if (!wsReady) return;
    var s = Math.round(steerPercent);
    var t = Math.round(throttleSigned);
    try{ ws.send(JSON.stringify({s:s, t:t})); }catch(e){}
  }

  // ---------------- steering slider (horizontal, touch) ----------------
  function setSteerFromClientX(clientX){
    var rect = steerTrack.getBoundingClientRect();
    var frac = (clientX - rect.left) / rect.width; // 0 at left, 1 at right
    frac = Math.max(0, Math.min(1, frac));
    steerPercent = Math.round(frac * 200 - 100); // -100..100
    renderSteer();
  }
  function renderSteer(){
    var posPct = (steerPercent + 100) / 2; // 0..100, position along track
    steerThumb.style.left = posPct + '%';
    if (steerPercent >= 0){
      steerFill.style.left = '50%';
      steerFill.style.width = (posPct - 50) + '%';
    } else {
      steerFill.style.left = posPct + '%';
      steerFill.style.width = (50 - posPct) + '%';
    }
    steerReadout.textContent = steerPercent + '%';
  }
  renderSteer();

  // Pointer Events give each finger its own pointerId, and setPointerCapture
  // locks a pointer to the element it started on, so each slider only reacts
  // to its own finger even when both are used at once.
  function bindDrag(el, onPos, onRelease){
    var activeId = null;
    el.addEventListener('pointerdown', function(e){
      if (activeId !== null) return; // ignore a second finger on the same control
      activeId = e.pointerId;
      el.setPointerCapture(e.pointerId);
      onPos(e);
      e.preventDefault();
    });
    el.addEventListener('pointermove', function(e){
      if (e.pointerId !== activeId) return;
      onPos(e);
      e.preventDefault();
    });
    function release(e){
      if (e.pointerId !== activeId) return;
      activeId = null;
      if (onRelease) onRelease();
    }
    el.addEventListener('pointerup', release);
    el.addEventListener('pointercancel', release);
    el.addEventListener('lostpointercapture', release);
  }

  // ---------------- auto-center: snap back to 0 on release, if enabled ----------------
  function animateSteerToCenter(){
    var start = steerPercent, t0 = performance.now();
    (function step(now){
      var t = Math.min(1, (now - t0) / AUTOCENTER_MS);
      steerPercent = Math.round(start * (1 - t));
      renderSteer();
      if (t < 1) requestAnimationFrame(step);
      else { steerPercent = 0; renderSteer(); sendState(); }
    })(t0);
  }
  function animateThrottleToZero(){
    var start = throttlePercent, t0 = performance.now();
    (function step(now){
      var t = Math.min(1, (now - t0) / AUTOCENTER_MS);
      throttlePercent = Math.round(start * (1 - t));
      renderThrottle();
      if (t < 1) requestAnimationFrame(step);
      else { throttlePercent = 0; renderThrottle(); sendState(); }
    })(t0);
  }

  bindDrag(steerTrack, function(e){ if (!gyroOn) setSteerFromClientX(e.clientX); }, function(){
    if (autoCenterEnabled) animateSteerToCenter();
  });

  // ---------------- throttle slider (vertical, touch) ----------------
  function setThrottleFromClientY(clientY){
    var rect = sliderTrack.getBoundingClientRect();
    var frac = (rect.bottom - clientY) / rect.height; // 0 at bottom, 1 at top
    frac = Math.max(0, Math.min(1, frac));
    throttlePercent = Math.round(frac * 100);
    renderThrottle();
  }
  function renderThrottle(){
    sliderFill.style.height = throttlePercent + '%';
    sliderFill.className = isReverse ? 'rev' : '';
    sliderThumb.style.bottom = throttlePercent + '%';
    var sign = isReverse ? '-' : '';
    throttleReadout.textContent = sign + throttlePercent + '%';
    throttleSigned = throttlePercent * (isReverse ? -1 : 1);
  }
  renderThrottle();

  bindDrag(sliderTrack, function(e){ setThrottleFromClientY(e.clientY); }, function(){
    if (autoCenterEnabled) animateThrottleToZero();
  });

  // ---------------- reverse toggle (above the steering bar) ----------------
  revBtn.addEventListener('click', function(){
    isReverse = !isReverse;
    revBtn.textContent = isReverse ? 'Reverse' : 'Forward';
    revBtn.className = 'ctrlBtn' + (isReverse ? ' active' : '');
    renderThrottle();
  });

  // ---------------- auto-center toggle (above the steering bar) ----------------
  acBtn.addEventListener('click', function(){
    autoCenterEnabled = !autoCenterEnabled;
    acBtn.textContent = 'Auto-Center: ' + (autoCenterEnabled ? 'On' : 'Off');
    acBtn.className = 'ctrlBtn' + (autoCenterEnabled ? ' active' : '');
  });

  // ---------------- gyro steering (below the steering bar) ----------------
  // The phone is held like a steering wheel (landscape, screen facing you).
  // We work out which way "down" points in the screen's own frame from the
  // orientation sensor, and turn that into a wheel angle: 0 = upright, rotating
  // the phone clockwise = steer right, counter-clockwise = steer left, and
  // +-GYRO_FULL_DEG = full lock. Using the gravity direction (rather than raw
  // alpha/beta/gamma) avoids the gimbal-lock jitter when the phone is upright.
  var gyroOn = false;
  var gyroGotData = false;
  var gyroTimer = null;
  var gyroMsgTimer = null;
  var gyroSteer = 0; // smoothed, un-rounded steering value

  function screenAngle(){
    if (screen.orientation && typeof screen.orientation.angle === 'number') return screen.orientation.angle;
    if (typeof window.orientation === 'number') return (window.orientation + 360) % 360;
    return 90;
  }

  function onTilt(e){
    if (e.beta === null || e.gamma === null || e.beta === undefined || e.gamma === undefined) return;
    gyroGotData = true;
    var b = e.beta * Math.PI / 180, g = e.gamma * Math.PI / 180;
    // "down" expressed in the device's own axes
    var dx = Math.cos(b) * Math.sin(g);
    var dy = -Math.sin(b);
    // rotate into the screen's frame (xs = to the user's right, ys = up)
    var a = screenAngle(), xs, ys;
    if (a === 90)       { xs = -dy; ys = dx; }
    else if (a === 270) { xs = dy;  ys = -dx; }
    else if (a === 180) { xs = -dx; ys = -dy; }
    else                { xs = dx;  ys = dy; }
    // phone lying nearly flat: no usable wheel angle, hold the last value
    if (Math.sqrt(xs * xs + ys * ys) < 0.3) return;
    var deg = Math.atan2(xs, -ys) * 180 / Math.PI * GYRO_DIR;
    var target = Math.max(-100, Math.min(100, deg / GYRO_FULL_DEG * 100));
    gyroSteer += (target - gyroSteer) * GYRO_SMOOTH;
    steerPercent = Math.round(gyroSteer);
    renderSteer();
  }

  function setGyroUI(on){
    gyroBtn.className = 'ctrlBtn' + (on ? ' active' : '');
    gyroBtn.textContent = 'Gyro: ' + (on ? 'On' : 'Off');
    steerTrack.classList.toggle('locked', on);
  }

  function flashGyroMsg(msg){
    gyroBtn.className = 'ctrlBtn';
    gyroBtn.textContent = msg;
    clearTimeout(gyroMsgTimer);
    gyroMsgTimer = setTimeout(function(){ setGyroUI(gyroOn); }, 2500);
  }

  function stopGyro(){
    window.removeEventListener('deviceorientation', onTilt);
    clearTimeout(gyroTimer);
    var was = gyroOn;
    gyroOn = false;
    setGyroUI(false);
    if (was) animateSteerToCenter(); // never leave the car steering after switching off
  }

  function beginGyro(){
    gyroGotData = false;
    gyroSteer = steerPercent; // start from wherever the slider is, no jump
    gyroOn = true;
    setGyroUI(true);
    window.addEventListener('deviceorientation', onTilt);
    clearTimeout(gyroTimer);
    gyroTimer = setTimeout(function(){
      if (gyroOn && !gyroGotData){
        stopGyro();
        flashGyroMsg('No gyro access');
      }
    }, GYRO_TIMEOUT_MS);
  }

  gyroBtn.addEventListener('click', function(){
    if (gyroOn){ stopGyro(); return; }
    if (typeof DeviceOrientationEvent === 'undefined'){ flashGyroMsg('No gyro access'); return; }
    // iOS asks for permission, and only from a tap
    if (typeof DeviceOrientationEvent.requestPermission === 'function'){
      DeviceOrientationEvent.requestPermission().then(function(r){
        if (r === 'granted') beginGyro(); else flashGyroMsg('Gyro denied');
      }).catch(function(){ flashGyroMsg('No gyro access'); });
    } else {
      beginGyro();
    }
  });

  // ---------------- live telemetry graph ----------------
  function fitCanvas(){
    var dpr = window.devicePixelRatio || 1;
    var rect = graphCanvas.getBoundingClientRect();
    graphCanvas.width = Math.max(1, Math.round(rect.width * dpr));
    graphCanvas.height = Math.max(1, Math.round(rect.height * dpr));
    gctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  }

  function relayout(){
    fitVideo();
    fitCanvas();
    drawGraph();
  }
  window.addEventListener('resize', relayout);
  window.addEventListener('orientationchange', function(){ setTimeout(relayout, 300); });

  function drawGraph(){
    var w = graphCanvas.clientWidth, h = graphCanvas.clientHeight;
    if (w === 0 || h === 0) return;
    gctx.clearRect(0, 0, w, h);

    function yFor(v){ return h/2 - (v/100) * (h/2 - 8); }

    // zero line
    gctx.strokeStyle = 'rgba(118,144,171,0.5)';
    gctx.lineWidth = 1;
    gctx.beginPath();
    gctx.moveTo(0, yFor(0)); gctx.lineTo(w, yFor(0));
    gctx.stroke();

    // +-50 dashed guides
    gctx.setLineDash([4, 4]);
    gctx.strokeStyle = 'rgba(118,144,171,0.25)';
    [50, -50].forEach(function(v){
      gctx.beginPath();
      gctx.moveTo(0, yFor(v)); gctx.lineTo(w, yFor(v));
      gctx.stroke();
    });
    gctx.setLineDash([]);

    function drawLine(hist, color){
      gctx.strokeStyle = color;
      gctx.lineWidth = 2;
      gctx.beginPath();
      for (var i = 0; i < hist.length; i++){
        var x = (i / (HIST_LEN - 1)) * w;
        var y = yFor(hist[i]);
        if (i === 0) gctx.moveTo(x, y); else gctx.lineTo(x, y);
      }
      gctx.stroke();
    }
    drawLine(throttleHist, COL_THROTTLE);
    drawLine(steerHist, COL_STEER);
  }

  function tick(){
    sendState();

    steerHist.push(steerPercent);
    if (steerHist.length > HIST_LEN) steerHist.shift();
    throttleHist.push(throttleSigned);
    if (throttleHist.length > HIST_LEN) throttleHist.shift();

    drawGraph();
  }
  setInterval(tick, Math.round(1000 / SEND_HZ));

  // ---------------- start overlay ----------------
  startBtn.addEventListener('click', function(){
    overlay.style.display = 'none';
    relayout();
  });

  relayout();
  // Layout can settle a moment after load (toolbar, fonts); re-fit once more.
  setTimeout(relayout, 250);

  // ---------------- safety on page hide ----------------
  window.addEventListener('beforeunload', function(){
    if (wsReady){ try{ ws.send(JSON.stringify({s:0,t:0})); }catch(e){} }
  });
})();
</script>
</body>
</html>
)rawliteral";
