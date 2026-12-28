(() => {
  const POLL_INTERVAL_MS = 3000;
  const MAX_LOCAL_SAMPLES = 60;
  const SLIDER_THROTTLE_MS = 80;

  const dom = {
    dhtTile: document.getElementById('dhtTile'),
    dhtHint: document.getElementById('dhtHint'),
    dhtGraphDrawer: document.getElementById('dhtGraphDrawer'),
    closeGraphBtn: document.getElementById('closeGraphBtn'),
    zoomFitBtn: document.getElementById('zoomFitBtn'),
    graphMeta: document.getElementById('graphMeta'),
    dhtChart: document.getElementById('dhtChart'),
    tempSummary: document.getElementById('tempSummary'),
    humSummary: document.getElementById('humSummary'),
    segBtns: Array.from(document.querySelectorAll('#dhtGraphDrawer .seg-btn')),
    growSlider: document.getElementById('growSlider'),
    growPctVal: document.getElementById('growPctVal'),
    growSun: document.getElementById('growSun'),
    presetBtns: Array.from(document.querySelectorAll('.tile-grow .preset-btn')),
    pumpSwitch: document.getElementById('pumpSwitch'),
    pumpStateText: document.getElementById('pumpStateText'),
    pumpIcon: document.getElementById('pumpIcon'),
    fanSlider: document.getElementById('fanSlider'),
    fanPctVal: document.getElementById('fanPctVal'),
    fanReadoutWrap: document.getElementById('fanReadoutWrap'),
    fanDirectSwitch: document.getElementById('fanDirectSwitch'),
    fanPwmControls: document.getElementById('fanPwmControls'),
    fanModePwmBtn: document.getElementById('fanModePwmBtn'),
    fanModeDirectBtn: document.getElementById('fanModeDirectBtn'),
    fanModeSub: document.getElementById('fanModeSub'),
    fanFreqSlider: document.getElementById('fanFreqSlider'),
    fanFreqVal: document.getElementById('fanFreqVal'),
    fanIcon: document.getElementById('fanIcon'),
    fanPresetBtns: Array.from(document.querySelectorAll('.fan-preset-btn')),
    tempVal: document.getElementById('tempVal'),
    humVal: document.getElementById('humVal'),
    dhtBadge: document.getElementById('dhtBadge'),
    dhtBadgeText: document.getElementById('dhtBadgeText'),
    ipVal: document.getElementById('ipVal'),
    rssiVal: document.getElementById('rssiVal'),
    uptimeVal: document.getElementById('uptimeVal'),
    wifiSettingsBtn: document.getElementById('wifiSettingsBtn'),
    wifiChipLabel: document.getElementById('wifiChipLabel'),
    wifiDrawer: document.getElementById('wifiDrawer'),
    wifiDrawerSub: document.getElementById('wifiDrawerSub'),
    closeWifiBtn: document.getElementById('closeWifiBtn'),
    scanWifiBtn: document.getElementById('scanWifiBtn'),
    wifiScanList: document.getElementById('wifiScanList'),
    wifiForm: document.getElementById('wifiForm'),
    wifiSsidInput: document.getElementById('wifiSsidInput'),
    wifiPassInput: document.getElementById('wifiPassInput'),
    saveWifiBtn: document.getElementById('saveWifiBtn'),
    cloudOtaMeta: document.getElementById('cloudOtaMeta'),
    checkOtaBtn: document.getElementById('checkOtaBtn'),
    installOtaBtn: document.getElementById('installOtaBtn'),
    memChipBadge: document.getElementById('memChipBadge'),
    memHeapPct: document.getElementById('memHeapPct'),
    memHeapBar: document.getElementById('memHeapBar'),
    memHeapSub: document.getElementById('memHeapSub'),
    memFlashPct: document.getElementById('memFlashPct'),
    memFlashBar: document.getElementById('memFlashBar'),
    memFlashSub: document.getElementById('memFlashSub'),
    memFsPct: document.getElementById('memFsPct'),
    memFsBar: document.getElementById('memFsBar'),
    memFsSub: document.getElementById('memFsSub'),
    tabControls: document.getElementById('tabControls'),
    tabPins: document.getElementById('tabPins'),
    tabLogs: document.getElementById('tabLogs'),
    viewControls: document.getElementById('viewControls'),
    viewPins: document.getElementById('viewPins'),
    viewLogs: document.getElementById('viewLogs'),
    gpioTableBody: document.getElementById('gpioTableBody'),
    powerGrid: document.getElementById('powerGrid'),
    logResetMeta: document.getElementById('logResetMeta'),
    logBox: document.getElementById('logBox'),
    refreshLogsBtn: document.getElementById('refreshLogsBtn'),
    clearLogsBtn: document.getElementById('clearLogsBtn'),
    logFilterBtns: Array.from(document.querySelectorAll('.log-filter-btn')),
    toast: document.getElementById('toast'),
  };

  let graphOpen = false;
  let wifiOpen = false;
  let autoOpenedAp = false;
  let activeView = 'controls';
  let pinMap = null;
  let lastStatus = null;
  let logEntries = [];
  let logFilter = 'all';
  let seriesMode = 'both';
  let zoomFit = false;
  let history = [];
  let fanPwmEnabled = true;
  let statusBusy = false;

  const dragging = { grow: false, fan: false, fanFreq: false };

  // DRY throttled sender shared by all PWM sliders
  function createThrottledSender(sendFn, delayMs) {
    let lastMs = 0;
    let timer = null;
    return (value, immediate = false) => {
      if (timer) {
        clearTimeout(timer);
        timer = null;
      }
      const now = Date.now();
      if (immediate || now - lastMs >= delayMs) {
        lastMs = now;
        sendFn(value);
      } else {
        timer = setTimeout(() => {
          lastMs = Date.now();
          timer = null;
          sendFn(value);
        }, delayMs - (now - lastMs));
      }
    };
  }

  function formatUptime(sec) {
    const h = Math.floor(sec / 3600);
    const m = Math.floor((sec % 3600) / 60);
    const s = sec % 60;
    if (h > 0) return `${h}h ${m}m`;
    if (m > 0) return `${m}m ${s}s`;
    return `${s}s`;
  }

  function renderRelay(ch, isOn) {
    if (ch !== 'pump') return;
    const active = Boolean(isOn);
    dom.pumpSwitch.checked = active;
    dom.pumpStateText.textContent = active ? 'Running · IN1' : 'Off · IN1';
    dom.pumpIcon.classList.toggle('on', active);
  }

  function renderGrowLed(pct) {
    const clamped = Math.max(0, Math.min(100, Math.round(Number(pct) || 0)));
    dom.growSlider.value = String(clamped);
    dom.growPctVal.textContent = String(clamped);
    dom.growSun.classList.toggle('on', clamped > 0);
    dom.presetBtns.forEach((btn) => {
      btn.classList.toggle('active', Number(btn.dataset.pct) === clamped);
    });
  }

  function renderFanPwm(pct) {
    const clamped = Math.max(0, Math.min(100, Math.round(Number(pct) || 0)));
    dom.fanSlider.value = String(clamped);
    dom.fanPctVal.textContent = String(clamped);
    dom.fanDirectSwitch.checked = clamped > 0;
    dom.fanIcon.classList.toggle('on', clamped > 0);
    dom.fanPresetBtns.forEach((btn) => {
      btn.classList.toggle('active', Number(btn.dataset.pct) === clamped);
    });
  }

  function renderFanMode(pwmEnabled) {
    fanPwmEnabled = Boolean(pwmEnabled);
    dom.fanModePwmBtn.classList.toggle('active', fanPwmEnabled);
    dom.fanModeDirectBtn.classList.toggle('active', !fanPwmEnabled);
    dom.fanPwmControls.hidden = !fanPwmEnabled;
    dom.fanReadoutWrap.hidden = !fanPwmEnabled;
    dom.fanDirectSwitch.hidden = fanPwmEnabled;
    dom.fanModeSub.textContent = fanPwmEnabled
      ? 'OUT1 (+) / GND (−) · PWM Chopping'
      : 'OUT1 (+) / GND (−) · Direct DC (No PWM)';
  }

  function renderFanFreq(freqHz) {
    const clamped = Math.max(30, Math.min(100, Math.round(Number(freqHz) || 50)));
    dom.fanFreqSlider.value = String(clamped);
    dom.fanFreqVal.textContent = String(clamped);
  }

  function renderDht(dht) {
    const valid =
      dht &&
      dht.ok &&
      typeof dht.temp_c === 'number' &&
      typeof dht.humidity_pct === 'number';

    if (valid) {
      dom.tempVal.textContent = dht.temp_c.toFixed(1);
      dom.humVal.textContent = dht.humidity_pct.toFixed(1);
      dom.dhtBadge.className = 'pill-glass live';
      dom.dhtBadgeText.textContent = 'Live · D5';
    } else {
      dom.tempVal.textContent = '--.-';
      dom.humVal.textContent = '--.-';
      dom.dhtBadge.className = 'pill-glass offline';
      dom.dhtBadgeText.textContent = 'No Signal';
    }
  }

  function summarize(values, unit) {
    if (values.length === 0) return '—';
    const min = Math.min(...values);
    const max = Math.max(...values);
    const avg = values.reduce((a, b) => a + b, 0) / values.length;
    return `${min.toFixed(1)}–${max.toFixed(1)}${unit} (avg ${avg.toFixed(1)}${unit})`;
  }

  function renderGraph() {
    if (!graphOpen) return;
    window.NamaaChart.render(dom.dhtChart, history, seriesMode, zoomFit);
    dom.graphMeta.textContent =
      history.length > 0
        ? `${history.length} samples · ${zoomFit ? 'amplitude zoomed (min–max)' : 'updates every 2.5 s'}`
        : 'Waiting for DHT22 readings…';
    dom.tempSummary.textContent = summarize(history.map((s) => s.temp), '°C');
    dom.humSummary.textContent = summarize(history.map((s) => s.hum), '%');
  }

  async function fetchHistory() {
    try {
      const res = await fetch('/api/dht/history', { cache: 'no-store' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();
      if (Array.isArray(data.samples)) {
        history = data.samples.map((row) => ({
          t: Number(row[0]),
          temp: Number(row[1]),
          hum: Number(row[2]),
        }));
      }
      renderGraph();
    } catch {
      // Keep locally collected samples
    }
  }

  function appendLiveSample(uptimeSec, dht) {
    if (!dht || !dht.ok || typeof dht.temp_c !== 'number' || typeof dht.humidity_pct !== 'number') {
      return;
    }
    const last = history[history.length - 1];
    if (last && uptimeSec <= last.t) return;

    history.push({ t: uptimeSec, temp: dht.temp_c, hum: dht.humidity_pct });
    if (history.length > MAX_LOCAL_SAMPLES) {
      history.shift();
    }
  }

  function setGraphOpen(open) {
    graphOpen = open;
    dom.dhtTile.setAttribute('aria-expanded', String(open));
    dom.dhtHint.textContent = open ? 'Click to hide time graph' : 'Click to open time graph';
    dom.dhtGraphDrawer.hidden = !open;
    if (open) {
      fetchHistory();
      requestAnimationFrame(renderGraph);
    }
  }

  const sendGrowLed = createThrottledSender(async (pct) => {
    try {
      const res = await fetch(`/api/grow-led?pct=${pct}`, { method: 'POST' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();
      if (!dragging.grow && typeof data.grow_led_pct === 'number') {
        renderGrowLed(data.grow_led_pct);
      }
      dom.toast.textContent = '';
    } catch {
      dom.toast.textContent = 'Failed to update Grow Light PWM';
    }
  }, SLIDER_THROTTLE_MS);

  const sendFanPwm = createThrottledSender(async (pct) => {
    try {
      const res = await fetch(`/api/fan?pct=${pct}`, { method: 'POST' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();
      if (!dragging.fan && typeof data.fan_pct === 'number') {
        renderFanPwm(data.fan_pct);
      }
      dom.toast.textContent = '';
    } catch {
      dom.toast.textContent = 'Failed to update Cooling Fan PWM';
    }
  }, SLIDER_THROTTLE_MS);

  const sendFanFreq = createThrottledSender(async (freqHz) => {
    try {
      const res = await fetch(`/api/fan?freq=${freqHz}`, { method: 'POST' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();
      if (!dragging.fanFreq && typeof data.fan_freq_hz === 'number') {
        renderFanFreq(data.fan_freq_hz);
      }
      dom.toast.textContent = '';
    } catch {
      dom.toast.textContent = 'Failed to update Fan PWM frequency';
    }
  }, SLIDER_THROTTLE_MS);

  async function sendFanMode(enablePwm) {
    renderFanMode(enablePwm);
    try {
      const res = await fetch(`/api/fan?pwm=${enablePwm ? '1' : '0'}`, { method: 'POST' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();
      if (typeof data.fan_pwm_en === 'boolean') renderFanMode(data.fan_pwm_en);
      if (typeof data.fan_pct === 'number') renderFanPwm(data.fan_pct);
      dom.toast.textContent = '';
    } catch {
      renderFanMode(!enablePwm);
      dom.toast.textContent = 'Failed to switch Fan mode';
    }
  }

  async function onRelayChange(ch, inputEl) {
    const target = inputEl.checked;
    inputEl.disabled = true;
    renderRelay(ch, target);

    try {
      const res = await fetch(`/api/relay?ch=${ch}&state=${target ? 'on' : 'off'}`, {
        method: 'POST',
      });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();
      renderRelay(ch, data.on);
      dom.toast.textContent = '';
    } catch {
      renderRelay(ch, !target);
      dom.toast.textContent = `Failed to update ${ch} relay`;
    } finally {
      inputEl.disabled = false;
    }
  }

  function livePinBadge(item) {
    const s = lastStatus;
    if (item.key === 'grow_led' && s && typeof s.grow_led_pct === 'number') {
      return { text: `${s.grow_led_pct}% PWM`, cls: s.grow_led_pct > 0 ? 'pill live' : 'pill' };
    }
    if (item.key === 'pump' && s) {
      return { text: s.pump_on ? 'ON' : 'OFF', cls: s.pump_on ? 'pill live' : 'pill' };
    }
    if (item.key === 'fan' && s && typeof s.fan_pct === 'number') {
      if (s.fan_pwm_en === false) {
        return { text: s.fan_pct > 0 ? 'Direct ON' : 'Direct OFF', cls: s.fan_pct > 0 ? 'pill live' : 'pill' };
      }
      const hz = typeof s.fan_freq_hz === 'number' ? s.fan_freq_hz : 50;
      return { text: `${s.fan_pct}% @ ${hz} Hz`, cls: s.fan_pct > 0 ? 'pill live' : 'pill' };
    }
    if (item.key === 'dht' && s && s.dht) {
      return s.dht.ok
        ? { text: `${s.dht.temp_c.toFixed(1)}°C · ${s.dht.humidity_pct.toFixed(0)}%`, cls: 'pill live' }
        : { text: 'No Signal', cls: 'pill offline' };
    }
    if (item.status === 'internal') return { text: 'System', cls: 'pill' };
    if (item.status === 'protected') return { text: 'Protected', cls: 'pill' };
    return { text: 'Free', cls: 'pill' };
  }

  function renderPinTable() {
    if (!pinMap) return;

    dom.gpioTableBody.innerHTML = '';
    (pinMap.gpio || []).forEach((item) => {
      const tr = document.createElement('tr');

      const tdPin = document.createElement('td');
      const badge = document.createElement('span');
      badge.className = 'pin-badge';
      const code = document.createElement('span');
      code.className = 'pin-code';
      code.textContent = item.pin;
      const gpio = document.createElement('span');
      gpio.className = 'pin-gpio';
      gpio.textContent = item.pin === 'A0' ? 'ADC0' : `GPIO${item.gpio}`;
      badge.append(code, gpio);
      tdPin.appendChild(badge);

      const tdDev = document.createElement('td');
      const dev = document.createElement('span');
      dev.className = 'pin-dev';
      dev.textContent = item.device;
      const role = document.createElement('span');
      role.className = 'pin-role';
      role.textContent = item.role;
      tdDev.append(dev, role);

      const tdState = document.createElement('td');
      const live = livePinBadge(item);
      const pill = document.createElement('span');
      pill.className = live.cls;
      pill.textContent = live.text;
      tdState.appendChild(pill);

      const tdNotes = document.createElement('td');
      tdNotes.className = 'pin-notes';
      tdNotes.textContent = item.notes;

      tr.append(tdPin, tdDev, tdState, tdNotes);
      dom.gpioTableBody.appendChild(tr);
    });

    dom.powerGrid.innerHTML = '';
    (pinMap.power || []).forEach((p) => {
      const card = document.createElement('div');
      card.className = 'power-card';
      const top = document.createElement('div');
      top.className = 'power-top';
      const code = document.createElement('span');
      code.className = 'pin-code';
      code.textContent = p.pin;
      const rail = document.createElement('span');
      rail.className = 'power-rail';
      rail.textContent = p.rail;
      top.append(code, rail);

      const src = document.createElement('div');
      src.className = 'power-src';
      src.textContent = p.source;
      const notes = document.createElement('div');
      notes.className = 'power-notes';
      notes.textContent = p.notes;

      card.append(top, src, notes);
      dom.powerGrid.appendChild(card);
    });
  }

  async function fetchPinMap() {
    try {
      const res = await fetch('/api/pins', { cache: 'no-store' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      pinMap = await res.json();
      renderPinTable();
    } catch {
      dom.gpioTableBody.innerHTML = '<tr><td colspan="4" class="pin-empty">Failed to load pin map.</td></tr>';
    }
  }

  function formatLogTime(entry) {
    if (entry && typeof entry.ts === 'number' && entry.ts >= 1700000000) {
      const d = new Date(entry.ts * 1000);
      const mon = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'][d.getMonth()];
      const pad = (n) => String(n).padStart(2, '0');
      return `${pad(d.getDate())} ${mon} ${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}`;
    }
    return `+${entry.t}s`;
  }

  function renderLogList() {
    const filtered = logEntries.filter((e) => {
      const cat = e.c || 'NET';
      if (logFilter === 'all') return true;
      if (logFilter === 'bootreset') return cat === 'BOOT' || cat === 'RESET';
      return cat === logFilter;
    });

    dom.logBox.innerHTML = '';
    if (filtered.length === 0) {
      dom.logBox.innerHTML = '<div class="pin-empty">No matching log entries.</div>';
      return;
    }

    filtered.slice().reverse().forEach((e) => {
      const cat = e.c || 'NET';
      const row = document.createElement('div');
      row.className = `log-line cat-${cat}`;

      const t = document.createElement('span');
      t.className = 'log-time';
      t.textContent = formatLogTime(e);

      const lvl = document.createElement('span');
      lvl.className = `log-lvl ${cat}`;
      lvl.textContent = cat;

      const msg = document.createElement('span');
      msg.className = 'log-msg';
      msg.textContent = e.m || '';

      row.append(t, lvl, msg);
      dom.logBox.appendChild(row);
    });
  }

  async function fetchLogs() {
    try {
      const res = await fetch('/api/logs', { cache: 'no-store' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();
      logEntries = Array.isArray(data.entries) ? data.entries : [];
      dom.logResetMeta.textContent =
        `${logEntries.length} / ${data.max_entries || 500} stored · Last reset: ${data.reset_reason || 'Unknown'} · Auto-resets: ${data.self_resets ?? 0}`;
      renderLogList();
    } catch {
      dom.logBox.innerHTML = '<div class="pin-empty">Failed to load logs.</div>';
    }
  }

  async function clearLogs() {
    try {
      await fetch('/api/logs/clear', { method: 'POST' });
      fetchLogs();
    } catch {
      dom.toast.textContent = 'Failed to clear logs';
    }
  }

  function setWifiOpen(open) {
    wifiOpen = open;
    dom.wifiSettingsBtn.setAttribute('aria-expanded', String(open));
    dom.wifiDrawer.hidden = !open;
  }

  async function scanWifi() {
    dom.scanWifiBtn.disabled = true;
    dom.scanWifiBtn.textContent = 'Scanning…';
    dom.wifiScanList.hidden = false;
    dom.wifiScanList.textContent = 'Scanning nearby 2.4 GHz networks…';

    try {
      const res = await fetch('/api/wifi/scan', { cache: 'no-store' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();
      const nets = Array.isArray(data.networks) ? data.networks : [];

      dom.wifiScanList.innerHTML = '';
      if (nets.length === 0) {
        dom.wifiScanList.textContent = 'No 2.4 GHz networks found.';
        return;
      }

      nets.forEach((net) => {
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = 'scan-item';
        const nameSpan = document.createElement('span');
        nameSpan.textContent = `${net.secure ? '🔒 ' : ''}${net.ssid}`;
        const rssiSpan = document.createElement('span');
        rssiSpan.className = 'scan-rssi';
        rssiSpan.textContent = `${net.rssi} dBm`;
        btn.append(nameSpan, rssiSpan);
        btn.addEventListener('click', () => {
          dom.wifiSsidInput.value = net.ssid;
          dom.wifiPassInput.focus();
        });
        dom.wifiScanList.appendChild(btn);
      });
    } catch {
      dom.wifiScanList.textContent = 'Wi-Fi scan failed — try again.';
    } finally {
      dom.scanWifiBtn.disabled = false;
      dom.scanWifiBtn.textContent = 'Scan 2.4 GHz';
    }
  }

  async function onWifiSubmit(ev) {
    ev.preventDefault();
    const ssid = dom.wifiSsidInput.value.trim();
    const password = dom.wifiPassInput.value;
    if (!ssid) return;

    dom.saveWifiBtn.disabled = true;
    dom.saveWifiBtn.textContent = 'Saving…';

    try {
      const res = await fetch('/api/wifi', {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: new URLSearchParams({ ssid, password }).toString(),
      });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      dom.toast.textContent = `Saved '${ssid}'! ESP-12E is rebooting onto the new Wi-Fi…`;
      dom.wifiPassInput.value = '';
    } catch {
      dom.toast.textContent = 'Failed to save Wi-Fi credentials';
    } finally {
      dom.saveWifiBtn.disabled = false;
      dom.saveWifiBtn.textContent = 'Save & Reboot';
    }
  }

  function formatKb(bytes) {
    return `${(Number(bytes || 0) / 1024).toFixed(1)} KB`;
  }

  function renderMemory(mem, fwVer, fsVer) {
    if (!mem || !dom.memHeapBar) return;

    const flashMb = mem.flash_chip_size ? (mem.flash_chip_size / (1024 * 1024)).toFixed(0) : '4';
    const vFw = fwVer ? `v${fwVer}` : 'v1.1.0';
    const vFs = fsVer ? `FS v${fsVer}` : '';
    dom.memChipBadge.textContent = `${flashMb} MB Flash · ${vFw}${vFs ? ` · ${vFs}` : ''}`;

    // RAM (Heap)
    const heapTotal = mem.heap_total || 81920;
    const heapFree = mem.heap_free || 0;
    const heapUsed = Math.max(0, heapTotal - heapFree);
    const heapPct = Math.min(100, Math.round((heapUsed / heapTotal) * 100));
    dom.memHeapPct.textContent = `${heapPct}%`;
    dom.memHeapBar.style.width = `${heapPct}%`;
    dom.memHeapSub.textContent =
      `${formatKb(heapFree)} free · ${formatKb(heapUsed)} used · frag ${mem.heap_frag_pct ?? 0}%`;

    // Flash (Sketch / OTA Slot)
    const sketchUsed = mem.sketch_used || 0;
    const sketchFree = mem.sketch_free || 0;
    const sketchSlot = Math.max(1, sketchUsed + sketchFree);
    const flashPct = Math.min(100, Math.round((sketchUsed / sketchSlot) * 100));
    dom.memFlashPct.textContent = `${flashPct}%`;
    dom.memFlashBar.style.width = `${flashPct}%`;
    dom.memFlashSub.textContent =
      `${formatKb(sketchUsed)} used · ${formatKb(sketchFree)} OTA free`;

    // LittleFS (UI + Logs)
    const fsTotal = mem.fs_total || 0;
    const fsUsed = mem.fs_used || 0;
    const fsFree = Math.max(0, fsTotal - fsUsed);
    const fsPct = fsTotal > 0 ? Math.min(100, Math.round((fsUsed / fsTotal) * 100)) : 0;
    dom.memFsPct.textContent = fsTotal > 0 ? `${fsPct}%` : '—';
    dom.memFsBar.style.width = `${fsPct}%`;
    dom.memFsSub.textContent = fsTotal > 0
      ? `${formatKb(fsUsed)} / ${formatKb(fsTotal)} · ${formatKb(fsFree)} free`
      : 'LittleFS unavailable';
  }

  function renderCloudOta(fwVersion, cota) {
    if (!dom.cloudOtaMeta) return;
    const ver = fwVersion ? `v${fwVersion}` : 'v1.0.0';
    const repo = (cota && cota.repo) ? cota.repo : 'jauhark/namaa';
    let detail = 'Auto-checks every 6 h';
    if (cota) {
      if (cota.state === 'checking') detail = 'Checking GitHub…';
      else if (cota.state === 'updating') detail = 'Downloading & flashing…';
      else if (cota.state === 'up_to_date') detail = 'Up to date';
      else if (cota.state === 'update_available' && cota.latest_fw) detail = `v${cota.latest_fw} available`;
      else if (cota.state === 'error' && cota.error) detail = cota.error;
    }
    dom.cloudOtaMeta.textContent = `${ver} · ${repo} · ${detail}`;
    const canInstall = Boolean(cota && cota.update_available);
    dom.installOtaBtn.hidden = !canInstall;
    if (canInstall && cota.latest_fw) {
      dom.installOtaBtn.textContent = `Install v${cota.latest_fw}`;
    }
    const busy = Boolean(cota && (cota.state === 'checking' || cota.state === 'updating'));
    dom.checkOtaBtn.disabled = busy;
    dom.installOtaBtn.disabled = busy;
  }

  async function triggerCloudOtaCheck() {
    dom.checkOtaBtn.disabled = true;
    dom.cloudOtaMeta.textContent = 'Checking GitHub Releases…';
    try {
      const res = await fetch('/api/ota/check', { method: 'POST' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      dom.toast.textContent = 'Checking GitHub Releases for firmware updates…';
      setTimeout(fetchStatus, 1800);
    } catch {
      dom.toast.textContent = 'Failed to start GitHub OTA check';
      dom.checkOtaBtn.disabled = false;
    }
  }

  async function triggerCloudOtaInstall() {
    dom.installOtaBtn.disabled = true;
    dom.checkOtaBtn.disabled = true;
    try {
      const res = await fetch('/api/ota/install', { method: 'POST' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      dom.toast.textContent = 'Downloading & flashing firmware from GitHub — device will reboot…';
    } catch {
      dom.toast.textContent = 'Failed to start Cloud OTA install';
      dom.installOtaBtn.disabled = false;
      dom.checkOtaBtn.disabled = false;
    }
  }

  function setActiveView(view) {
    activeView = view;
    const isControls = view === 'controls';
    const isPins = view === 'pins';
    const isLogs = view === 'logs';

    dom.tabControls.classList.toggle('active', isControls);
    dom.tabPins.classList.toggle('active', isPins);
    dom.tabLogs.classList.toggle('active', isLogs);
    dom.tabControls.setAttribute('aria-selected', String(isControls));
    dom.tabPins.setAttribute('aria-selected', String(isPins));
    dom.tabLogs.setAttribute('aria-selected', String(isLogs));

    dom.viewControls.hidden = !isControls;
    dom.viewPins.hidden = !isPins;
    dom.viewLogs.hidden = !isLogs;

    if (isPins) {
      if (!pinMap) fetchPinMap();
      else renderPinTable();
    } else if (isLogs) {
      fetchLogs();
    }
  }

  async function fetchStatus() {
    if (statusBusy) return;
    statusBusy = true;
    try {
      const res = await fetch('/api/status', { cache: 'no-store' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data = await res.json();

      lastStatus = data;
      if (typeof data.pump_on === 'boolean') renderRelay('pump', data.pump_on);
      if (typeof data.fan_pwm_en === 'boolean') renderFanMode(data.fan_pwm_en);
      if (!dragging.fan && typeof data.fan_pct === 'number') renderFanPwm(data.fan_pct);
      if (!dragging.fanFreq && typeof data.fan_freq_hz === 'number') renderFanFreq(data.fan_freq_hz);
      if (!dragging.grow && typeof data.grow_led_pct === 'number') renderGrowLed(data.grow_led_pct);
      renderDht(data.dht);
      if (activeView === 'pins') renderPinTable();

      dom.ipVal.textContent = data.ip || '—';
      dom.rssiVal.textContent =
        data.wifi_mode === 'ap'
          ? 'Setup AP'
          : typeof data.rssi === 'number'
            ? `${data.rssi} dBm`
            : '—';
      dom.uptimeVal.textContent =
        typeof data.uptime_s === 'number' ? formatUptime(data.uptime_s) : '—';
      if (data.ssid) dom.wifiChipLabel.textContent = data.ssid;
      dom.wifiDrawerSub.textContent =
        data.wifi_mode === 'ap'
          ? 'Setup AP active — pick your 2.4 GHz Wi-Fi to connect'
          : `Connected · LAN OTA ${data.ota_ready ? 'ready (namaa.local)' : 'waiting'}`;
      renderCloudOta(data.fw_version, data.cloud_ota);
      renderMemory(data.memory, data.fw_version, data.fs_version);

      if (data.wifi_mode === 'ap' && !autoOpenedAp) {
        autoOpenedAp = true;
        setWifiOpen(true);
      }
      dom.toast.textContent = '';

      if (typeof data.uptime_s === 'number') {
        appendLiveSample(data.uptime_s, data.dht);
        renderGraph();
      }
    } catch {
      dom.toast.textContent = 'Connection lost — retrying…';
    } finally {
      statusBusy = false;
    }
  }

  // Event wiring
  dom.dhtTile.addEventListener('click', () => setGraphOpen(!graphOpen));
  dom.closeGraphBtn.addEventListener('click', () => setGraphOpen(false));
  dom.tabControls.addEventListener('click', () => setActiveView('controls'));
  dom.tabPins.addEventListener('click', () => setActiveView('pins'));
  dom.tabLogs.addEventListener('click', () => setActiveView('logs'));
  dom.refreshLogsBtn.addEventListener('click', fetchLogs);
  dom.clearLogsBtn.addEventListener('click', clearLogs);
  dom.wifiSettingsBtn.addEventListener('click', () => setWifiOpen(!wifiOpen));
  dom.closeWifiBtn.addEventListener('click', () => setWifiOpen(false));
  dom.scanWifiBtn.addEventListener('click', scanWifi);
  dom.wifiForm.addEventListener('submit', onWifiSubmit);
  dom.checkOtaBtn.addEventListener('click', triggerCloudOtaCheck);
  dom.installOtaBtn.addEventListener('click', triggerCloudOtaInstall);
  dom.pumpSwitch.addEventListener('change', () => onRelayChange('pump', dom.pumpSwitch));

  dom.growSlider.addEventListener('pointerdown', () => { dragging.grow = true; });
  dom.fanSlider.addEventListener('pointerdown', () => { dragging.fan = true; });
  dom.fanFreqSlider.addEventListener('pointerdown', () => { dragging.fanFreq = true; });
  window.addEventListener('pointerup', () => {
    dragging.grow = false;
    dragging.fan = false;
    dragging.fanFreq = false;
  });

  dom.growSlider.addEventListener('input', () => {
    const pct = Number(dom.growSlider.value);
    renderGrowLed(pct);
    sendGrowLed(pct, false);
  });
  dom.growSlider.addEventListener('change', () => {
    dragging.grow = false;
    const pct = Number(dom.growSlider.value);
    renderGrowLed(pct);
    sendGrowLed(pct, true);
  });
  dom.presetBtns.forEach((btn) => {
    btn.addEventListener('click', () => {
      const pct = Number(btn.dataset.pct);
      renderGrowLed(pct);
      sendGrowLed(pct, true);
    });
  });

  dom.fanSlider.addEventListener('input', () => {
    const pct = Number(dom.fanSlider.value);
    renderFanPwm(pct);
    sendFanPwm(pct, false);
  });
  dom.fanSlider.addEventListener('change', () => {
    dragging.fan = false;
    const pct = Number(dom.fanSlider.value);
    renderFanPwm(pct);
    sendFanPwm(pct, true);
  });
  dom.fanFreqSlider.addEventListener('input', () => {
    const hz = Number(dom.fanFreqSlider.value);
    renderFanFreq(hz);
    sendFanFreq(hz, false);
  });
  dom.fanFreqSlider.addEventListener('change', () => {
    dragging.fanFreq = false;
    const hz = Number(dom.fanFreqSlider.value);
    renderFanFreq(hz);
    sendFanFreq(hz, true);
  });
  dom.fanModePwmBtn.addEventListener('click', () => sendFanMode(true));
  dom.fanModeDirectBtn.addEventListener('click', () => sendFanMode(false));
  dom.fanDirectSwitch.addEventListener('change', () => {
    const pct = dom.fanDirectSwitch.checked ? 100 : 0;
    renderFanPwm(pct);
    sendFanPwm(pct, true);
  });
  dom.fanPresetBtns.forEach((btn) => {
    btn.addEventListener('click', () => {
      const pct = Number(btn.dataset.pct);
      renderFanPwm(pct);
      sendFanPwm(pct, true);
    });
  });

  dom.segBtns.forEach((btn) => {
    btn.addEventListener('click', () => {
      seriesMode = btn.dataset.series || 'both';
      dom.segBtns.forEach((b) => b.classList.toggle('active', b === btn));
      renderGraph();
    });
  });

  dom.zoomFitBtn.addEventListener('click', () => {
    zoomFit = !zoomFit;
    dom.zoomFitBtn.setAttribute('aria-pressed', String(zoomFit));
    renderGraph();
  });

  dom.logFilterBtns.forEach((btn) => {
    btn.addEventListener('click', () => {
      logFilter = btn.dataset.cat || 'all';
      dom.logFilterBtns.forEach((b) => b.classList.toggle('active', b === btn));
      renderLogList();
    });
  });

  window.addEventListener('resize', renderGraph);

  fetchStatus();
  setInterval(fetchStatus, POLL_INTERVAL_MS);
})();
