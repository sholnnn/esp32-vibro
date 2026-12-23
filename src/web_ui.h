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
.title-box h1{font-size:1.15rem;font-weight:700;letter-spacing:.2px}
.sub{font-size:.82rem;color:var(--muted);display:flex;gap:10px;align-items:center;flex-wrap:wrap;margin-top:2px}
.dot{width:9px;height:9px;border-radius:50%;background:#64748b;display:inline-block}
.dot.ok{background:var(--zone-a);box-shadow:0 0 8px var(--zone-a)}
.dot.err{background:var(--zone-d);box-shadow:0 0 8px var(--zone-d)}
.dot.rec{background:#ef4444;box-shadow:0 0 8px #ef4444;animation:pulse 1s infinite}
@keyframes pulse{0%,100%{opacity:1}50%{opacity:.35}}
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
.canvas-wrap.wf{height:260px}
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
.wf-legend{display:flex;align-items:center;gap:8px;font-size:.78rem;color:var(--muted)}
.wf-grad{width:110px;height:10px;border-radius:4px;background:linear-gradient(90deg,#08111e,#0284c7,#22c55e,#eab308,#ef4444,#ffffff)}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div class="title-box">
      <h1>Виброанализатор ESP32 + ADXL345</h1>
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
      <div class="card">
        <div class="card-label">
          <span>СКЗ виброускорения</span>
          <span id="axisBadge" style="color:var(--accent)">Ось —</span>
        </div>
        <div class="kpi"><span id="rmsAccG">0.0000</span><small>g</small></div>
        <div class="kpi-sub"><span id="rmsAccMs2">0.000</span> м/с²</div>
        <div class="meta" id="axesRmsMeta">3D RMS: — g | X: — Y: — Z: — (ФВЧ 10 Гц)</div>
      </div>

      <div class="card" id="velCard">
        <div class="card-label">
          <span>СКЗ виброскорости (10–1000 Гц)</span>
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
          <span id="rangeBadge" style="color:var(--muted)">10–1600 Гц</span>
        </div>
        <div class="kpi"><span id="domFreq">0.00</span><small>Гц</small></div>
        <div class="kpi-sub"><span id="domRpm">0</span> об/мин</div>
        <div class="meta" id="domAmpMeta">Пик: — g (— мм/с)</div>
      </div>
    </section>

    <section class="chart-card">
      <div class="chart-head">
        <div class="chart-title" id="chartTitle">Спектр БПФ (10–1600 Гц, Баттерворт ФВЧ 10 Гц + Ханна, шаг 3.125 Гц)</div>
        <div class="chart-tools">
          <div class="seg" id="rangeSeg" aria-label="Диапазон частот">
            <button data-range="400">10–400 Гц</button>
            <button data-range="800">10–800 Гц</button>
            <button data-range="1600" class="active">10–1600 Гц</button>
          </div>
          <div class="seg" id="avgSeg" aria-label="Усреднение спектра">
            <button data-avg="1" class="active">Без усредн.</button>
            <button data-avg="4">4 кадра</button>
            <button data-avg="8">8 кадров</button>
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
          <div class="chart-title">Управление тестом разгона / остановки (1&times; по потенциометру)</div>
          <div class="sub" style="margin-top:4px">
            <span><i id="recDot" class="dot"></i> <span id="recStatus">Ожидание</span></span>
            <span id="recLive1x">Текущая 1&times;: — Гц (— об/мин) | Пик: — мм/с (— g)</span>
          </div>
        </div>
        <div class="chart-tools">
          <button class="btn" id="backToMainBtn">&larr; Основной режим</button>
          <button class="btn success" id="recStartBtn">Старт записи</button>
          <button class="btn warn" id="recPauseBtn" disabled>Пауза</button>
          <button class="btn" id="recResetBtn">Сброс</button>
          <button class="btn primary" id="recCsvBtn">Экспорт в CSV</button>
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
        <div class="chart-title" id="resChartTitle">Резонансная кривая: Макс. амплитуда от оборотной частоты 1&times; (10–100 Гц)</div>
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

    <section class="chart-card">
      <div class="chart-head">
        <div class="chart-title" id="wfTitle">Спектрограмма-водопад (до 300 кадров · контроль 1&times;, 2&times;, 3&times;)</div>
        <div class="wf-legend">
          <span>Мин</span>
          <div class="wf-grad"></div>
          <span id="wfMaxLabel">Макс</span>
        </div>
      </div>
      <div class="canvas-wrap wf">
        <canvas id="wfCanvas"></canvas>
        <div class="tooltip" id="wfTooltip"></div>
      </div>
    </section>
  </div>
</div>

<script>
(function(){
  const FS = 3200;
  const DF = FS / 1024; // 3.125 Hz
  const G_MS2 = 9.80665;
  const TWO_PI = Math.PI * 2;
  const POLL_MS = 350;
  const WF_MAX_FRAMES = 300;
  const RES_STEP_HZ = 1.0;

  let lastData = null;
  let activeTab = 'fftTab';
  let chartUnit = 'g';
  let viewMaxFreq = 1600;
  let rangeLockUntil = 0;
  let peakHold = false;
  let peakArray = null;
  let hoverIdx = -1;

  // Resonance search & Waterfall state
  let recState = 'idle'; // 'idle' | 'recording' | 'paused'
  let max1xFreq = 100;
  let resUnit = 'mms';
  let resTotalFrames = 0;
  let lastRecordedFrameId = -1;
  let lastLive1x = null; // {f, g, v}
  // Map of rounded 1 Hz bucket -> {fSum, maxG, maxV, count}
  let resBuckets = new Map();
  let resHoverFreq = -1;
  let topResonances = [];
  let waterfallRows = []; // newest at index 0, up to 300 rows of {frame, specSlice, peak1x}
  let wfHover = null; // {row, bin}

  const canvas = document.getElementById('fftCanvas');
  const ctx = canvas.getContext('2d');
  const tooltip = document.getElementById('tooltip');

  const resCanvas = document.getElementById('resCanvas');
  const resCtx = resCanvas.getContext('2d');
  const resTooltip = document.getElementById('resTooltip');

  const wfCanvas = document.getElementById('wfCanvas');
  const wfCtx = wfCanvas.getContext('2d');
  const wfTooltip = document.getElementById('wfTooltip');

  function getIsoInfo(v){
    if(v < 1.8) return {id:'A', label:'Зона A · Норма', color:'#22c55e', desc:'Хорошее состояние (ISO 10816: < 1.8 мм/с)'};
    if(v < 4.5) return {id:'B', label:'Зона B · Допустимо', color:'#eab308', desc:'Удовлетворительно для длительной работы (1.8–4.5 мм/с)'};
    if(v < 11.2) return {id:'C', label:'Зона C · Внимание', color:'#f97316', desc:'Повышенная вибрация, требуется контроль (4.5–11.2 мм/с)'};
    return {id:'D', label:'Зона D · Опасно', color:'#ef4444', desc:'Недопустимый уровень вибрации (>= 11.2 мм/с)'};
  }

  function binToUnitValue(ampG, k, unit){
    if(unit === 'g') return ampG;
    const f = k * DF;
    if(f < 10.0) return 0;
    return (ampG * G_MS2 * 1000.0) / (TWO_PI * f);
  }

  function updateCards(d){
    if(Date.now() >= rangeLockUntil){
      viewMaxFreq = d.maxFreq || 1600;
    }

    document.getElementById('connDot').className = 'dot ok';
    document.getElementById('connText').textContent = 'Онлайн (320 мс)';
    document.getElementById('frameMeta').textContent =
      'Кадр #' + d.frame + ' | Ось: ' + d.activeAxis +
      (d.selectedAxis === 'A' ? ' (Авто)' : ' (Ручн.)') +
      ' | Усредн: ' + (d.avg === 1 ? 'нет' : d.avg + 'x') +
      ' | FIFO_OVR: ' + d.ovr;

    document.getElementById('axisBadge').textContent = 'Ось ' + d.activeAxis;
    document.getElementById('rmsAccG').textContent = d.rmsAccG.toFixed(4);
    document.getElementById('rmsAccMs2').textContent = d.rmsAccMs2.toFixed(3);
    document.getElementById('axesRmsMeta').textContent =
      '3D RMS: ' + d.rms3dG.toFixed(4) + ' g | X: ' + d.rmsX.toFixed(4) +
      ' Y: ' + d.rmsY.toFixed(4) + ' Z: ' + d.rmsZ.toFixed(4);

    const velEl = document.getElementById('rmsVel');
    velEl.textContent = d.rmsVel.toFixed(3);
    const iso = getIsoInfo(d.rmsVel);
    velEl.style.color = iso.color;
    const badge = document.getElementById('isoBadge');
    badge.textContent = iso.label;
    badge.style.background = iso.color;
    document.getElementById('isoDesc').textContent = iso.desc;
    document.getElementById('velCard').style.borderColor = iso.color;

    ['A','B','C','D'].forEach(z => {
      const el = document.getElementById('iso' + z);
      const active = z === iso.id;
      el.classList.toggle('active', active);
      el.style.background = active ? iso.color : 'var(--bg)';
    });

    document.getElementById('rangeBadge').textContent = '10–' + viewMaxFreq + ' Гц';
    document.getElementById('chartTitle').textContent =
      'Спектр БПФ (10–' + viewMaxFreq + ' Гц, Баттерворт ФВЧ 10 Гц + Ханна, шаг 3.125 Гц)';
    document.getElementById('domFreq').textContent = d.domFreq.toFixed(2);
    document.getElementById('domRpm').textContent = Math.round(d.domFreq * 60);
    document.getElementById('domAmpMeta').textContent =
      'Пик: ' + d.domAmpG.toFixed(4) + ' g (' + d.domAmpVel.toFixed(2) + ' мм/с)';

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
        '<span>' + p.g.toFixed(4) + ' g · ' + p.v.toFixed(2) + ' мм/с</span>';
      peaksList.appendChild(div);
    });
  }

  function getXStep(maxFreq, plotWidth){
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

    const padL = 54, padR = 24, padT = 22, padB = 34;
    const pw = w - padL - padR;
    const ph = h - padT - padB;

    ctx.fillStyle = '#0a0f17';
    ctx.fillRect(0, 0, w, h);

    const spec = lastData ? lastData.spec : null;
    const nBins = spec ? spec.length : 512;
    const maxVisibleBin = Math.min(nBins - 1, Math.floor(viewMaxFreq / DF));

    if(spec && peakHold){
      if(!peakArray || peakArray.length !== nBins){
        peakArray = spec.slice();
      } else {
        for(let i = 0; i < nBins; i++){
          if(spec[i] > peakArray[i]) peakArray[i] = spec[i];
        }
      }
    }

    let maxVal = chartUnit === 'g' ? 0.02 : 1.0;
    if(spec){
      for(let k = 1; k <= maxVisibleBin; k++){
        const val = binToUnitValue(spec[k], k, chartUnit);
        if(val > maxVal) maxVal = val;
        if(peakHold && peakArray){
          const pv = binToUnitValue(peakArray[k], k, chartUnit);
          if(pv > maxVal) maxVal = pv;
        }
      }
    }
    maxVal *= 1.15;

    ctx.strokeStyle = '#1e293b';
    ctx.lineWidth = 1;
    ctx.font = '11px system-ui, sans-serif';
    ctx.fillStyle = '#8ea0b8';

    for(let i = 0; i <= 5; i++){
      const y = padT + ph - (ph * i / 5);
      ctx.beginPath(); ctx.moveTo(padL, y); ctx.lineTo(padL + pw, y); ctx.stroke();
      const yVal = maxVal * i / 5;
      ctx.textAlign = 'right';
      ctx.fillText(chartUnit === 'g' ? yVal.toFixed(3) : yVal.toFixed(1), padL - 6, y + 4);
    }

    const xStep = getXStep(viewMaxFreq, pw);
    for(let f = 0; f <= viewMaxFreq; f += xStep){
      const x = padL + (f / viewMaxFreq) * pw;
      ctx.beginPath(); ctx.moveTo(x, padT); ctx.lineTo(x, padT + ph); ctx.stroke();
      if(f === viewMaxFreq){
        ctx.textAlign = 'right';
        ctx.fillText(f + ' Гц', padL + pw, padT + ph + 20);
      } else {
        ctx.textAlign = f === 0 ? 'left' : 'center';
        ctx.fillText(String(f), x, padT + ph + 20);
      }
    }

    if(!spec) return;

    if(peakHold && peakArray){
      ctx.strokeStyle = 'rgba(249,115,22,0.75)';
      ctx.lineWidth = 1.3;
      ctx.beginPath();
      for(let k = 1; k <= maxVisibleBin; k++){
        const f = k * DF;
        const x = padL + (f / viewMaxFreq) * pw;
        const y = padT + ph - Math.min(1, binToUnitValue(peakArray[k], k, chartUnit) / maxVal) * ph;
        if(k === 1) ctx.moveTo(x, y); else ctx.lineTo(x, y);
      }
      ctx.stroke();
    }

    ctx.beginPath();
    ctx.moveTo(padL, padT + ph);
    for(let k = 1; k <= maxVisibleBin; k++){
      const f = k * DF;
      const x = padL + (f / viewMaxFreq) * pw;
      const y = padT + ph - Math.min(1, binToUnitValue(spec[k], k, chartUnit) / maxVal) * ph;
      ctx.lineTo(x, y);
    }
    ctx.lineTo(padL + (maxVisibleBin * DF / viewMaxFreq) * pw, padT + ph);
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
      const f = k * DF;
      const x = padL + (f / viewMaxFreq) * pw;
      const y = padT + ph - Math.min(1, binToUnitValue(spec[k], k, chartUnit) / maxVal) * ph;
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
      const f = hoverIdx * DF;
      const x = padL + (f / viewMaxFreq) * pw;
      const val = binToUnitValue(spec[hoverIdx], hoverIdx, chartUnit);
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
    const padL = 54, padR = 24;
    const pw = rect.width - padL - padR;
    const relX = clientX - rect.left - padL;
    if(relX < 0 || relX > pw){
      hoverIdx = -1;
      tooltip.style.display = 'none';
      drawChart();
      return;
    }
    const maxVisibleBin = Math.min(lastData.spec.length - 1, Math.floor(viewMaxFreq / DF));
    const freq = (relX / pw) * viewMaxFreq;
    const k = Math.max(1, Math.min(maxVisibleBin, Math.round(freq / DF)));
    hoverIdx = k;
    const f = k * DF;
    const ampG = lastData.spec[k];
    const ampMs2 = ampG * G_MS2;
    const velMmS = f >= 10.0 ? (ampMs2 * 1000.0) / (TWO_PI * f) : 0;

    tooltip.innerHTML =
      '<b>' + f.toFixed(2) + ' Гц</b> (' + Math.round(f * 60) + ' об/мин)<br>' +
      ampG.toFixed(4) + ' g · ' + ampMs2.toFixed(3) + ' м/с²<br>' +
      velMmS.toFixed(2) + ' мм/с';
    tooltip.style.display = 'block';
    const tx = Math.min(rect.width - 175, Math.max(8, clientX - rect.left + 12));
    tooltip.style.left = tx + 'px';
    tooltip.style.top = '14px';
    drawChart();
  }

  // ---- TAB 2: RESONANCE SEARCH (RUN-UP / COAST-DOWN) + WATERFALL ----
  function findFundamental1x(spec, maxFreq){
    if(!spec || spec.length < 6) return null;
    const maxBin = Math.min(spec.length - 2, Math.floor(maxFreq / DF));
    let bestK = -1;
    let bestAmp = -1;

    // 1. Prefer local peaks >= 10 Hz within [10 .. maxFreq]
    for(let k = 3; k <= maxBin; k++){
      const fBin = k * DF;
      if(fBin < 10.0) continue;
      if(spec[k] >= spec[k - 1] && spec[k] >= spec[k + 1] && spec[k] > bestAmp){
        bestAmp = spec[k];
        bestK = k;
      }
    }
    // Fallback: raw maximum bin in [10 .. maxFreq]
    if(bestK < 0){
      for(let k = 4; k <= maxBin; k++){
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
    const freq = Math.max(10.0, Math.min(maxFreq, (bestK + delta) * DF));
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

    // Find local maxima or separated peaks (min separation 5 Hz for VFD Skip Frequency bands)
    const sorted = pts.slice().sort((a, b) => b.val - a.val);
    const selected = [];
    for(const cand of sorted){
      if(selected.every(s => Math.abs(s.f - cand.f) >= 5.0)){
        selected.push(cand);
        if(selected.length === 3) break;
      }
    }
    topResonances = selected;
  }

  function updateResonanceUI(){
    const dot = document.getElementById('recDot');
    const st = document.getElementById('recStatus');
    const startBtn = document.getElementById('recStartBtn');
    const pauseBtn = document.getElementById('recPauseBtn');

    if(recState === 'recording'){
      dot.className = 'dot rec';
      st.textContent = 'Идёт запись';
      startBtn.disabled = true;
      pauseBtn.disabled = false;
    } else if(recState === 'paused'){
      dot.className = 'dot';
      dot.style.background = '#eab308';
      st.textContent = 'Пауза';
      startBtn.disabled = false;
      pauseBtn.disabled = true;
    } else {
      dot.className = 'dot';
      dot.style.background = '#64748b';
      st.textContent = 'Ожидание';
      startBtn.disabled = false;
      pauseBtn.disabled = true;
    }

    if(lastLive1x){
      document.getElementById('recLive1x').textContent =
        'Текущая 1\u00D7: ' + lastLive1x.f.toFixed(1) + ' Гц (' + Math.round(lastLive1x.f * 60) + ' об/мин) | ' +
        'Пик: ' + lastLive1x.v.toFixed(2) + ' мм/с (' + lastLive1x.g.toFixed(4) + ' g)';
    }

    document.getElementById('resChartTitle').textContent =
      'Резонансная кривая: Макс. амплитуда от оборотной частоты 1\u00D7 (10–' + max1xFreq + ' Гц)';
    document.getElementById('resStatsMeta').textContent =
      'Частот замерено: ' + resBuckets.size + ' | Кадров в тесте: ' + resTotalFrames;

    const wfMaxFreq = getWaterfallMaxFreq();
    document.getElementById('wfTitle').textContent =
      'Спектрограмма-водопад (0–' + wfMaxFreq + ' Гц · ' + waterfallRows.length + '/' + WF_MAX_FRAMES + ' кадров · контроль 1\u00D7, 2\u00D7, 3\u00D7)';

    const grid = document.getElementById('topResGrid');
    grid.innerHTML = '';
    if(topResonances.length === 0){
      grid.innerHTML = '<div class="res-item"><span>Нет данных теста</span><b>Нажмите «Старт записи»</b><span>Плавно вращайте потенциометр разгона/остановки</span></div>';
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
    if(!d || !d.spec || d.frame === lastRecordedFrameId) return;
    lastRecordedFrameId = d.frame;

    const peak1x = findFundamental1x(d.spec, max1xFreq);
    if(peak1x){
      lastLive1x = peak1x;
    }

    if(recState !== 'recording') {
      if(activeTab === 'resTab') updateResonanceUI();
      return;
    }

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

    // Store frame in waterfall (up to 300 frames, newest first)
    waterfallRows.unshift({
      frame: d.frame,
      spec: d.spec.slice(),
      peak1x: peak1x
    });
    if(waterfallRows.length > WF_MAX_FRAMES){
      waterfallRows.pop();
    }

    if(activeTab === 'resTab'){
      updateResonanceUI();
      drawResonanceChart();
      drawWaterfall();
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
    if(lastLive1x && lastLive1x.f <= maxF){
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
      resCtx.fillText('R' + (idx + 1) + ': ' + r.f.toFixed(0) + ' Гц', x + (x > padL + pw - 70 ? -7 : 7), Math.max(padT + 12, y - 7));
    });

    // Live 1x cursor marker
    if(lastLive1x && lastLive1x.f >= minF && lastLive1x.f <= maxF){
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

    if(resHoverFreq >= minF && resHoverFreq <= maxF){
      const hx = padL + ((resHoverFreq - minF) / spanF) * pw;
      resCtx.strokeStyle = 'rgba(255,255,255,0.4)';
      resCtx.setLineDash([4,4]);
      resCtx.beginPath(); resCtx.moveTo(hx, padT); resCtx.lineTo(hx, padT + ph); resCtx.stroke();
      resCtx.setLineDash([]);
    }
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
    const f = Math.round(minF + (relX / pw) * (maxF - minF));
    resHoverFreq = f;
    const b = resBuckets.get(f);
    if(b){
      resTooltip.innerHTML =
        '<b>' + f + ' Гц</b> (' + (f * 60) + ' об/мин)<br>' +
        'Макс: ' + b.maxV.toFixed(2) + ' мм/с · ' + b.maxG.toFixed(4) + ' g<br>' +
        'Замеров в точке: ' + b.count;
    } else {
      resTooltip.innerHTML = '<b>' + f + ' Гц</b> (' + (f * 60) + ' об/мин)<br>Нет замеров';
    }
    resTooltip.style.display = 'block';
    resTooltip.style.left = Math.min(rect.width - 175, Math.max(8, clientX - rect.left + 12)) + 'px';
    resTooltip.style.top = '14px';
    drawResonanceChart();
  }

  function getWaterfallMaxFreq(){
    // Show up to 3.5x of max1xFreq (so 1x, 2x, 3x harmonics are clearly visible) within 400..1600 Hz
    const target = Math.ceil((max1xFreq * 3.5) / 100) * 100;
    const serverCap = lastData && lastData.spec ? Math.floor((lastData.spec.length - 1) * DF) : 1600;
    return Math.min(serverCap, Math.max(400, target));
  }

  function heatColor(t){
    const c = Math.max(0, Math.min(1, t));
    let r = 0, g = 0, b = 0;
    if(c < 0.25){
      const k = c / 0.25;
      r = Math.round(8 * (1 - k));
      g = Math.round(17 + k * 115);
      b = Math.round(30 + k * 169);
    } else if(c < 0.5){
      const k = (c - 0.25) / 0.25;
      r = Math.round(k * 34);
      g = Math.round(132 + k * 65);
      b = Math.round(199 - k * 105);
    } else if(c < 0.75){
      const k = (c - 0.5) / 0.25;
      r = Math.round(34 + k * 205);
      g = Math.round(197 - k * 40);
      b = Math.round(94 - k * 80);
    } else {
      const k = (c - 0.75) / 0.25;
      r = Math.round(239 + k * 16);
      g = Math.round(157 + k * 98);
      b = Math.round(14 + k * 241);
    }
    return 'rgb(' + r + ',' + g + ',' + b + ')';
  }

  function drawWaterfall(){
    if(activeTab !== 'resTab') return;
    const {w, h} = setupHiDpiCanvas(wfCanvas, wfCtx);

    const padL = 54, padR = 24, padT = 12, padB = 30;
    const pw = w - padL - padR;
    const ph = h - padT - padB;

    wfCtx.fillStyle = '#0a0f17';
    wfCtx.fillRect(0, 0, w, h);

    const wfMaxF = getWaterfallMaxFreq();
    const maxBin = Math.max(10, Math.floor(wfMaxF / DF));

    // Determine dynamic peak scale for heatmap
    let maxVal = resUnit === 'g' ? 0.02 : 2.0;
    for(let r = 0; r < waterfallRows.length; r++){
      const sp = waterfallRows[r].spec;
      const lim = Math.min(sp.length - 1, maxBin);
      for(let k = 3; k <= lim; k++){
        const v = binToUnitValue(sp[k], k, resUnit);
        if(v > maxVal) maxVal = v;
      }
    }
    document.getElementById('wfMaxLabel').textContent =
      resUnit === 'g' ? (maxVal.toFixed(3) + ' g') : (maxVal.toFixed(1) + ' мм/с');

    // Draw rows (row 0 = newest at top)
    if(waterfallRows.length > 0){
      const rowH = Math.max(1, ph / WF_MAX_FRAMES);
      for(let r = 0; r < waterfallRows.length; r++){
        const sp = waterfallRows[r].spec;
        const lim = Math.min(sp.length - 1, maxBin);
        const y = padT + (r / WF_MAX_FRAMES) * ph;
        for(let k = 1; k <= lim; k++){
          const f0 = (k - 0.5) * DF;
          const f1 = (k + 0.5) * DF;
          const x0 = padL + Math.max(0, (f0 / wfMaxF)) * pw;
          const x1 = padL + Math.min(1, (f1 / wfMaxF)) * pw;
          const val = binToUnitValue(sp[k], k, resUnit);
          wfCtx.fillStyle = heatColor(Math.sqrt(Math.min(1, val / maxVal)));
          wfCtx.fillRect(x0, y, Math.max(1, x1 - x0 + 0.5), Math.ceil(rowH + 0.5));
        }
      }
    }

    // Harmonic guides 1x, 2x, 3x for current live 1x frequency
    if(lastLive1x && lastLive1x.f >= 10){
      [1, 2, 3].forEach(mult => {
        const hf = lastLive1x.f * mult;
        if(hf <= wfMaxF){
          const hx = padL + (hf / wfMaxF) * pw;
          wfCtx.strokeStyle = mult === 1 ? 'rgba(250,204,21,0.55)' : 'rgba(255,255,255,0.28)';
          wfCtx.setLineDash([3,3]);
          wfCtx.beginPath(); wfCtx.moveTo(hx, padT); wfCtx.lineTo(hx, padT + ph); wfCtx.stroke();
          wfCtx.setLineDash([]);
          wfCtx.fillStyle = mult === 1 ? '#facc15' : '#cbd5e1';
          wfCtx.font = 'bold 10px system-ui, sans-serif';
          wfCtx.textAlign = 'left';
          wfCtx.fillText(mult + '\u00D7', hx + 3, padT + 11);
        }
      });
    }

    // Axes
    wfCtx.strokeStyle = '#1e293b';
    wfCtx.lineWidth = 1;
    wfCtx.strokeRect(padL, padT, pw, ph);
    wfCtx.font = '11px system-ui, sans-serif';
    wfCtx.fillStyle = '#8ea0b8';

    const xStep = getXStep(wfMaxF, pw);
    for(let f = 0; f <= wfMaxF; f += xStep){
      const x = padL + (f / wfMaxF) * pw;
      wfCtx.beginPath(); wfCtx.moveTo(x, padT + ph); wfCtx.lineTo(x, padT + ph + 4); wfCtx.stroke();
      if(f === wfMaxF){
        wfCtx.textAlign = 'right';
        wfCtx.fillText(f + ' Гц', padL + pw, padT + ph + 18);
      } else {
        wfCtx.textAlign = f === 0 ? 'left' : 'center';
        wfCtx.fillText(String(f), x, padT + ph + 18);
      }
    }

    wfCtx.textAlign = 'right';
    wfCtx.fillText('Новые', padL - 6, padT + 12);
    wfCtx.fillText('-' + WF_MAX_FRAMES, padL - 6, padT + ph - 2);
  }

  function updateWfHover(clientX, clientY){
    if(waterfallRows.length === 0) return;
    const rect = wfCanvas.getBoundingClientRect();
    const padL = 54, padR = 24, padT = 12, padB = 30;
    const pw = rect.width - padL - padR;
    const ph = rect.height - padT - padB;
    const relX = clientX - rect.left - padL;
    const relY = clientY - rect.top - padT;
    if(relX < 0 || relX > pw || relY < 0 || relY > ph){
      wfTooltip.style.display = 'none';
      return;
    }
    const wfMaxF = getWaterfallMaxFreq();
    const freq = (relX / pw) * wfMaxF;
    const k = Math.max(1, Math.round(freq / DF));
    const rIdx = Math.floor((relY / ph) * WF_MAX_FRAMES);
    if(rIdx < 0 || rIdx >= waterfallRows.length){
      wfTooltip.style.display = 'none';
      return;
    }
    const row = waterfallRows[rIdx];
    const ampG = k < row.spec.length ? row.spec[k] : 0;
    const f = k * DF;
    const vel = f >= 10.0 ? (ampG * G_MS2 * 1000.0) / (TWO_PI * f) : 0;
    wfTooltip.innerHTML =
      '<b>' + f.toFixed(1) + ' Гц</b> (' + Math.round(f * 60) + ' об/мин)<br>' +
      'Кадр #' + row.frame + ' · ' + vel.toFixed(2) + ' мм/с (' + ampG.toFixed(4) + ' g)';
    wfTooltip.style.display = 'block';
    wfTooltip.style.left = Math.min(rect.width - 175, Math.max(8, clientX - rect.left + 12)) + 'px';
    wfTooltip.style.top = '10px';
  }

  // ---- EVENT HANDLERS ----
  function switchTab(tabId){
    activeTab = tabId;
    document.querySelectorAll('.tab-btn').forEach(b => b.classList.toggle('active', b.dataset.tab === activeTab));
    document.querySelectorAll('.tab-panel').forEach(p => p.classList.toggle('active', p.id === activeTab));
    if(activeTab === 'fftTab'){
      drawChart();
    } else {
      updateResonanceUI();
      drawResonanceChart();
      drawWaterfall();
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

  resCanvas.addEventListener('mousemove', e => updateResHover(e.clientX));
  resCanvas.addEventListener('touchmove', e => {
    if(e.touches.length) updateResHover(e.touches[0].clientX);
  }, {passive:true});
  resCanvas.addEventListener('mouseleave', () => {
    resHoverFreq = -1; resTooltip.style.display = 'none'; drawResonanceChart();
  });

  wfCanvas.addEventListener('mousemove', e => updateWfHover(e.clientX, e.clientY));
  wfCanvas.addEventListener('mouseleave', () => { wfTooltip.style.display = 'none'; });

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
    updateResonanceUI();
  });

  document.getElementById('recPauseBtn').addEventListener('click', () => {
    recState = 'paused';
    updateResonanceUI();
  });

  document.getElementById('recResetBtn').addEventListener('click', () => {
    recState = 'idle';
    resTotalFrames = 0;
    resBuckets.clear();
    topResonances = [];
    waterfallRows = [];
    updateResonanceUI();
    drawResonanceChart();
    drawWaterfall();
  });

  function setMax1x(val){
    max1xFreq = Math.max(25, Math.min(400, Number(val) || 100));
    document.getElementById('max1xInput').value = max1xFreq;
    document.querySelectorAll('#max1xSeg button').forEach(b => {
      b.classList.toggle('active', Number(b.dataset.fmax) === max1xFreq);
    });
    computeTop3Resonances();
    updateResonanceUI();
    drawResonanceChart();
    drawWaterfall();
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
      drawWaterfall();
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
    const lines = [
      '# Frame,' + lastData.frame,
      '# ActiveAxis,' + lastData.activeAxis,
      '# SampleRate_Hz,3200',
      '# FFTSize,1024',
      '# HPF_Butterworth_2nd_Hz,10',
      '# SpectrumAvg,' + (lastData.avg || 1),
      '# DisplayRange_Hz,10-' + viewMaxFreq,
      '# RMS_acc_g,' + lastData.rmsAccG.toFixed(5),
      '# RMS_vel_10_1000Hz_mms,' + lastData.rmsVel.toFixed(4),
      'Freq_Hz,Amp_g,Amp_ms2,Vel_peak_mms'
    ];
    for(let k = 0; k < lastData.spec.length; k++){
      const f = k * DF;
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
      drawWaterfall();
    }
  });

  async function poll(){
    const controller = new AbortController();
    const timerId = setTimeout(() => controller.abort(), 1000);
    try {
      const res = await fetch('/api/data', {cache:'no-store', signal: controller.signal});
      if(!res.ok) throw new Error('HTTP ' + res.status);
      const data = await res.json();
      lastData = data;
      updateCards(data);
      drawChart();
      processResonanceFrame(data);
    } catch(err){
      document.getElementById('connDot').className = 'dot err';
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
