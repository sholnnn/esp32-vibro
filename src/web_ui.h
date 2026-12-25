#pragma once

#include <pgmspace.h>

const char kWebUiHtml[] PROGMEM = R"WEBUI(<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>VibroAnalyzer ESP32</title>
<style>
:root{
  --bg:#0b111a; --card:#131c29; --card2:#192434; --border:#243247;
  --text:#e6edf7; --muted:#8ea0b8; --accent:#38bdf8;
  --zone-a:#22c55e; --zone-b:#eab308; --zone-c:#f97316; --zone-d:#ef4444;
}
*{box-sizing:border-box;margin:0;padding:0}
body{
  font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;
  background:var(--bg); color:var(--text); line-height:1.4; padding:14px;
}
.wrap{max-width:1180px;margin:0 auto;display:flex;flex-direction:column;gap:14px}
header{
  display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;
  gap:12px;background:var(--card);border:1px solid var(--border);
  border-radius:12px;padding:12px 16px;
}
.title-row{display:flex;flex-wrap:wrap;align-items:center;gap:10px}
.title-box h1{font-size:1.15rem;font-weight:700;letter-spacing:.2px}
.sub{font-size:.82rem;color:var(--muted);display:flex;gap:10px;align-items:center;flex-wrap:wrap;margin-top:2px}
.dot{width:9px;height:9px;border-radius:50%;background:#64748b;display:inline-block}
.dot.ok{background:var(--zone-a);box-shadow:0 0 8px var(--zone-a)}
.dot.err{background:var(--zone-d);box-shadow:0 0 8px var(--zone-d)}
.dot.rec{background:#ef4444;box-shadow:0 0 8px #ef4444;animation:pulse 1s infinite}
@keyframes pulse{0%,100%{opacity:1}50%{opacity:.35}}
.clip-badge{
  display:none;background:#ef4444;color:#ffffff;font-size:.78rem;font-weight:800;
  letter-spacing:.6px;padding:4px 10px;border-radius:999px;
  box-shadow:0 0 14px rgba(239,68,68,.85);animation:clipFlash .7s infinite;
  white-space:nowrap;
}
.clip-badge.active{display:inline-flex;align-items:center;gap:5px}
@keyframes clipFlash{0%,100%{opacity:1;box-shadow:0 0 16px rgba(239,68,68,.95)}50%{opacity:.6;box-shadow:0 0 4px rgba(239,68,68,.4)}}
.controls{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
.tabs{
  position:sticky;top:8px;z-index:20;
  display:flex;gap:8px;flex-wrap:wrap;background:var(--card);
  border:1px solid var(--border);border-radius:12px;padding:6px;
  box-shadow:0 6px 20px rgba(0,0,0,.45);
}
.tab-btn{
  border:0;background:transparent;color:var(--muted);padding:8px 16px;
  border-radius:8px;font-size:.9rem;font-weight:700;cursor:pointer;transition:.15s;
}
.tab-btn:hover{color:var(--text);background:rgba(255,255,255,.04)}
.tab-btn.active{background:var(--accent);color:#06121e}
.tab-panel{display:none;flex-direction:column;gap:14px}
.tab-panel.active{display:flex}
.seg{
  display:inline-flex;background:var(--bg);border:1px solid var(--border);
  border-radius:8px;padding:3px;gap:2px;flex-wrap:wrap;
}
.seg button{
  border:0;background:transparent;color:var(--muted);padding:6px 10px;
  border-radius:6px;font-size:.83rem;font-weight:600;cursor:pointer;transition:.15s;
}
.seg button:hover{color:var(--text)}
.seg button.active{background:var(--accent);color:#06121e}
.btn{
  border:1px solid var(--border);background:var(--card2);color:var(--text);
  padding:7px 13px;border-radius:8px;font-size:.84rem;font-weight:600;
  cursor:pointer;transition:.15s;
}
.btn:hover{border-color:var(--accent);color:var(--accent)}
.btn.primary{background:#0ea5e9;border-color:#0ea5e9;color:#041320}
.btn.primary:hover{background:#38bdf8;color:#041320}
.btn.success{background:#16a34a;border-color:#16a34a;color:#04130a}
.btn.success:hover{background:#22c55e;color:#04130a}
.btn.warn{background:#ca8a04;border-color:#ca8a04;color:#080804}
.btn.warn:hover{background:#eab308;color:#080804}
.btn.danger{background:#dc2626;border-color:#dc2626;color:#ffffff}
.btn.danger:hover{background:#ef4444;color:#ffffff}
.btn:disabled{opacity:.45;cursor:not-allowed}
.num-in{
  background:var(--bg);color:var(--text);border:1px solid var(--border);
  border-radius:8px;padding:6px 10px;font-size:.85rem;width:82px;font-weight:600;
}
.cards{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:14px}
@media(max-width:860px){.cards{grid-template-columns:1fr}}
.card{
  background:var(--card);border:1px solid var(--border);border-radius:12px;
  padding:16px;display:flex;flex-direction:column;gap:8px;position:relative;overflow:hidden;
}
.card.clip-alert{border-color:#ef4444;box-shadow:0 0 18px rgba(239,68,68,.35)}
.card-label{font-size:.82rem;color:var(--muted);text-transform:uppercase;letter-spacing:.6px;font-weight:600;display:flex;justify-content:space-between;align-items:center;gap:6px}
.kpi{font-size:2.1rem;font-weight:800;letter-spacing:-.5px;line-height:1.1}
.kpi small{font-size:1rem;font-weight:600;color:var(--muted);margin-left:4px}
.kpi-sub{font-size:.95rem;color:#cbd5e1;font-weight:600}
.meta{font-size:.8rem;color:var(--muted);margin-top:auto;padding-top:4px;border-top:1px solid rgba(255,255,255,.06)}
.badge{
  padding:3px 9px;border-radius:999px;font-size:.75rem;font-weight:700;color:#081018;white-space:nowrap;
}
.iso-bar{display:grid;grid-template-columns:repeat(4,1fr);gap:4px;margin-top:4px}
.iso-seg{
  font-size:.7rem;text-align:center;padding:3px 2px;border-radius:4px;
  background:var(--bg);color:var(--muted);border:1px solid var(--border);opacity:.55;
}
.iso-seg.active{opacity:1;color:#081018;font-weight:700;border-color:transparent}
.chart-card{
  background:var(--card);border:1px solid var(--border);border-radius:12px;padding:14px 16px;
}
.chart-head{
  display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:10px;margin-bottom:10px;
}
.chart-title{font-size:.95rem;font-weight:700}
.chart-tools{display:flex;flex-wrap:wrap;gap:8px;align-items:center;font-size:.82rem;color:var(--muted)}
.chart-tools label{display:inline-flex;align-items:center;gap:5px;cursor:pointer;color:var(--text)}
.canvas-wrap{position:relative;width:100%;height:340px}
canvas{width:100%;height:100%;display:block;border-radius:8px;background:#0a0f17;cursor:crosshair}
.tooltip{
  position:absolute;pointer-events:none;display:none;background:rgba(15,23,42,.95);
  border:1px solid var(--accent);border-radius:8px;padding:7px 10px;font-size:.78rem;
  color:var(--text);white-space:nowrap;box-shadow:0 6px 20px rgba(0,0,0,.45);z-index:5;
}
.peaks-list{
  display:grid;grid-template-columns:repeat(5,minmax(0,1fr));gap:8px;margin-top:10px;
}
@media(max-width:860px){.peaks-list{grid-template-columns:repeat(2,minmax(0,1fr))}}
.peak-item{
  background:var(--bg);border:1px solid var(--border);border-radius:8px;padding:8px 10px;font-size:.8rem;
}
.peak-item b{color:var(--accent);display:block;font-size:.92rem}
.peak-item span{color:var(--muted)}
.res-grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:10px;margin-top:10px}
@media(max-width:860px){.res-grid{grid-template-columns:1fr}}
.res-item{
  background:var(--bg);border:1px solid var(--border);border-radius:8px;padding:10px 12px;
  display:flex;flex-direction:column;gap:2px;font-size:.82rem;
}
.res-item b{font-size:1.05rem;color:#facc15}
.res-item .skip{color:#38bdf8;font-weight:600}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div class="title-box">
      <div class="title-row">
        <h1>Виброанализатор ESP32 + ADXL345</h1>
        <span id="clipBadge" class="clip-badge">CLIP / ПЕРЕГРУЗКА (&plusmn;4g)</span>
      </div>
      <div class="sub">
        <span><i id="connDot" class="dot"></i> <span id="connText">Подключение...</span></span>
        <span id="frameMeta">Кадр: — | Ось: — | FIFO_OVR: —</span>
      </div>
    </div>
    <div class="controls">
      <div class="seg" id="axisSeg" aria-label="Выбор оси">
        <button data-axis="A" class="active">Авто</button>
        <button data-axis="X">X</button>
        <button data-axis="Y">Y</button>
        <button data-axis="Z">Z</button>
      </div>
      <button class="btn primary" id="csvBtn">Сохранить спектр (CSV)</button>
    </div>
  </header>

  <nav class="tabs" aria-label="Режимы работы">
    <button class="tab-btn active" data-tab="fftTab">Спектр БПФ (Реальное время)</button>
    <button class="tab-btn" data-tab="resTab">Поиск резонансов (Разгон / Остановка)</button>
  </nav>

  <!-- TAB 1: REAL-TIME FFT -->
  <div id="fftTab" class="tab-panel active">
    <section class="cards">
      <div class="card" id="accCard">
        <div class="card-label">
          <span>СКЗ виброускорения (&plusmn;4g FULL_RES)</span>
          <span id="axisBadge" style="color:var(--accent)">Ось —</span>
        </div>
        <div class="kpi"><span id="rmsAccG">0.0000</span><small>g</small></div>
        <div class="kpi-sub"><span id="rmsAccMs2">0.000</span> м/с²</div>
        <div class="meta" id="axesRmsMeta">3D RMS: — g | X: — Y: — Z: — (ФВЧ 10 Гц)</div>
      </div>

      <div class="card" id="velCard">
        <div class="card-label">
          <span id="velCardTitle">СКЗ виброскорости (10–1000 Гц)</span>
          <span class="badge" id="isoBadge">Зона —</span>
        </div>
        <div class="kpi"><span id="rmsVel">0.000</span><small>мм/с</small></div>
        <div class="iso-bar">
          <div class="iso-seg" id="isoA" style="--c:var(--zone-a)">A &lt;1.8</div>
          <div class="iso-seg" id="isoB" style="--c:var(--zone-b)">B 1.8–4.5</div>
          <div class="iso-seg" id="isoC" style="--c:var(--zone-c)">C 4.5–11.2</div>
          <div class="iso-seg" id="isoD" style="--c:var(--zone-d)">D &ge;11.2</div>
        </div>
        <div class="meta" id="isoDesc">Оценка по ISO 10816 (10–1000 Гц, мм/с RMS)</div>
      </div>

      <div class="card">
        <div class="card-label">
          <span>Доминирующая частота</span>
          <span id="rangeBadge" style="color:var(--muted)">0–1600 Гц</span>
        </div>
        <div class="kpi"><span id="domFreq">0.00</span><small>Гц</small></div>
        <div class="kpi-sub"><span id="domRpm">0</span> об/мин</div>
        <div class="meta" id="domAmpMeta">Пик: — g (— мм/с)</div>
      </div>
    </section>

    <section class="chart-card">
      <div class="chart-head">
        <div class="chart-title" id="chartTitle">Спектр БПФ (0–1600 Гц, пики/мм/с от 10 Гц, БПФ 4096 · Блэкман-Харрис · шаг 0.78 Гц · &plusmn;4g)</div>
        <div class="chart-tools">
          <div class="seg" id="rangeSeg" aria-label="Диапазон частот">
            <button data-range="200">0–200 Гц</button>
            <button data-range="400">0–400 Гц</button>
            <button data-range="800">0–800 Гц</button>
            <button data-range="1600" class="active">0–1600 Гц</button>
          </div>
          <div class="seg" id="avgSeg" aria-label="Усреднение спектра">
            <button data-avg="1" class="active">1x</button>
            <button data-avg="2">2x</button>
            <button data-avg="4">4x</button>
          </div>
          <div class="seg" id="unitSeg">
            <button data-unit="g" class="active">Ускорение (g)</button>
            <button data-unit="mms">Скорость (мм/с)</button>
          </div>
          <label><input type="checkbox" id="peakHoldChk"> Peak Hold</label>
          <button class="btn" id="resetPeakBtn">Сброс пиков</button>
        </div>
      </div>
      <div class="canvas-wrap">
        <canvas id="fftCanvas"></canvas>
        <div class="tooltip" id="tooltip"></div>
      </div>
      <div class="peaks-list" id="peaksList"></div>
    </section>
  </div>

  <!-- TAB 2: RESONANCE SEARCH (RUN-UP / COAST-DOWN) -->
  <div id="resTab" class="tab-panel">
    <section class="chart-card">
      <div class="chart-head">
        <div>
          <div class="chart-title">Поиск резонансов (Разгон / Остановка · оборотная частота 1&times;)</div>
          <div class="sub" style="margin-top:4px">
            <span><i id="recDot" class="dot"></i> <span id="recStatus">Ожидание</span></span>
            <span id="recLive1x">Текущая 1&times;: — Гц (— об/мин) | Пик: — мм/с (— g)</span>
          </div>
        </div>
        <div class="chart-tools">
          <button class="btn" id="backToMainBtn">&larr; Основной режим</button>
          <button class="btn success" id="recStartBtn">Старт</button>
          <button class="btn warn" id="recPauseBtn" disabled>Пауза</button>
          <button class="btn danger" id="recStopBtn" disabled>Стоп</button>
          <button class="btn" id="recResetBtn">Сброс</button>
          <button class="btn primary" id="recCsvBtn">Экспорт CSV</button>
        </div>
      </div>
      <div class="chart-tools" style="padding-top:6px;border-top:1px solid rgba(255,255,255,.06)">
        <span>Макс. частота 1&times;:</span>
        <div class="seg" id="max1xSeg">
          <button data-fmax="100" class="active">10–100 Гц</button>
          <button data-fmax="150">10–150 Гц</button>
          <button data-fmax="200">10–200 Гц</button>
        </div>
        <label>Своя (Гц): <input type="number" id="max1xInput" class="num-in" min="25" max="400" step="5" value="100"></label>
        <div class="seg" id="resUnitSeg">
          <button data-runit="mms" class="active">Скорость (мм/с)</button>
          <button data-runit="g">Ускорение (g)</button>
        </div>
      </div>
    </section>

    <section class="chart-card">
      <div class="chart-head">
        <div class="chart-title" id="resChartTitle">Резонансная кривая: Амплитуда от оборотной частоты 1&times; (10–100 Гц)</div>
        <div class="chart-tools">
          <span id="resStatsMeta">Частот замерено: 0 | Кадров в тесте: 0</span>
        </div>
      </div>
      <div class="canvas-wrap">
        <canvas id="resCanvas"></canvas>
        <div class="tooltip" id="resTooltip"></div>
      </div>
      <div class="res-grid" id="topResGrid"></div>
    </section>
  </div>
</div>

<script>
(function(){
  const G_MS2 = 9.80665;
  const TWO_PI = Math.PI * 2;
  const POLL_MS = 250;
  const RES_STEP_HZ = 0.5;

  let lastData = null;
  let lastPolledFrameId = 0;
  let activeTab = 'fftTab';
  let chartUnit = 'g';
  let viewMaxFreq = 1600;
  let rangeLockUntil = 0;
  let peakHold = false;
  let peakArray = null;
  let hoverIdx = -1;

  // Resonance search state
  let recState = 'idle'; // 'idle' | 'recording' | 'paused' | 'stopped'
  let max1xFreq = 100;
  let resUnit = 'mms';
  let resTotalFrames = 0;
  let lastRecordedFrameId = -1;
  let lastLive1x = null; // {f, g, v}
  // Map of rounded 0.5 Hz bucket -> {maxG, maxV, count}
  let resBuckets = new Map();
  let resHoverFreq = -1;
  let resPinnedFreq = -1;
  let resDragging = false;
  let topResonances = [];

  const canvas = document.getElementById('fftCanvas');
  const ctx = canvas.getContext('2d');
  const tooltip = document.getElementById('tooltip');

  const resCanvas = document.getElementById('resCanvas');
  const resCtx = resCanvas.getContext('2d');
  const resTooltip = document.getElementById('resTooltip');

  function getDf(){
    return (lastData && lastData.df) ? lastData.df : (3200 / 4096);
  }

  function getIsoInfo(v){
    if(v < 1.8) return {id:'A', label:'Зона A · Норма', color:'#22c55e', desc:'Хорошее состояние (ISO 10816: < 1.8 мм/с)'};
    if(v < 4.5) return {id:'B', label:'Зона B · Допустимо', color:'#eab308', desc:'Удовлетворительно для длительной работы (1.8–4.5 мм/с)'};
    if(v < 11.2) return {id:'C', label:'Зона C · Внимание', color:'#f97316', desc:'Повышенная вибрация, требуется контроль (4.5–11.2 мм/с)'};
    return {id:'D', label:'Зона D · Опасно', color:'#ef4444', desc:'Недопустимый уровень вибрации (>= 11.2 мм/с)'};
  }

  function binToUnitValue(ampG, k, unit, df){
    if(unit === 'g') return ampG;
    const f = k * (df || getDf());
    if(f < 10.0) return 0;
    return (ampG * G_MS2 * 1000.0) / (TWO_PI * f);
  }

  function updateCards(d){
    if(Date.now() >= rangeLockUntil){
      viewMaxFreq = d.maxFreq || 1600;
    }

    const isClip = Boolean(d.clip);
    document.getElementById('clipBadge').classList.toggle('active', isClip);
    document.getElementById('accCard').classList.toggle('clip-alert', isClip);

    const curFs = d.fs || 3200;
    const curVelMax = d.velMaxHz || (curFs === 800 ? 400 : 1000);
    const curFftDf = d.fftDf || (curFs / 4096);
    const fmtG = v => v.toFixed(v > 0 && v < 0.01 ? 5 : 4);

    document.getElementById('connDot').className = 'dot ok';
    document.getElementById('connDot').style.background = '';
    document.getElementById('connText').textContent =
      'Онлайн (' + (d.fsReal ? d.fsReal.toFixed(1) : curFs) + ' Гц · 80 мс)';
    document.getElementById('frameMeta').textContent =
      'Кадр #' + d.frame + ' | Ось: ' + d.activeAxis +
      (d.selectedAxis === 'A' ? ' (Авто)' : ' (Ручн.)') +
      ' | Усредн: ' + (d.avg || 1) + 'x' +
      (typeof d.peakRaw === 'number' ? (' | PeakRaw: ' + d.peakRaw) : '') +
      ' | FIFO_OVR: ' + d.ovr;

    document.getElementById('axisBadge').textContent = 'Ось ' + d.activeAxis;
    document.getElementById('rmsAccG').textContent = d.rmsAccG.toFixed(4);
    document.getElementById('rmsAccMs2').textContent = d.rmsAccMs2.toFixed(3);
    document.getElementById('axesRmsMeta').textContent =
      '3D RMS: ' + d.rms3dG.toFixed(4) + ' g | X: ' + d.rmsX.toFixed(4) +
      ' Y: ' + d.rmsY.toFixed(4) + ' Z: ' + d.rmsZ.toFixed(4);

    document.getElementById('velCardTitle').textContent = 'СКЗ виброскорости (10–' + curVelMax + ' Гц)';
    const velEl = document.getElementById('rmsVel');
    velEl.textContent = d.rmsVel.toFixed(3);
    const iso = getIsoInfo(d.rmsVel);
    velEl.style.color = iso.color;
    const badge = document.getElementById('isoBadge');
    badge.textContent = iso.label;
    badge.style.background = iso.color;
    document.getElementById('isoDesc').textContent =
      iso.desc + (curFs === 800 ? ' [Hi-Sens 800 Гц: полоса до 400 Гц]' : '');
    document.getElementById('velCard').style.borderColor = iso.color;

    ['A','B','C','D'].forEach(z => {
      const el = document.getElementById('iso' + z);
      const active = z === iso.id;
      el.classList.toggle('active', active);
      el.style.background = active ? iso.color : 'var(--bg)';
    });

    document.getElementById('rangeBadge').textContent = '0–' + viewMaxFreq + ' Гц';
    document.getElementById('chartTitle').textContent =
      'Спектр БПФ (0–' + viewMaxFreq + ' Гц, пики/мм/с от 10 Гц, БПФ 4096 · Блэкман-Харрис · шаг ' +
      curFftDf.toFixed(3) + ' Гц' + (curFs === 800 ? ' · Hi-Sens 800 Гц' : ' · 3200 Гц') + ' · \u00B14g)';
    document.getElementById('domFreq').textContent = d.domFreq.toFixed(2);
    document.getElementById('domRpm').textContent = Math.round(d.domFreq * 60);
    document.getElementById('domAmpMeta').textContent =
      'Пик: ' + fmtG(d.domAmpG) + ' g (' + d.domAmpVel.toFixed(2) + ' мм/с)';

    document.querySelectorAll('#axisSeg button').forEach(btn => {
      btn.classList.toggle('active', btn.dataset.axis === d.selectedAxis);
    });
    document.querySelectorAll('#rangeSeg button').forEach(btn => {
      btn.classList.toggle('active', Number(btn.dataset.range) === viewMaxFreq);
    });
    document.querySelectorAll('#avgSeg button').forEach(btn => {
      btn.classList.toggle('active', Number(btn.dataset.avg) === (d.avg || 1));
    });

    const peaksList = document.getElementById('peaksList');
    peaksList.innerHTML = '';
    (d.peaks || []).forEach((p, idx) => {
      const div = document.createElement('div');
      div.className = 'peak-item';
      div.innerHTML =
        '<span>#' + (idx + 1) + ' (' + Math.round(p.f * 60) + ' об/мин)</span>' +
        '<b>' + p.f.toFixed(2) + ' Гц</b>' +
        '<span>' + fmtG(p.g) + ' g · ' + p.v.toFixed(2) + ' мм/с</span>';
      peaksList.appendChild(div);
    });
  }

  function getXStep(maxFreq, plotWidth){
    if(maxFreq === 200) return 25;
    const narrow = plotWidth < 430;
    if(maxFreq <= 120) return narrow ? 20 : 10;
    if(maxFreq <= 250) return narrow ? 50 : 25;
    if(maxFreq <= 400) return narrow ? 100 : 50;
    if(maxFreq <= 800) return narrow ? 200 : 100;
    return narrow ? 400 : 200;
  }

  function setupHiDpiCanvas(cvs, context){
    const rect = cvs.getBoundingClientRect();
    const dpr = window.devicePixelRatio || 1;
    const w = Math.max(280, Math.floor(rect.width));
    const h = Math.max(180, Math.floor(rect.height));
    if(cvs.width !== w * dpr || cvs.height !== h * dpr){
      cvs.width = w * dpr;
      cvs.height = h * dpr;
    }
    context.setTransform(dpr, 0, 0, dpr, 0, 0);
    context.clearRect(0, 0, w, h);
    return {w, h};
  }

  function drawChart(){
    if(activeTab !== 'fftTab') return;
    const {w, h} = setupHiDpiCanvas(canvas, ctx);

    const padL = 54, padR = 28, padT = 22, padB = 34;
    const pw = w - padL - padR;
    const ph = h - padT - padB;

    ctx.fillStyle = '#0a0f17';
    ctx.fillRect(0, 0, w, h);

    const df = getDf();
    const spec = lastData ? lastData.spec : null;
    const nBins = spec ? spec.length : 257;
    const maxVisibleBin = Math.min(nBins - 1, Math.floor(viewMaxFreq / df));

    if(spec && peakHold){
      if(!peakArray || peakArray.length !== nBins){
        peakArray = spec.slice();
      } else {
        for(let i = 0; i < nBins; i++){
          if(spec[i] > peakArray[i]) peakArray[i] = spec[i];
        }
      }
    }

    let maxVal = chartUnit === 'g' ? 0.002 : 0.10;
    if(spec){
      for(let k = 1; k <= maxVisibleBin; k++){
        const val = binToUnitValue(spec[k], k, chartUnit, df);
        if(val > maxVal) maxVal = val;
        if(peakHold && peakArray){
          const pv = binToUnitValue(peakArray[k], k, chartUnit, df);
          if(pv > maxVal) maxVal = pv;
        }
      }
    }
    maxVal *= 1.15;

    ctx.strokeStyle = '#1e293b';
    ctx.lineWidth = 1;
    ctx.font = (pw < 380 ? '10px' : '11px') + ' system-ui, sans-serif';
    ctx.fillStyle = '#8ea0b8';

    for(let i = 0; i <= 5; i++){
      const y = padT + ph - (ph * i / 5);
      ctx.beginPath(); ctx.moveTo(padL, y); ctx.lineTo(padL + pw, y); ctx.stroke();
      const yVal = maxVal * i / 5;
      ctx.textAlign = 'right';
      ctx.fillText(
        chartUnit === 'g' ? yVal.toFixed(maxVal < 0.02 ? 4 : 3) : yVal.toFixed(maxVal < 1.0 ? 2 : 1),
        padL - 6,
        y + 4
      );
    }

    const xStep = getXStep(viewMaxFreq, pw);
    for(let f = 0; f <= viewMaxFreq; f += xStep){
      const x = padL + (f / viewMaxFreq) * pw;
      ctx.beginPath(); ctx.moveTo(x, padT); ctx.lineTo(x, padT + ph); ctx.stroke();
      if(f === viewMaxFreq){
        ctx.textAlign = 'right';
        ctx.fillText(String(f), padL + pw + 4, padT + ph + 20);
      } else {
        ctx.textAlign = f === 0 ? 'left' : 'center';
        ctx.fillText(String(f), x, padT + ph + 20);
      }
    }
    ctx.textAlign = 'left';
    ctx.fillText('Гц', padL + pw + 7, padT + ph + 20);

    if(!spec) return;

    if(peakHold && peakArray){
      ctx.strokeStyle = 'rgba(249,115,22,0.75)';
      ctx.lineWidth = 1.3;
      ctx.beginPath();
      for(let k = 1; k <= maxVisibleBin; k++){
        const f = k * df;
        const x = padL + (f / viewMaxFreq) * pw;
        const y = padT + ph - Math.min(1, binToUnitValue(peakArray[k], k, chartUnit, df) / maxVal) * ph;
        if(k === 1) ctx.moveTo(x, y); else ctx.lineTo(x, y);
      }
      ctx.stroke();
    }

    ctx.beginPath();
    ctx.moveTo(padL, padT + ph);
    for(let k = 1; k <= maxVisibleBin; k++){
      const f = k * df;
      const x = padL + (f / viewMaxFreq) * pw;
      const y = padT + ph - Math.min(1, binToUnitValue(spec[k], k, chartUnit, df) / maxVal) * ph;
      ctx.lineTo(x, y);
    }
    ctx.lineTo(padL + (maxVisibleBin * df / viewMaxFreq) * pw, padT + ph);
    ctx.closePath();
    const grad = ctx.createLinearGradient(0, padT, 0, padT + ph);
    grad.addColorStop(0, 'rgba(56,189,248,0.38)');
    grad.addColorStop(1, 'rgba(56,189,248,0.02)');
    ctx.fillStyle = grad;
    ctx.fill();

    ctx.strokeStyle = '#38bdf8';
    ctx.lineWidth = 1.8;
    ctx.beginPath();
    for(let k = 1; k <= maxVisibleBin; k++){
      const f = k * df;
      const x = padL + (f / viewMaxFreq) * pw;
      const y = padT + ph - Math.min(1, binToUnitValue(spec[k], k, chartUnit, df) / maxVal) * ph;
      if(k === 1) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.stroke();

    const peaks = (lastData.peaks || []).slice(0, 3);
    peaks.forEach((p, idx) => {
      if(p.f > viewMaxFreq) return;
      const x = padL + (p.f / viewMaxFreq) * pw;
      const val = chartUnit === 'g' ? p.g : p.v;
      const y = padT + ph - Math.min(1, val / maxVal) * ph;
      ctx.fillStyle = idx === 0 ? '#facc15' : '#38bdf8';
      ctx.beginPath(); ctx.arc(x, y, 3.5, 0, TWO_PI); ctx.fill();
      ctx.font = 'bold 11px system-ui, sans-serif';
      ctx.textAlign = x > padL + pw - 60 ? 'right' : 'left';
      ctx.fillText(p.f.toFixed(1) + ' Гц', x + (x > padL + pw - 60 ? -6 : 6), Math.max(padT + 12, y - 6));
    });

    if(hoverIdx >= 1 && hoverIdx <= maxVisibleBin){
      const f = hoverIdx * df;
      const x = padL + (f / viewMaxFreq) * pw;
      const val = binToUnitValue(spec[hoverIdx], hoverIdx, chartUnit, df);
      const y = padT + ph - Math.min(1, val / maxVal) * ph;
      ctx.strokeStyle = 'rgba(255,255,255,0.45)';
      ctx.setLineDash([4,4]);
      ctx.beginPath(); ctx.moveTo(x, padT); ctx.lineTo(x, padT + ph); ctx.stroke();
      ctx.setLineDash([]);
      ctx.fillStyle = '#ffffff';
      ctx.beginPath(); ctx.arc(x, y, 4, 0, TWO_PI); ctx.fill();
    }
  }

  function updateHover(clientX){
    if(!lastData || !lastData.spec) return;
    const rect = canvas.getBoundingClientRect();
    const padL = 54, padR = 28;
    const pw = rect.width - padL - padR;
    const relX = clientX - rect.left - padL;
    if(relX < 0 || relX > pw){
      hoverIdx = -1;
      tooltip.style.display = 'none';
      drawChart();
      return;
    }
    const df = getDf();
    const maxVisibleBin = Math.min(lastData.spec.length - 1, Math.floor(viewMaxFreq / df));
    const freq = (relX / pw) * viewMaxFreq;
    const k = Math.max(1, Math.min(maxVisibleBin, Math.round(freq / df)));
    hoverIdx = k;
    const f = k * df;
    const ampG = lastData.spec[k];
    const ampMs2 = ampG * G_MS2;
    const velMmS = f >= 10.0 ? (ampMs2 * 1000.0) / (TWO_PI * f) : 0;

    tooltip.innerHTML =
      '<b>' + f.toFixed(2) + ' Гц</b> (' + Math.round(f * 60) + ' об/мин)<br>' +
      ampG.toFixed(ampG > 0 && ampG < 0.01 ? 5 : 4) + ' g · ' + ampMs2.toFixed(3) + ' м/с²<br>' +
      velMmS.toFixed(2) + ' мм/с';
    tooltip.style.display = 'block';
    const tx = Math.min(rect.width - 175, Math.max(8, clientX - rect.left + 12));
    tooltip.style.left = tx + 'px';
    tooltip.style.top = '14px';
    drawChart();
  }

  // ---- TAB 2: RESONANCE SEARCH (RUN-UP / COAST-DOWN) ----
  function findFundamental1x(d, maxFreq){
    if(!d) return null;

    // 1. Prefer high-resolution (0.78 Hz interpolated on ESP32) peaks within [10 .. maxFreq]
    if(Array.isArray(d.peaks) && d.peaks.length > 0){
      let bestPeak = null;
      for(const p of d.peaks){
        if(p && p.f >= 10.0 && p.f <= maxFreq && p.g > 0){
          if(!bestPeak || p.g > bestPeak.g){
            bestPeak = p;
          }
        }
      }
      if(bestPeak){
        const ampMs2 = bestPeak.g * G_MS2;
        const velMmS = (typeof bestPeak.v === 'number' && bestPeak.v > 0)
          ? bestPeak.v
          : (ampMs2 * 1000.0) / (TWO_PI * bestPeak.f);
        return {f: bestPeak.f, g: bestPeak.g, v: velMmS};
      }
    }

    // 2. Fallback: scan spectrum bins using dynamic df + parabolic interpolation
    const spec = d.spec;
    if(!spec || spec.length < 4) return null;
    const df = d.df || getDf();
    const minBin = Math.max(1, Math.ceil(10.0 / df));
    const maxBin = Math.min(spec.length - 2, Math.floor(maxFreq / df));
    let bestK = -1;
    let bestAmp = -1;

    for(let k = minBin; k <= maxBin; k++){
      if(spec[k] >= spec[k - 1] && spec[k] >= spec[k + 1] && spec[k] > bestAmp){
        bestAmp = spec[k];
        bestK = k;
      }
    }
    if(bestK < 0){
      for(let k = minBin; k <= maxBin; k++){
        if(spec[k] > bestAmp){
          bestAmp = spec[k];
          bestK = k;
        }
      }
    }
    if(bestK < 0 || bestAmp <= 0) return null;

    let delta = 0;
    if(bestK > 0 && bestK < spec.length - 1){
      const left = spec[bestK - 1], center = spec[bestK], right = spec[bestK + 1];
      const denom = left - 2.0 * center + right;
      if(Math.abs(denom) > 1e-12){
        delta = Math.max(-0.5, Math.min(0.5, 0.5 * (left - right) / denom));
      }
    }
    const freq = Math.max(10.0, Math.min(maxFreq, (bestK + delta) * df));
    const ampMs2 = bestAmp * G_MS2;
    const velMmS = (ampMs2 * 1000.0) / (TWO_PI * freq);
    return {f: freq, g: bestAmp, v: velMmS};
  }

  function computeTop3Resonances(){
    const pts = Array.from(resBuckets.entries())
      .map(([bucketFreq, b]) => ({
        f: bucketFreq,
        g: b.maxG,
        v: b.maxV,
        val: resUnit === 'g' ? b.maxG : b.maxV,
        count: b.count
      }))
      .sort((a, b) => a.f - b.f);

    if(pts.length === 0){
      topResonances = [];
      return;
    }

    let globalMin = pts[0].val;
    let globalMax = pts[0].val;
    for(let i = 1; i < pts.length; i++){
      if(pts[i].val < globalMin) globalMin = pts[i].val;
      if(pts[i].val > globalMax) globalMax = pts[i].val;
    }
    const globalSpan = globalMax - globalMin;
    const minProm = Math.max(globalSpan * 0.05, resUnit === 'g' ? 0.003 : 0.15);

    // Detect true local peaks within +/-2.5 Hz and score by topographic prominence
    const candidates = [];
    for(let i = 1; i < pts.length - 1; i++){
      const curVal = pts[i].val;
      const curF = pts[i].f;
      let isPeak = (curVal >= pts[i - 1].val) && (curVal >= pts[i + 1].val);
      let hasLowerNeighbor = (pts[i - 1].val < curVal) || (pts[i + 1].val < curVal);
      if(!isPeak) continue;

      for(let j = 0; j < pts.length; j++){
        if(j === i) continue;
        if(Math.abs(pts[j].f - curF) <= 2.5){
          if(pts[j].val > curVal){
            isPeak = false;
            break;
          }
          if(pts[j].val === curVal && j < i){
            isPeak = false;
            break;
          }
          if(pts[j].val < curVal){
            hasLowerNeighbor = true;
          }
        }
      }
      if(!isPeak || !hasLowerNeighbor) continue;

      let leftMin = curVal;
      for(let k = i - 1; k >= 0; k--){
        if(pts[k].val > curVal) break;
        if(pts[k].val < leftMin) leftMin = pts[k].val;
      }
      let rightMin = curVal;
      for(let k = i + 1; k < pts.length; k++){
        if(pts[k].val > curVal) break;
        if(pts[k].val < rightMin) rightMin = pts[k].val;
      }
      const col = Math.max(leftMin, rightMin);
      const prom = curVal - col;
      if(prom >= minProm){
        candidates.push({...pts[i], prom});
      }
    }

    // Sort by prominence descending (tie-break by amplitude), keeping >= 5 Hz separation
    candidates.sort((a, b) => (b.prom - a.prom) || (b.val - a.val));
    const selected = [];
    for(const cand of candidates){
      if(selected.every(s => Math.abs(s.f - cand.f) >= 5.0)){
        selected.push(cand);
        if(selected.length === 3) break;
      }
    }

    // Fallback for monotonic partial sweeps with no local peaks yet
    if(selected.length === 0){
      let best = pts[0];
      for(let i = 1; i < pts.length; i++){
        if(pts[i].val > best.val) best = pts[i];
      }
      selected.push({...best, prom: 0});
    }

    topResonances = selected;
  }

  function updateResonanceUI(){
    const dot = document.getElementById('recDot');
    const st = document.getElementById('recStatus');
    const startBtn = document.getElementById('recStartBtn');
    const pauseBtn = document.getElementById('recPauseBtn');
    const stopBtn = document.getElementById('recStopBtn');

    if(recState === 'recording'){
      dot.className = 'dot rec';
      st.textContent = 'Идёт запись';
      startBtn.disabled = true;
      pauseBtn.disabled = false;
      stopBtn.disabled = false;
    } else if(recState === 'paused'){
      dot.className = 'dot';
      dot.style.background = '#eab308';
      st.textContent = 'Пауза';
      startBtn.disabled = false;
      pauseBtn.disabled = true;
      stopBtn.disabled = false;
    } else if(recState === 'stopped'){
      dot.className = 'dot';
      dot.style.background = '#38bdf8';
      st.textContent = 'Стоп · режим анализа (клик по графику)';
      startBtn.disabled = false;
      pauseBtn.disabled = true;
      stopBtn.disabled = true;
    } else {
      dot.className = 'dot';
      dot.style.background = '#64748b';
      st.textContent = 'Ожидание';
      startBtn.disabled = false;
      pauseBtn.disabled = true;
      stopBtn.disabled = true;
    }

    if(recState !== 'stopped' && lastLive1x){
      document.getElementById('recLive1x').textContent =
        'Текущая 1\u00D7: ' + lastLive1x.f.toFixed(1) + ' Гц (' + Math.round(lastLive1x.f * 60) + ' об/мин) | ' +
        'Пик: ' + lastLive1x.v.toFixed(2) + ' мм/с (' + lastLive1x.g.toFixed(4) + ' g)';
    }

    document.getElementById('resChartTitle').textContent =
      'Резонансная кривая: Амплитуда от оборотной частоты 1\u00D7 (10–' + max1xFreq + ' Гц · шаг 0.5 Гц)';
    document.getElementById('resStatsMeta').textContent =
      'Частот замерено: ' + resBuckets.size + ' | Кадров в тесте: ' + resTotalFrames;

    const grid = document.getElementById('topResGrid');
    grid.innerHTML = '';
    if(topResonances.length === 0){
      grid.innerHTML = '<div class="res-item"><span>Топ-3 резонансных частот</span><b>Нажмите «Старт»</b><span>Плавно вращайте потенциометр разгона/остановки</span></div>';
      return;
    }
    topResonances.forEach((r, idx) => {
      const fLow = Math.max(10, Math.round(r.f - 3));
      const fHigh = Math.round(r.f + 3);
      const div = document.createElement('div');
      div.className = 'res-item';
      div.innerHTML =
        '<span>Резонанс #' + (idx + 1) + ' (Skip Frequency ПЧ)</span>' +
        '<b>' + r.f.toFixed(1) + ' Гц · ' + Math.round(r.f * 60) + ' об/мин</b>' +
        '<span>Макс: ' + r.v.toFixed(2) + ' мм/с (' + r.g.toFixed(4) + ' g) · замеров: ' + r.count + '</span>' +
        '<span class="skip">Зона пропуска ПЧ: ' + fLow + '–' + fHigh + ' Гц</span>';
      grid.appendChild(div);
    });
  }

  function processResonanceFrame(d){
    if(!d || !d.spec) return;
    if(d.frame < lastRecordedFrameId){
      lastRecordedFrameId = 0;
    }
    if(d.frame === lastRecordedFrameId) return;

    if(recState === 'stopped'){
      lastRecordedFrameId = d.frame;
      return;
    }

    const hasBatch = Array.isArray(d.r1x) && d.r1x.length > 0;
    if(hasBatch){
      for(const item of d.r1x){
        if(!Array.isArray(item) || item.length < 4) continue;
        const fid = item[0], f = item[1], g = item[2], v = item[3];
        if(f >= 10.0 && g > 0){
          lastLive1x = {f, g, v};
        }
        if(recState === 'recording' && fid > lastRecordedFrameId){
          resTotalFrames++;
          if(f >= 10.0 && f <= max1xFreq && g > 0){
            const bucketKey = Math.round(f / RES_STEP_HZ) * RES_STEP_HZ;
            const existing = resBuckets.get(bucketKey);
            if(!existing){
              resBuckets.set(bucketKey, {maxG: g, maxV: v, count: 1});
            } else {
              if(g > existing.maxG) existing.maxG = g;
              if(v > existing.maxV) existing.maxV = v;
              existing.count += 1;
            }
          }
        }
      }
      if(recState === 'recording'){
        computeTop3Resonances();
      }
      lastRecordedFrameId = d.frame;
    } else {
      lastRecordedFrameId = d.frame;
      const peak1x = findFundamental1x(d, max1xFreq);
      if(peak1x){
        lastLive1x = peak1x;
      }
      if(recState === 'recording'){
        resTotalFrames++;
        if(peak1x){
          const bucketKey = Math.round(peak1x.f / RES_STEP_HZ) * RES_STEP_HZ;
          const existing = resBuckets.get(bucketKey);
          if(!existing){
            resBuckets.set(bucketKey, {maxG: peak1x.g, maxV: peak1x.v, count: 1});
          } else {
            if(peak1x.g > existing.maxG) existing.maxG = peak1x.g;
            if(peak1x.v > existing.maxV) existing.maxV = peak1x.v;
            existing.count += 1;
          }
          computeTop3Resonances();
        }
      }
    }

    if(activeTab === 'resTab'){
      updateResonanceUI();
      drawResonanceChart();
    }
  }

  function drawResonanceChart(){
    if(activeTab !== 'resTab') return;
    const {w, h} = setupHiDpiCanvas(resCanvas, resCtx);

    const padL = 54, padR = 24, padT = 22, padB = 34;
    const pw = w - padL - padR;
    const ph = h - padT - padB;
    const minF = 10;
    const maxF = max1xFreq;
    const spanF = Math.max(10, maxF - minF);

    resCtx.fillStyle = '#0a0f17';
    resCtx.fillRect(0, 0, w, h);

    const pts = Array.from(resBuckets.entries())
      .filter(([f]) => f >= minF && f <= maxF)
      .map(([f, b]) => ({f, g: b.maxG, v: b.maxV, val: resUnit === 'g' ? b.maxG : b.maxV, count: b.count}))
      .sort((a, b) => a.f - b.f);

    let maxVal = resUnit === 'g' ? 0.02 : 2.0;
    pts.forEach(p => { if(p.val > maxVal) maxVal = p.val; });
    if(recState !== 'stopped' && lastLive1x && lastLive1x.f <= maxF){
      const lv = resUnit === 'g' ? lastLive1x.g : lastLive1x.v;
      if(lv > maxVal) maxVal = lv;
    }
    maxVal *= 1.15;

    resCtx.strokeStyle = '#1e293b';
    resCtx.lineWidth = 1;
    resCtx.font = '11px system-ui, sans-serif';
    resCtx.fillStyle = '#8ea0b8';

    for(let i = 0; i <= 5; i++){
      const y = padT + ph - (ph * i / 5);
      resCtx.beginPath(); resCtx.moveTo(padL, y); resCtx.lineTo(padL + pw, y); resCtx.stroke();
      const yVal = maxVal * i / 5;
      resCtx.textAlign = 'right';
      resCtx.fillText(resUnit === 'g' ? yVal.toFixed(3) : yVal.toFixed(1), padL - 6, y + 4);
    }

    const xStep = getXStep(maxF, pw);
    for(let f = minF; f <= maxF; f += xStep){
      const x = padL + ((f - minF) / spanF) * pw;
      resCtx.beginPath(); resCtx.moveTo(x, padT); resCtx.lineTo(x, padT + ph); resCtx.stroke();
      if(f + xStep > maxF && f !== maxF){
        resCtx.textAlign = 'center';
        resCtx.fillText(String(f), x, padT + ph + 20);
      } else if(f === maxF){
        resCtx.textAlign = 'right';
        resCtx.fillText(f + ' Гц', padL + pw, padT + ph + 20);
      } else {
        resCtx.textAlign = f === minF ? 'left' : 'center';
        resCtx.fillText(String(f), x, padT + ph + 20);
      }
    }
    if(maxF % xStep !== 0){
      resCtx.textAlign = 'right';
      resCtx.fillText(maxF + ' Гц', padL + pw, padT + ph + 20);
    }

    if(pts.length > 0){
      resCtx.beginPath();
      resCtx.moveTo(padL + ((pts[0].f - minF) / spanF) * pw, padT + ph);
      pts.forEach(p => {
        const x = padL + ((p.f - minF) / spanF) * pw;
        const y = padT + ph - Math.min(1, p.val / maxVal) * ph;
        resCtx.lineTo(x, y);
      });
      resCtx.lineTo(padL + ((pts[pts.length - 1].f - minF) / spanF) * pw, padT + ph);
      resCtx.closePath();
      const grad = resCtx.createLinearGradient(0, padT, 0, padT + ph);
      grad.addColorStop(0, 'rgba(34,197,94,0.38)');
      grad.addColorStop(1, 'rgba(34,197,94,0.03)');
      resCtx.fillStyle = grad;
      resCtx.fill();

      resCtx.strokeStyle = '#22c55e';
      resCtx.lineWidth = 2.0;
      resCtx.beginPath();
      pts.forEach((p, idx) => {
        const x = padL + ((p.f - minF) / spanF) * pw;
        const y = padT + ph - Math.min(1, p.val / maxVal) * ph;
        if(idx === 0) resCtx.moveTo(x, y); else resCtx.lineTo(x, y);
      });
      resCtx.stroke();

      resCtx.fillStyle = '#4ade80';
      pts.forEach(p => {
        const x = padL + ((p.f - minF) / spanF) * pw;
        const y = padT + ph - Math.min(1, p.val / maxVal) * ph;
        resCtx.beginPath(); resCtx.arc(x, y, 2.5, 0, TWO_PI); resCtx.fill();
      });
    }

    // Top-3 Resonance markers
    topResonances.forEach((r, idx) => {
      if(r.f < minF || r.f > maxF) return;
      const x = padL + ((r.f - minF) / spanF) * pw;
      const y = padT + ph - Math.min(1, r.val / maxVal) * ph;
      resCtx.fillStyle = '#facc15';
      resCtx.beginPath(); resCtx.arc(x, y, 5, 0, TWO_PI); resCtx.fill();
      resCtx.font = 'bold 11px system-ui, sans-serif';
      resCtx.textAlign = x > padL + pw - 70 ? 'right' : 'left';
      resCtx.fillText('R' + (idx + 1) + ': ' + r.f.toFixed(1) + ' Гц', x + (x > padL + pw - 70 ? -7 : 7), Math.max(padT + 12, y - 7));
    });

    // Live 1x cursor marker (hidden in 'stopped' analysis mode)
    if(recState !== 'stopped' && lastLive1x && lastLive1x.f >= minF && lastLive1x.f <= maxF){
      const lx = padL + ((lastLive1x.f - minF) / spanF) * pw;
      const lv = resUnit === 'g' ? lastLive1x.g : lastLive1x.v;
      const ly = padT + ph - Math.min(1, lv / maxVal) * ph;
      resCtx.strokeStyle = 'rgba(56,189,248,0.65)';
      resCtx.setLineDash([3,3]);
      resCtx.beginPath(); resCtx.moveTo(lx, padT); resCtx.lineTo(lx, padT + ph); resCtx.stroke();
      resCtx.setLineDash([]);
      resCtx.fillStyle = '#38bdf8';
      resCtx.beginPath(); resCtx.arc(lx, ly, 4, 0, TWO_PI); resCtx.fill();
    }

    if(recState !== 'stopped' && resHoverFreq >= minF && resHoverFreq <= maxF){
      const hx = padL + ((resHoverFreq - minF) / spanF) * pw;
      resCtx.strokeStyle = 'rgba(255,255,255,0.4)';
      resCtx.setLineDash([4,4]);
      resCtx.beginPath(); resCtx.moveTo(hx, padT); resCtx.lineTo(hx, padT + ph); resCtx.stroke();
      resCtx.setLineDash([]);
    }

    // Single user-placed vertical dashed analysis line in 'stopped' mode
    if(recState === 'stopped' && resPinnedFreq >= minF && resPinnedFreq <= maxF){
      const px = padL + ((resPinnedFreq - minF) / spanF) * pw;
      resCtx.strokeStyle = '#f8fafc';
      resCtx.lineWidth = 1.4;
      resCtx.setLineDash([5,4]);
      resCtx.beginPath(); resCtx.moveTo(px, padT); resCtx.lineTo(px, padT + ph); resCtx.stroke();
      resCtx.setLineDash([]);
      const b = resBuckets.get(resPinnedFreq);
      if(b){
        const pv = resUnit === 'g' ? b.maxG : b.maxV;
        const py = padT + ph - Math.min(1, pv / maxVal) * ph;
        resCtx.fillStyle = '#38bdf8';
        resCtx.strokeStyle = '#ffffff';
        resCtx.lineWidth = 1.5;
        resCtx.beginPath(); resCtx.arc(px, py, 4.5, 0, TWO_PI); resCtx.fill(); resCtx.stroke();
      }
    }
  }

  function renderResTooltipForFreq(f, rect){
    const padL = 54, padR = 24;
    const pw = rect.width - padL - padR;
    const minF = 10, maxF = max1xFreq;
    const spanF = Math.max(10, maxF - minF);
    const b = resBuckets.get(f);
    if(b){
      resTooltip.innerHTML =
        '<b>' + f.toFixed(1) + ' Гц</b> (' + Math.round(f * 60) + ' об/мин)<br>' +
        'Макс: ' + b.maxV.toFixed(2) + ' мм/с · ' + b.maxG.toFixed(4) + ' g<br>' +
        'Замеров в точке: ' + b.count;
    } else {
      resTooltip.innerHTML = '<b>' + f.toFixed(1) + ' Гц</b> (' + Math.round(f * 60) + ' об/мин)<br>Нет замеров';
    }
    resTooltip.style.display = 'block';
    const px = padL + ((f - minF) / spanF) * pw;
    resTooltip.style.left = Math.min(rect.width - 175, Math.max(8, px + 12)) + 'px';
    resTooltip.style.top = '14px';
  }

  function setPinnedAnalysisLine(clientX){
    const rect = resCanvas.getBoundingClientRect();
    const padL = 54, padR = 24;
    const pw = rect.width - padL - padR;
    const relX = clientX - rect.left - padL;
    if(relX < 0 || relX > pw) return;
    const minF = 10, maxF = max1xFreq;
    const f = Math.max(minF, Math.min(maxF, Math.round((minF + (relX / pw) * (maxF - minF)) / RES_STEP_HZ) * RES_STEP_HZ));
    resPinnedFreq = f;
    renderResTooltipForFreq(f, rect);
    drawResonanceChart();
  }

  function refreshPinnedTooltip(){
    if(recState !== 'stopped') return;
    if(resPinnedFreq < 10 || resPinnedFreq > max1xFreq){
      resTooltip.style.display = 'none';
      return;
    }
    const rect = resCanvas.getBoundingClientRect();
    renderResTooltipForFreq(resPinnedFreq, rect);
  }

  function updateResHover(clientX){
    const rect = resCanvas.getBoundingClientRect();
    const padL = 54, padR = 24;
    const pw = rect.width - padL - padR;
    const relX = clientX - rect.left - padL;
    if(relX < 0 || relX > pw){
      resHoverFreq = -1;
      resTooltip.style.display = 'none';
      drawResonanceChart();
      return;
    }
    const minF = 10, maxF = max1xFreq;
    const f = Math.max(minF, Math.min(maxF, Math.round((minF + (relX / pw) * (maxF - minF)) / RES_STEP_HZ) * RES_STEP_HZ));
    resHoverFreq = f;
    const b = resBuckets.get(f);
    if(b){
      resTooltip.innerHTML =
        '<b>' + f.toFixed(1) + ' Гц</b> (' + Math.round(f * 60) + ' об/мин)<br>' +
        'Макс: ' + b.maxV.toFixed(2) + ' мм/с · ' + b.maxG.toFixed(4) + ' g<br>' +
        'Замеров в точке: ' + b.count;
    } else {
      resTooltip.innerHTML = '<b>' + f.toFixed(1) + ' Гц</b> (' + Math.round(f * 60) + ' об/мин)<br>Нет замеров';
    }
    resTooltip.style.display = 'block';
    resTooltip.style.left = Math.min(rect.width - 175, Math.max(8, clientX - rect.left + 12)) + 'px';
    resTooltip.style.top = '14px';
    drawResonanceChart();
  }

  // ---- EVENT HANDLERS ----
  function switchTab(tabId){
    activeTab = tabId;
    document.querySelectorAll('.tab-btn').forEach(b => b.classList.toggle('active', b.dataset.tab === activeTab));
    document.querySelectorAll('.tab-panel').forEach(p => p.classList.toggle('active', p.id === activeTab));
    postWithTimeout('/api/mode?mode=' + (activeTab === 'resTab' ? 'res' : 'fft'));
    if(activeTab === 'fftTab'){
      drawChart();
    } else {
      updateResonanceUI();
      drawResonanceChart();
    }
  }

  document.querySelectorAll('.tab-btn').forEach(btn => {
    btn.addEventListener('click', () => switchTab(btn.dataset.tab));
  });
  document.getElementById('backToMainBtn').addEventListener('click', () => {
    switchTab('fftTab');
    window.scrollTo({top: 0, behavior: 'smooth'});
  });

  canvas.addEventListener('mousemove', e => updateHover(e.clientX));
  canvas.addEventListener('touchmove', e => {
    if(e.touches.length) updateHover(e.touches[0].clientX);
  }, {passive:true});
  canvas.addEventListener('mouseleave', () => {
    hoverIdx = -1; tooltip.style.display = 'none'; drawChart();
  });

  resCanvas.addEventListener('mousedown', e => {
    if(recState === 'stopped'){
      resDragging = true;
      setPinnedAnalysisLine(e.clientX);
    }
  });
  window.addEventListener('mouseup', () => { resDragging = false; });
  resCanvas.addEventListener('mousemove', e => {
    if(recState === 'stopped'){
      if(resDragging && (e.buttons & 1)){
        setPinnedAnalysisLine(e.clientX);
      }
      return;
    }
    updateResHover(e.clientX);
  });
  resCanvas.addEventListener('touchstart', e => {
    if(recState === 'stopped' && e.touches.length){
      setPinnedAnalysisLine(e.touches[0].clientX);
    }
  }, {passive:true});
  resCanvas.addEventListener('touchmove', e => {
    if(!e.touches.length) return;
    if(recState === 'stopped'){
      setPinnedAnalysisLine(e.touches[0].clientX);
    } else {
      updateResHover(e.touches[0].clientX);
    }
  }, {passive:true});
  resCanvas.addEventListener('mouseleave', () => {
    if(recState === 'stopped') return;
    resHoverFreq = -1; resTooltip.style.display = 'none'; drawResonanceChart();
  });

  async function postWithTimeout(url){
    const controller = new AbortController();
    const timerId = setTimeout(() => controller.abort(), 1000);
    try {
      await fetch(url, {method:'POST', signal: controller.signal});
    } catch(e){
    } finally {
      clearTimeout(timerId);
    }
  }

  document.querySelectorAll('#axisSeg button').forEach(btn => {
    btn.addEventListener('click', () => {
      peakArray = null;
      postWithTimeout('/api/axis?axis=' + encodeURIComponent(btn.dataset.axis));
    });
  });

  document.querySelectorAll('#rangeSeg button').forEach(btn => {
    btn.addEventListener('click', () => {
      const r = Number(btn.dataset.range);
      viewMaxFreq = r;
      rangeLockUntil = Date.now() + 900;
      peakArray = null;
      document.querySelectorAll('#rangeSeg button').forEach(b => b.classList.toggle('active', b === btn));
      drawChart();
      postWithTimeout('/api/range?max=' + r);
    });
  });

  document.querySelectorAll('#avgSeg button').forEach(btn => {
    btn.addEventListener('click', () => {
      const n = Number(btn.dataset.avg);
      document.querySelectorAll('#avgSeg button').forEach(b => b.classList.toggle('active', b === btn));
      postWithTimeout('/api/avg?n=' + n);
    });
  });

  document.querySelectorAll('#unitSeg button').forEach(btn => {
    btn.addEventListener('click', () => {
      chartUnit = btn.dataset.unit;
      document.querySelectorAll('#unitSeg button').forEach(b => b.classList.toggle('active', b === btn));
      drawChart();
    });
  });

  document.getElementById('peakHoldChk').addEventListener('change', e => {
    peakHold = e.target.checked;
    if(!peakHold) peakArray = null;
    drawChart();
  });

  document.getElementById('resetPeakBtn').addEventListener('click', () => {
    peakArray = null;
    drawChart();
  });

  // Resonance test controls
  document.getElementById('recStartBtn').addEventListener('click', () => {
    recState = 'recording';
    resPinnedFreq = -1;
    resHoverFreq = -1;
    resTooltip.style.display = 'none';
    postWithTimeout('/api/mode?mode=res');
    postWithTimeout('/api/resmax?max=' + max1xFreq);
    updateResonanceUI();
    drawResonanceChart();
  });

  document.getElementById('recPauseBtn').addEventListener('click', () => {
    recState = 'paused';
    updateResonanceUI();
  });

  document.getElementById('recStopBtn').addEventListener('click', () => {
    recState = 'stopped';
    resHoverFreq = -1;
    resTooltip.style.display = 'none';
    updateResonanceUI();
    drawResonanceChart();
  });

  document.getElementById('recResetBtn').addEventListener('click', () => {
    recState = 'idle';
    resTotalFrames = 0;
    resBuckets.clear();
    topResonances = [];
    resPinnedFreq = -1;
    resHoverFreq = -1;
    resTooltip.style.display = 'none';
    updateResonanceUI();
    drawResonanceChart();
  });

  function setMax1x(val){
    max1xFreq = Math.max(25, Math.min(400, Number(val) || 100));
    document.getElementById('max1xInput').value = max1xFreq;
    document.querySelectorAll('#max1xSeg button').forEach(b => {
      b.classList.toggle('active', Number(b.dataset.fmax) === max1xFreq);
    });
    postWithTimeout('/api/resmax?max=' + max1xFreq);
    computeTop3Resonances();
    updateResonanceUI();
    drawResonanceChart();
    if(recState === 'stopped' && resPinnedFreq >= 10){
      refreshPinnedTooltip();
    }
  }

  document.querySelectorAll('#max1xSeg button').forEach(btn => {
    btn.addEventListener('click', () => setMax1x(btn.dataset.fmax));
  });
  document.getElementById('max1xInput').addEventListener('change', e => setMax1x(e.target.value));

  document.querySelectorAll('#resUnitSeg button').forEach(btn => {
    btn.addEventListener('click', () => {
      resUnit = btn.dataset.runit;
      document.querySelectorAll('#resUnitSeg button').forEach(b => b.classList.toggle('active', b === btn));
      computeTop3Resonances();
      updateResonanceUI();
      drawResonanceChart();
      if(recState === 'stopped' && resPinnedFreq >= 10){
        refreshPinnedTooltip();
      }
    });
  });

  document.getElementById('recCsvBtn').addEventListener('click', () => {
    const pts = Array.from(resBuckets.entries())
      .map(([f, b]) => ({f, ...b}))
      .sort((a, b) => a.f - b.f);
    if(pts.length === 0) return;

    const lines = [
      '# TestMode,RunUp_CoastDown_Resonance',
      '# Max1xFreq_Hz,' + max1xFreq,
      '# Step_Hz,0.5',
      '# Hop_ms,80',
      '# TotalFrames,' + resTotalFrames
    ];
    topResonances.forEach((r, idx) => {
      lines.push('# Resonance_' + (idx + 1) + '_Hz,' + r.f.toFixed(1) + ',RPM,' + Math.round(r.f * 60) + ',MaxVel_mms,' + r.v.toFixed(3));
    });
    lines.push('Freq_1x_Hz,RPM,Max_Amp_g,Max_Vel_mms,Samples_Count');
    pts.forEach(p => {
      lines.push(p.f.toFixed(1) + ',' + Math.round(p.f * 60) + ',' + p.maxG.toFixed(5) + ',' + p.maxV.toFixed(3) + ',' + p.count);
    });

    const blob = new Blob([lines.join('\n')], {type:'text/csv;charset=utf-8;'});
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'vibro_resonance_curve_' + resTotalFrames + 'frames.csv';
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    URL.revokeObjectURL(url);
  });

  document.getElementById('csvBtn').addEventListener('click', () => {
    if(!lastData || !lastData.spec) return;
    const df = getDf();
    const curFs = lastData.fs || 3200;
    const curFftDf = lastData.fftDf || (curFs / 4096);
    const lines = [
      '# Frame,' + lastData.frame,
      '# ActiveAxis,' + lastData.activeAxis,
      '# SampleRate_Hz,' + curFs,
      '# SampleRate_Real_Hz,' + (lastData.fsReal || curFs).toFixed(2),
      '# FFTSize,4096',
      '# FFT_BinStep_Hz,' + curFftDf.toFixed(5),
      '# Window,Blackman-Harris',
      '# Range_g,+-4g_FULL_RES',
      '# DisplayFreqStep_Hz,' + df.toFixed(5),
      '# HPF_Butterworth_2nd_Hz,10',
      '# SpectrumAvg,' + (lastData.avg || 1),
      '# DisplayRange_Hz,0-' + viewMaxFreq,
      '# Clip,' + (lastData.clip ? 'true' : 'false'),
      '# PeakRaw_LSB,' + (typeof lastData.peakRaw === 'number' ? lastData.peakRaw : 0),
      '# RMS_acc_g,' + lastData.rmsAccG.toFixed(5),
      '# RMS_vel_10_1000Hz_mms,' + lastData.rmsVel.toFixed(4),
      'Freq_Hz,Amp_g,Amp_ms2,Vel_peak_mms'
    ];
    for(let k = 0; k < lastData.spec.length; k++){
      const f = k * df;
      const g = lastData.spec[k];
      const ms2 = g * G_MS2;
      const v = f >= 10.0 ? (ms2 * 1000.0) / (TWO_PI * f) : 0.0;
      lines.push(f.toFixed(3) + ',' + g.toFixed(6) + ',' + ms2.toFixed(5) + ',' + v.toFixed(4));
    }
    const blob = new Blob([lines.join('\n')], {type:'text/csv;charset=utf-8;'});
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'vibro_spectrum_frame' + lastData.frame + '_' + lastData.activeAxis + '.csv';
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    URL.revokeObjectURL(url);
  });

  window.addEventListener('resize', () => {
    if(activeTab === 'fftTab'){
      drawChart();
    } else {
      drawResonanceChart();
    }
  });

  async function poll(){
    const controller = new AbortController();
    const timerId = setTimeout(() => controller.abort(), 1000);
    try {
      const url = '/api/data' + (lastPolledFrameId > 0 ? ('?since=' + lastPolledFrameId) : '');
      const res = await fetch(url, {cache:'no-store', signal: controller.signal});
      if(!res.ok) throw new Error('HTTP ' + res.status);
      const data = await res.json();
      if(data && data.warmingUp){
        const dot = document.getElementById('connDot');
        dot.className = 'dot';
        dot.style.background = '#eab308';
        document.getElementById('connText').textContent =
          'Прогрев ' + (data.fs || 800) + ' Гц (' + (data.warmupPct || 0) + '%)';
        if(Date.now() >= rangeLockUntil && data.maxFreq){
          viewMaxFreq = data.maxFreq;
        }
        document.querySelectorAll('#rangeSeg button').forEach(btn => {
          btn.classList.toggle('active', Number(btn.dataset.range) === viewMaxFreq);
        });
        if(data.selectedAxis){
          document.querySelectorAll('#axisSeg button').forEach(btn => {
            btn.classList.toggle('active', btn.dataset.axis === data.selectedAxis);
          });
        }
        if(data.avg){
          document.querySelectorAll('#avgSeg button').forEach(btn => {
            btn.classList.toggle('active', Number(btn.dataset.avg) === data.avg);
          });
        }
        return;
      }
      lastData = data;
      lastPolledFrameId = data.frame || 0;
      updateCards(data);
      drawChart();
      processResonanceFrame(data);
    } catch(err){
      const dot = document.getElementById('connDot');
      dot.className = 'dot err';
      dot.style.background = '';
      document.getElementById('connText').textContent =
        err && err.name === 'AbortError' ? 'Таймаут ответа (>1 с)' : 'Нет связи с датчиком';
    } finally {
      clearTimeout(timerId);
      setTimeout(poll, POLL_MS);
    }
  }

  drawChart();
  updateResonanceUI();
  poll();
})();
</script>
</body>
</html>
)WEBUI";
