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
.controls{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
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

<script>
(function(){
  const FS = 3200;
  const DF = FS / 1024; // 3.125 Hz
  const G_MS2 = 9.80665;
  const TWO_PI = Math.PI * 2;
  const POLL_MS = 350;

  let lastData = null;
  let chartUnit = 'g';
  let viewMaxFreq = 1600;
  let rangeLockUntil = 0;
  let peakHold = false;
  let peakArray = null;
  let hoverIdx = -1;

  const canvas = document.getElementById('fftCanvas');
  const ctx = canvas.getContext('2d');
  const tooltip = document.getElementById('tooltip');

  function getIsoInfo(v){
    if(v < 1.8) return {id:'A', label:'Зона A · Норма', color:'#22c55e', desc:'Хорошее состояние (ISO 10816: < 1.8 мм/с)'};
    if(v < 4.5) return {id:'B', label:'Зона B · Допустимо', color:'#eab308', desc:'Удовлетворительно для длительной работы (1.8–4.5 мм/с)'};
    if(v < 11.2) return {id:'C', label:'Зона C · Внимание', color:'#f97316', desc:'Повышенная вибрация, требуется контроль (4.5–11.2 мм/с)'};
    return {id:'D', label:'Зона D · Опасно', color:'#ef4444', desc:'Недопустимый уровень вибрации (>= 11.2 мм/с)'};
  }

  function binToUnitValue(ampG, k){
    if(chartUnit === 'g') return ampG;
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
    if(maxFreq <= 400) return narrow ? 100 : 50;
    if(maxFreq <= 800) return narrow ? 200 : 100;
    return narrow ? 400 : 200;
  }

  function drawChart(){
    const rect = canvas.getBoundingClientRect();
    const dpr = window.devicePixelRatio || 1;
    const w = Math.max(300, Math.floor(rect.width));
    const h = Math.max(200, Math.floor(rect.height));
    if(canvas.width !== w * dpr || canvas.height !== h * dpr){
      canvas.width = w * dpr;
      canvas.height = h * dpr;
    }
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);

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
        const val = binToUnitValue(spec[k], k);
        if(val > maxVal) maxVal = val;
        if(peakHold && peakArray){
          const pv = binToUnitValue(peakArray[k], k);
          if(pv > maxVal) maxVal = pv;
        }
      }
    }
    maxVal *= 1.15;

    // Grid X & Y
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

    // Peak hold envelope
    if(peakHold && peakArray){
      ctx.strokeStyle = 'rgba(249,115,22,0.75)';
      ctx.lineWidth = 1.3;
      ctx.beginPath();
      for(let k = 1; k <= maxVisibleBin; k++){
        const f = k * DF;
        const x = padL + (f / viewMaxFreq) * pw;
        const y = padT + ph - Math.min(1, binToUnitValue(peakArray[k], k) / maxVal) * ph;
        if(k === 1) ctx.moveTo(x, y); else ctx.lineTo(x, y);
      }
      ctx.stroke();
    }

    // Main FFT curve + area fill
    ctx.beginPath();
    ctx.moveTo(padL, padT + ph);
    for(let k = 1; k <= maxVisibleBin; k++){
      const f = k * DF;
      const x = padL + (f / viewMaxFreq) * pw;
      const y = padT + ph - Math.min(1, binToUnitValue(spec[k], k) / maxVal) * ph;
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
      const y = padT + ph - Math.min(1, binToUnitValue(spec[k], k) / maxVal) * ph;
      if(k === 1) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.stroke();

    // Label top-3 dominant peaks on chart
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

    // Interactive hover crosshair
    if(hoverIdx >= 1 && hoverIdx <= maxVisibleBin){
      const f = hoverIdx * DF;
      const x = padL + (f / viewMaxFreq) * pw;
      const val = binToUnitValue(spec[hoverIdx], hoverIdx);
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

  canvas.addEventListener('mousemove', e => updateHover(e.clientX));
  canvas.addEventListener('touchmove', e => {
    if(e.touches.length) updateHover(e.touches[0].clientX);
  }, {passive:true});
  canvas.addEventListener('mouseleave', () => {
    hoverIdx = -1; tooltip.style.display = 'none'; drawChart();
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

  window.addEventListener('resize', drawChart);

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
  poll();
})();
</script>
</body>
</html>
)WEBUI";
