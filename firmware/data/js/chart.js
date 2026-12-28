// Lightweight HiDPI Canvas time-series renderer (zero external dependencies)
window.NamaaChart = (() => {
  const COLORS = {
    temp: '#ea580c',
    tempFill: 'rgba(234, 88, 12, 0.12)',
    hum: '#0284c7',
    humFill: 'rgba(2, 132, 199, 0.12)',
    grid: 'rgba(17, 26, 21, 0.08)',
    label: '#607067',
  };

  function calcBounds(values, pad, minSpan, zoomFit) {
    let min = Math.min(...values);
    let max = Math.max(...values);
    if (zoomFit) {
      if (max - min < 0.1) {
        min -= 0.05;
        max += 0.05;
      }
      return { min, max };
    }
    if (max - min < minSpan) {
      const mid = (min + max) / 2;
      min = mid - minSpan / 2;
      max = mid + minSpan / 2;
    }
    return { min: min - pad, max: max + pad };
  }

  function formatRelativeSec(ageSec) {
    if (ageSec <= 2) return 'Now';
    if (ageSec < 60) return `-${Math.round(ageSec)}s`;
    const m = Math.floor(ageSec / 60);
    const s = Math.round(ageSec % 60);
    return s === 0 ? `-${m}m` : `-${m}m${s}s`;
  }

  function drawSeries(ctx, points, xFn, yFn, stroke, fill, plotBottom) {
    if (points.length === 0) return;

    ctx.beginPath();
    points.forEach((p, idx) => {
      const x = xFn(p.t);
      const y = yFn(p.v);
      if (idx === 0) ctx.moveTo(x, y);
      else ctx.lineTo(x, y);
    });
    ctx.strokeStyle = stroke;
    ctx.lineWidth = 2.25;
    ctx.lineJoin = 'round';
    ctx.lineCap = 'round';
    ctx.stroke();

    if (points.length > 1) {
      ctx.lineTo(xFn(points[points.length - 1].t), plotBottom);
      ctx.lineTo(xFn(points[0].t), plotBottom);
      ctx.closePath();
      ctx.fillStyle = fill;
      ctx.fill();
    }

    // Highlight latest reading dot
    const last = points[points.length - 1];
    ctx.beginPath();
    ctx.arc(xFn(last.t), yFn(last.v), 3.8, 0, Math.PI * 2);
    ctx.fillStyle = stroke;
    ctx.fill();
    ctx.lineWidth = 1.8;
    ctx.strokeStyle = '#ffffff';
    ctx.stroke();
  }

  function render(canvas, samples, mode, zoomFit = false) {
    const rect = canvas.getBoundingClientRect();
    if (rect.width === 0 || rect.height === 0) return;

    const dpr = window.devicePixelRatio || 1;
    canvas.width = Math.round(rect.width * dpr);
    canvas.height = Math.round(rect.height * dpr);

    const ctx = canvas.getContext('2d');
    ctx.scale(dpr, dpr);

    const w = rect.width;
    const h = rect.height;
    ctx.clearRect(0, 0, w, h);

    if (!samples || samples.length === 0) {
      ctx.fillStyle = COLORS.label;
      ctx.font = '500 13px ui-sans-serif, system-ui, sans-serif';
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      ctx.fillText('Waiting for live DHT22 samples…', w / 2, h / 2);
      return;
    }

    const showTemp = mode === 'both' || mode === 'temp';
    const showHum = mode === 'both' || mode === 'hum';

    const padLeft = showTemp ? 44 : 18;
    const padRight = showHum ? 44 : 18;
    const padTop = 14;
    const padBottom = 26;
    const plotW = Math.max(20, w - padLeft - padRight);
    const plotH = Math.max(20, h - padTop - padBottom);
    const plotBottom = padTop + plotH;

    const minT = samples[0].t;
    const maxT = samples[samples.length - 1].t;
    const spanT = Math.max(1, maxT - minT);

    const xFn = (t) =>
      samples.length === 1
        ? padLeft + plotW / 2
        : padLeft + ((t - minT) / spanT) * plotW;

    const tempBounds = calcBounds(samples.map((s) => s.temp), 0.5, 2.0, zoomFit);
    const humBounds = calcBounds(samples.map((s) => s.hum), 2.0, 6.0, zoomFit);
    if (!zoomFit) {
      humBounds.min = Math.max(0, humBounds.min);
      humBounds.max = Math.min(100, humBounds.max);
    }

    const yTemp = (v) =>
      plotBottom - ((v - tempBounds.min) / (tempBounds.max - tempBounds.min)) * plotH;
    const yHum = (v) =>
      plotBottom - ((v - humBounds.min) / (humBounds.max - humBounds.min)) * plotH;

    // Horizontal gridlines & Y-axis ticks
    const gridSteps = 4;
    ctx.font = '600 11px ui-sans-serif, system-ui, sans-serif';
    ctx.textBaseline = 'middle';

    for (let i = 0; i <= gridSteps; i++) {
      const frac = i / gridSteps;
      const y = plotBottom - frac * plotH;

      ctx.beginPath();
      ctx.setLineDash([3, 4]);
      ctx.moveTo(padLeft, y);
      ctx.lineTo(padLeft + plotW, y);
      ctx.strokeStyle = COLORS.grid;
      ctx.lineWidth = 1;
      ctx.stroke();
      ctx.setLineDash([]);

      if (showTemp) {
        const tv = tempBounds.min + frac * (tempBounds.max - tempBounds.min);
        ctx.fillStyle = COLORS.temp;
        ctx.textAlign = 'right';
        ctx.fillText(`${tv.toFixed(1)}°`, padLeft - 6, y);
      }

      if (showHum) {
        const hv = humBounds.min + frac * (humBounds.max - humBounds.min);
        ctx.fillStyle = COLORS.hum;
        ctx.textAlign = 'left';
        ctx.fillText(`${hv.toFixed(zoomFit ? 1 : 0)}%`, padLeft + plotW + 6, y);
      }
    }

    // X-axis relative time labels
    ctx.fillStyle = COLORS.label;
    ctx.textBaseline = 'top';
    const xTicks = samples.length === 1 ? [0] : [0, 0.5, 1];
    xTicks.forEach((f) => {
      const t = minT + f * spanT;
      const x = xFn(t);
      ctx.textAlign = f === 0 ? 'left' : f === 1 ? 'right' : 'center';
      ctx.fillText(formatRelativeSec(maxT - t), x, plotBottom + 8);
    });

    if (showHum) {
      drawSeries(
        ctx,
        samples.map((s) => ({ t: s.t, v: s.hum })),
        xFn,
        yHum,
        COLORS.hum,
        COLORS.humFill,
        plotBottom
      );
    }

    if (showTemp) {
      drawSeries(
        ctx,
        samples.map((s) => ({ t: s.t, v: s.temp })),
        xFn,
        yTemp,
        COLORS.temp,
        COLORS.tempFill,
        plotBottom
      );
    }
  }

  return { render };
})();
