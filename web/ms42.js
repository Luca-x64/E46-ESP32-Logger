"use strict";

function ingest(state, response, historyMs) {
  if (state.boot !== response.boot) {
    state.boot = response.boot;
    state.after = 0;
    state.samples = [];
  }
  for (const sample of response.samples) {
    if (sample.seq <= state.after) continue;
    state.samples.push(sample);
    state.after = sample.seq;
  }
  prune(state, response.now, historyMs);
}

function prune(state, now, historyMs) {
  const first = state.samples.findIndex(sample => now - sample.at <= historyMs);
  if (first === -1) state.samples.length = 0;
  else if (first) state.samples.splice(0, first);
}

function currentSample(response, now, staleMs) {
  return response?.latest && now - response.latest.at < staleMs ? response.latest : null;
}

function duration(ms) {
  const seconds = Math.floor(ms / 1000);
  return [Math.floor(seconds / 3600), Math.floor(seconds / 60) % 60, seconds % 60]
    .map(value => String(value).padStart(2, "0")).join(":");
}

function drawChart(canvas, samples, series, start, end, staleMs) {
  const width = canvas.clientWidth;
  const height = canvas.clientHeight;
  if (!width || !height) return;
  const dpr = Math.min(globalThis.devicePixelRatio || 1, 2);
  canvas.width = Math.round(width * dpr);
  canvas.height = Math.round(height * dpr);
  const ctx = canvas.getContext("2d");
  ctx.scale(dpr, dpr);
  const left = 42, right = width - 10, top = 12, bottom = height - 28;
  let low = Infinity, high = -Infinity;
  for (const sample of samples) {
    for (const entry of series) {
      const value = sample.v[entry.index];
      if (!Number.isFinite(value)) continue;
      low = Math.min(low, value);
      high = Math.max(high, value);
    }
  }
  const span = Math.max(high - low, 15);
  const step = span > 85 ? 40 : span > 35 ? 20 : 10;
  low = Number.isFinite(low) ? Math.floor((low - 2) / step) * step : 0;
  high = Number.isFinite(high) ? Math.max(low + 2 * step, Math.ceil((high + 2) / step) * step) : 120;
  const x = time => left + (time - start) / Math.max(end - start, 1) * (right - left);
  const y = value => bottom - (value - low) / (high - low) * (bottom - top);
  ctx.font = "11px system-ui";
  ctx.fillStyle = "#b3c1c9";
  ctx.strokeStyle = "#34424a";
  for (let value = low; value <= high; value += step) {
    const py = y(value);
    ctx.beginPath();
    ctx.moveTo(left, py);
    ctx.lineTo(right, py);
    ctx.stroke();
    ctx.fillText(value + "°", 3, py + 4);
  }
  for (let i = 0; i <= 2; i++) {
    const seconds = Math.round((end - start) * i / 2000);
    const label = Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0");
    ctx.textAlign = ["left", "center", "right"][i];
    ctx.fillText(label, left + (right - left) * i / 2, height - 6);
  }

  ctx.save();
  ctx.beginPath();
  ctx.rect(left, top - 3, right - left + 3, bottom - top + 6);
  ctx.clip();
  ctx.lineWidth = 2;
  for (const {index, color} of series) {
    ctx.strokeStyle = color;
    ctx.fillStyle = color;
    ctx.beginPath();
    let previous = null;
    for (const sample of samples) {
      const value = sample.v[index];
      if (!Number.isFinite(value)) { previous = null; continue; }
      const px = x(sample.at), py = y(value);
      const connected = previous && sample.at - previous.at < staleMs && sample.run === previous.run &&
        (sample.seq === undefined || sample.seq === previous.seq + 1);
      if (connected) ctx.lineTo(px, py);
      else {
        ctx.fillRect(px - 1, py - 1, 3, 3);
        ctx.moveTo(px, py);
      }
      previous = sample;
    }
    ctx.stroke();
  }
  ctx.restore();
}

function escapeHtml(value) {
  return String(value).replace(/[&<>"']/g, char => ({
    "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;"
  })[char]);
}

function csv(trip, fields, samples) {
  const rows = [["elapsed_ms", "trip_id", "trip_duration_ms", "trip_status", ...fields.map(field => field.key), "raw_hex"].join(",")];
  for (const sample of samples) {
    rows.push([sample.at, trip.id, trip.duration, trip.complete ? "complete" : "interrupted",
      ...sample.v.map(value => value ?? ""), sample.raw].join(","));
  }
  return new Blob(["\uFEFF", rows.join("\r\n") + "\r\n"], {type: "text/csv;charset=utf-8"});
}

function report(trip, fields, samples, series, staleMs) {
  const title = "Viaggio " + trip.id;
  const summary = duration(trip.duration) + " · " + samples.length + " campioni · " +
    (trip.complete ? "Concluso" : "Interrotto") + " · " + trip.parts + (trip.parts === 1 ? " parte" : " parti");
  const payload = JSON.stringify({trip, fields, samples, series, staleMs}).replace(/</g, "\\u003c");
  const legend = series.map(item => escapeHtml(item.label)).join(" · ");
  const columns = fields.map(field => escapeHtml(field.label + (field.unit ? " (" + field.unit + ")" : "") +
    (field.note ? " · " + field.note : "")));
  const markup = [
    '<!doctype html><html lang="it"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">',
    "<title>" + escapeHtml(title) + " · E46 Monitor</title>",
    '<style>html{color-scheme:dark;background:#10161b;color:#f2f4f5;font:15px system-ui}main{max-width:960px;margin:auto;padding:12px}',
    'canvas{width:100%;height:260px;display:block}p,small{color:#b3c1c9}summary{cursor:pointer;padding:12px 0}',
    '.table{overflow:auto}table{border-collapse:collapse;font-variant-numeric:tabular-nums;white-space:nowrap}',
    'th,td{border-bottom:1px solid #34424a;padding:8px;text-align:left}button{min-height:44px;margin-right:8px}</style>',
    "<main><h1>" + escapeHtml(title) + "</h1><p>" + escapeHtml(summary) + "</p>",
    '<h2>Temperature</h2><canvas id="chart" role="img" aria-label="Temperature del viaggio"></canvas><p>' + legend + "</p>",
    '<details><summary>Campioni registrati</summary><button id="prev">Precedenti</button><button id="next">Successivi</button><p id="range"></p>',
    '<div class="table"><table><thead><tr><th>Tempo (s)</th>' + columns.map(label => "<th>" + label + "</th>").join("") +
      '<th>Frame grezzo</th></tr></thead><tbody id="rows"></tbody></table></div></details></main>',
    '<script id="data" type="application/json">' + payload + "</script>",
    "<script>" + drawChart.toString() + "\n(" + offlineReport.toString() + ")();</script></html>"
  ];
  return new Blob(markup, {type: "text/html;charset=utf-8"});
}

function offlineReport() {
  const {trip, samples, series, staleMs} = JSON.parse(document.getElementById("data").textContent);
  const chart = document.getElementById("chart");
  const render = () => drawChart(chart, samples, series, 0, trip.duration, staleMs);
  new ResizeObserver(render).observe(chart);
  let offset = 0;
  const previous = document.getElementById("prev");
  const next = document.getElementById("next");
  function table() {
    const rows = document.getElementById("rows");
    rows.replaceChildren();
    const end = Math.min(offset + 50, samples.length);
    for (const sample of samples.slice(offset, end)) {
      const row = rows.insertRow();
      for (const value of [(sample.at / 1000).toFixed(3), ...sample.v, sample.raw])
        row.insertCell().textContent = value ?? "—";
    }
    previous.disabled = offset === 0;
    next.disabled = end === samples.length;
    document.getElementById("range").textContent = samples.length ? (offset + 1) + "–" + end + " / " + samples.length : "Nessun campione";
  }
  previous.onclick = () => { offset -= 50; table(); };
  next.onclick = () => { offset += 50; table(); };
  table();
}

function dashboard() {
  const $ = id => document.getElementById(id);
  const make = (tag, className = "", text = "") => {
    const element = document.createElement(tag);
    element.className = className;
    element.textContent = text;
    return element;
  };
  const refs = [];
  const diagnostics = [
    ["reads", "Richieste ECU"], ["validFrames", "Frame validi"],
    ["rx", "FTDI RX · byte"], ["tx", "FTDI TX · byte"], ["lineErrors", "Errori di linea"],
    ["malformed", "Pacchetti non validi"], ["dropped", "Byte scartati"]
  ];
  const ring = {boot: "", after: 0, samples: []};
  const temperatures = ["oil_candidate_c", "coolant_c", "radiator_candidate_c", "intake_c"];
  const stateLabels = {
    idle: "In attesa di Avvia", running: "Acquisizione ECU attiva", stopping: "In attesa dell’ultima risposta ECU",
    stopped: "Acquisizione ferma", limit: "Acquisizione completata", connecting: "Connessione al cavo FTDI",
    disconnected: "Cavo FTDI non pronto", fault: "Collegamento ECU interrotto"
  };
  const faultLabels = {
    transport_lost: "Cavo scollegato", transport_counters: "Errore del trasporto USB",
    write_not_accepted: "Invio non accettato"
  };
  const storageIssues = {
    archive_full: "Archivio pieno", mount_failed: "LittleFS non disponibile", queue_full: "Scrittura troppo lenta",
    mount_pending: "Archivio in preparazione", previous_trip_closing: "Chiusura del viaggio precedente in corso",
    recorder_unavailable: "Registratore non disponibile"
  };
  const oledLabels = {disabled: "Disabilitato", probing: "Ricerca indirizzo I²C",
    no_response: "Nessuna risposta I²C", bus_init_failed: "Avvio del bus I²C fallito",
    initializing: "Inizializzazione", transfer_failed: "Errore durante l’invio all’OLED",
    ready: "Comandi accettati", testing: "Test pixel in corso"};
  const number = new Intl.NumberFormat("it-IT");
  const decimals = new Map();
  let config, series = [], response, receivedAt = 0, connected = false, inCommand = false;
  let listBusy = false, reloadList = false, detailVersion = 0, selected = null, before = "", visible = "live";
  let displayed = null;
  let sendingFirmware = false, firmwareBoot = "", firmwareDeadline = 0;
  const otaErrors = {
    invalid_ota_key: "Chiave OTA errata.",
    invalid_session: "La sessione è cambiata. Riprova dopo la riconnessione.",
    monitor_busy: "Premi Stop e attendi la fine del salvataggio prima di riprovare.",
    invalid_image: "File firmware non valido o incompleto.",
    invalid_image_size: "Dimensione del file incompatibile con la partizione OTA.",
    wrong_firmware: "Scegli una build esp32s3-ms42-wifi che includa l’OTA.",
    upload_interrupted: "Trasferimento interrotto. Controlla la connessione e riprova.",
    ota_write_failed: "Scrittura sulla scheda fallita.",
    ota_activation_failed: "Selezione del nuovo firmware fallita.",
    ota_unavailable: "Aggiornamento OTA non disponibile."
  };

  async function api(path, options = {}) {
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 4200);
    try {
      const res = await fetch(path, {...options, cache: "no-store", signal: controller.signal});
      const data = await res.json();
      if (!res.ok) throw Object.assign(new Error(data.error || res.statusText), {status: res.status});
      return data;
    } finally {
      clearTimeout(timeout);
    }
  }

  function legend(id) {
    $(id).replaceChildren(...series.map(item => make("span", item.className, item.label)));
  }

  function measurement(index, container, headline = false) {
    const field = config.fields[index];
    const block = make("div", headline ? "measurement instrument" : "measurement");
    const output = make("output");
    output.setAttribute("aria-live", "off");
    const value = make("span", "", "—");
    output.append(value);
    if (field.unit) output.append(" ", make("span", "unit", field.unit === "C" ? "°C" : field.unit));
    block.append(make("span", "label", field.label), output);
    if (field.note) block.append(make("small", "", field.note));
    container.append(block);
    refs.push({index, value});
  }

  function setup(data) {
    config = data;
    $("firmware").hidden = !data.otaMaxBytes;
    $("oled-bench").hidden = !data.oledBench;
    refs.length = 0;
    for (const id of ["instruments", "temperatures", "pages", "diagnostics"]) $(id).replaceChildren();
    const index = key => data.fields.findIndex(field => field.key === key);
    displayed = null;
    for (const key of ["rpm", "speed_kph", "gear"]) measurement(index(key), $("instruments"), true);
    for (const key of temperatures) measurement(index(key), $("temperatures"));
    series = temperatures.slice(0, 3).map((key, i) => {
      const field = data.fields[index(key)];
      return {
        index: index(key), color: ["#f7bd70", "#75d7bc", "#a3b8ff"][i],
        className: ["oil", "engine", "radiator"][i],
        label: field.label + (field.note ? " · " + field.note : "")
      };
    });
    for (const page of data.pages) {
      if (page.id === "temperature" && page.fields.every(field => temperatures.includes(data.fields[field].key))) continue;
      const section = make("section", "card page");
      const values = make("div", "measurements " + page.layout);
      section.append(make("h2", "", page.title), values);
      for (const field of page.fields) measurement(field, values);
      $("pages").append(section);
    }
    for (const [key, title] of diagnostics) {
      const value = make("dd", "", "—");
      value.id = "diag-" + key;
      $("diagnostics").append(make("dt", "", title), value);
    }
    const oled = make("dd", "", "—");
    oled.id = "diag-oled";
    $("diagnostics").append(make("dt", "", "OLED SSD1309"), oled);
    legend("live-legend");
    legend("trip-legend");
    $("retention").textContent = "Vengono rimossi prima i viaggi conclusi più vecchi, poi quelli interrotti. I viaggi oltre " +
      (data.partMs / 3600000) + " ore sono divisi in parti.";
  }

  function now() {
    return response ? response.now + Math.max(0, performance.now() - receivedAt) : 0;
  }

  function refresh() {
    if (!config) return;
    const clock = now();
    const sample = currentSample(response, clock, config.staleMs);
    if (sample !== displayed) {
      displayed = sample;
      for (const {index, value} of refs) {
        const reading = sample?.v[index];
        const places = config.fields[index].decimals;
        if (!decimals.has(places)) decimals.set(places, new Intl.NumberFormat("it-IT", {
          minimumFractionDigits: places, maximumFractionDigits: places
        }));
        value.textContent = Number.isFinite(reading) ? decimals.get(places).format(reading) : "—";
      }
    }
    if (!response) return;
    const reason = response.state === "fault" && response.reason !== "none"
      ? " · " + (faultLabels[response.reason] || response.reason) : "";
    $("ecu-state").textContent = connected ? (stateLabels[response.state] || response.state) + reason
      : "Telefono scollegato dalla scheda";
    const recovery = {enumerating: "Ricerca cavo USB", ftdi: "Riconfigurazione FTDI",
      usb_host: "Riavvio USB Host", ecu_retry: "Attesa centralina",
      exhausted: "Riavvii automatici esauriti", restarting: "Riavvio monitor"};
    const phase = recovery[response.recovery];
    $("recovery-state").textContent = connected && phase ? [
      phase,
      response.recoveryAttempt ? "Tentativo " + response.recoveryAttempt : "",
      response.recoveryWaitMs ? Math.ceil(response.recoveryWaitMs / 1000) + " s" : "",
      response.restartWaitMs ? "Riavvio automatico tra " + Math.ceil(response.restartWaitMs / 1000) + " s" : ""
    ].filter(Boolean).join(" · ") : "";
    refreshFirmware();
    const controlsBusy = inCommand || sendingFirmware || Boolean(firmwareBoot) || Boolean(config.oledBench);
    for (const action of ["retry", "restart"]) $(action).disabled = !connected || controlsBusy;
    const error = response.storageError;
    $("recording-state").textContent = error ? "Salvataggio fermo · " + (storageIssues[error] || error)
      : ({pending: "Registrazione in attesa del primo campione", recording: "Viaggio in registrazione",
          closing: "Chiusura del viaggio…", initializing: "Archivio in preparazione"})[response.recording] || "";
    $("start").disabled = !connected || controlsBusy || !response.ready || response.running || response.waiting ||
      response.locked || response.recording === "initializing";
    $("stop").disabled = !connected || controlsBusy || response.state === "stopping" ||
      !(response.running || response.waiting);
    for (const [key] of diagnostics) $("diag-" + key).textContent = number.format(response[key]);
    const oled = connected ? response.oled : null;
    $("oled-test").hidden = !oled || oled.state === "disabled" || Boolean(config.oledBench);
    $("oled-test").disabled = controlsBusy || oled?.state !== "ready";
    $("diag-oled").textContent = oled ? [
      oledLabels[oled.state] || oled.state,
      oled.scl !== null ? "SCL " + oled.scl + " / SDA " + oled.sda : "",
      oled.address ? "0x" + oled.address.toString(16).toUpperCase() : "",
      oled.wireError ? "Errore Wire " + oled.wireError : "",
      ({all_pixels: "Tutti i pixel", stripes: "Righe verticali", checkerboard: "Scacchiera"})[oled.pattern] || ""
    ].filter(Boolean).join(" · ") : "—";
    showStorage(response.used);
    prune(ring, clock, config.historyMs);
    if (visible === "live") {
      $("live-empty").hidden = ring.samples.length > 0;
      drawChart($("live-chart"), ring.samples, series, clock - config.historyMs, clock, config.staleMs);
    }
  }

  function showStorage(used) {
    const asMiB = bytes => (bytes / (1024 * 1024)).toLocaleString("it-IT", {maximumFractionDigits: 2}) + " MiB";
    $("storage").textContent = asMiB(used) + " utilizzati su " + asMiB(config.archiveLimit);
  }

  let pollTask = null;
  function poll() {
    if (pollTask) return pollTask;
    pollTask = (async () => {
      try {
        if (!config) setup(await api("/api/config"));
        let next;
        do {
          const requestAt = performance.now();
          next = await api("/api/live?boot=" + encodeURIComponent(ring.boot) + "&after=" + ring.after);
          if (ring.boot && ring.boot !== next.boot) {
            setup(await api("/api/config"));
            if (visible === "trips") resetTrips();
          }
          ingest(ring, next, config.historyMs);
          const closed = response?.recording === "closing" || response?.recording === "recording";
          response = next;
          receivedAt = (requestAt + performance.now()) / 2;
          const reconnected = !connected;
          connected = true;
          if (visible === "trips" && (reconnected || (closed && next.recording === "idle"))) loadTrips(true);
        } while (next.more);
      } catch {
        connected = false;
        if (!response) $("ecu-state").textContent = "Connessione alla scheda in attesa";
      } finally {
        refresh();
      }
    })().finally(() => { pollTask = null; });
    return pollTask;
  }

  async function command(action) {
    inCommand = true;
    $("command-state").hidden = true;
    refresh();
    try {
      const result = await api("/api/" + action, {method: "POST", headers: {"X-E46-Token": config.token}});
      if (result.accepted !== true) throw new Error("confirmation_pending");
    } catch (error) {
      const message = error.status === 409 ? "Comando rifiutato dalla scheda. Controlla lo stato ECU e riprova."
        : "Conferma non ricevuta. Controlla lo stato ECU.";
      $("command-state").textContent = message;
      $("command-state").hidden = false;
      if (error.status === 403) {
        try { setup(await api("/api/config")); } catch { /* Poll reconnects. */ }
      }
    } finally {
      await poll();
      inCommand = false;
      refresh();
    }
  }

  function firmwareMessage(text) {
    $("ota-message").textContent = text;
    $("ota-message").hidden = !text;
  }

  function refreshFirmware() {
    if (firmwareBoot && connected && response.boot !== firmwareBoot) {
      firmwareBoot = "";
      firmwareMessage("Monitor riavviato. Ricarica la pagina per usare il nuovo firmware.");
    } else if (firmwareBoot && performance.now() >= firmwareDeadline) {
      firmwareBoot = "";
      firmwareMessage("Monitor in attesa. Ricollegati a E46-Monitor e ricarica la pagina.");
    }
    const recording = ["initializing", "pending", "recording", "closing"].includes(response.recording);
    const canUpload = connected && !response.running && !response.waiting &&
      !recording && response.recovery !== "restarting";
    const busy = sendingFirmware || Boolean(firmwareBoot);
    $("ota-submit").disabled = !canUpload || busy || inCommand;
    $("ota-image").disabled = busy;
    $("ota-key").disabled = busy;
    $("ota-ready").textContent = connected && !canUpload && !busy
      ? "Premi Stop e attendi la fine del salvataggio." : "";
  }

  function sendFirmware(file, key) {
    return new Promise((resolve, reject) => {
      const request = new XMLHttpRequest();
      request.open("POST", "/api/firmware");
      request.responseType = "json";
      request.timeout = 100000;
      request.setRequestHeader("Content-Type", "application/octet-stream");
      request.setRequestHeader("X-E46-Token", config.token);
      request.setRequestHeader("X-E46-OTA-Key", key);
      request.upload.onprogress = event => {
        if (event.lengthComputable) $("ota-progress").value = 100 * event.loaded / event.total;
      };
      request.onload = () => {
        if (request.status === 200 && request.response?.accepted === true) resolve();
        else reject(new Error(otaErrors[request.response?.error] || "Aggiornamento rifiutato dalla scheda."));
      };
      request.onerror = request.ontimeout = () => reject(new Error(
        "Conferma non ricevuta. Ricollegati a E46-Monitor e verifica se il monitor si è riavviato."));
      request.send(file);
    });
  }

  async function uploadFirmware(event) {
    event.preventDefault();
    if ($("ota-submit").disabled) return;
    const file = $("ota-image").files[0];
    const key = $("ota-key").value.trim();
    if (!file || !file.name.toLowerCase().endsWith(".bin") || !file.size || file.size > config.otaMaxBytes) {
      firmwareMessage("Seleziona un file firmware.bin compatibile.");
      return;
    }
    if (!window.confirm("Installare il firmware e riavviare il monitor?")) return;
    const previousBoot = ring.boot;
    sendingFirmware = true;
    $("ota-progress").value = 0;
    $("ota-progress").hidden = false;
    firmwareMessage("Invio e verifica del firmware in corso…");
    refresh();
    try {
      await sendFirmware(file, key);
      firmwareBoot = previousBoot;
      firmwareDeadline = performance.now() + 60000;
      $("ota-form").reset();
      firmwareMessage("Firmware verificato. Riavvio in corso…");
    } catch (error) {
      firmwareMessage(error.message);
    } finally {
      $("ota-key").value = "";
      $("ota-progress").hidden = true;
      sendingFirmware = false;
      refresh();
    }
  }

  async function loadTrips(reset = false) {
    if (!config) return;
    if (listBusy) {
      reloadList ||= reset;
      return;
    }
    listBusy = true;
    if (reset) {
      before = "";
      $("trip-list").replaceChildren();
    }
    $("more-trips").hidden = true;
    $("archive-state").textContent = "Caricamento archivio…";
    try {
      const result = await api("/api/trips?before=" + before);
      showStorage(result.used);
      for (const trip of result.trips) {
        const item = make("li");
        const button = make("button");
        button.append(make("span", "", "Viaggio " + trip.id),
          make("small", "", duration(trip.duration) + " · " + (trip.complete ? "Concluso" : "Interrotto")));
        button.onclick = () => openTrip(trip);
        item.append(button);
        $("trip-list").append(item);
        before = trip.id;
      }
      $("archive-state").textContent = $("trip-list").children.length ? "" : "Nessun viaggio salvato";
      $("more-trips").hidden = !result.more;
      $("more-trips").textContent = "Mostra altri viaggi";
    } catch {
      $("archive-state").textContent = "Archivio temporaneamente non disponibile";
      $("more-trips").hidden = false;
      $("more-trips").textContent = "Riprova";
    } finally {
      listBusy = false;
      if (reloadList) {
        reloadList = false;
        loadTrips(true);
      }
    }
  }

  function resetTrips() {
    detailVersion++;
    selected = null;
    $("trip-detail").hidden = true;
    loadTrips(true);
  }

  function tripChart() {
    if (selected && visible === "trips")
      drawChart($("trip-chart"), selected.samples, series, 0, selected.trip.duration, config.staleMs);
  }

  async function openTrip(trip) {
    const version = ++detailVersion;
    selected = null;
    $("trip-detail").hidden = false;
    $("trip-title").textContent = "Viaggio " + trip.id;
    $("trip-summary").textContent = duration(trip.duration) + " · " +
      (trip.complete ? "Concluso" : "Interrotto") + " · " + trip.parts + (trip.parts === 1 ? " parte" : " parti");
    $("csv").disabled = $("report").disabled = true;
    const canvas = $("trip-chart");
    canvas.getContext("2d").clearRect(0, 0, canvas.width, canvas.height);
    $("trip-state").textContent = "Caricamento campioni…";
    $("trip-detail").scrollIntoView({block: "nearest"});
    const samples = [];
    try {
      do {
        const batch = await api("/api/trip?id=" + trip.id + "&offset=" + samples.length);
        if (version !== detailVersion) return;
        if (batch.offset !== samples.length || batch.total !== trip.count ||
            (!batch.samples.length && samples.length < trip.count))
          throw new Error("L’archivio è cambiato durante la lettura");
        samples.push(...batch.samples);
        $("trip-state").textContent = number.format(samples.length) + " / " + number.format(trip.count) + " campioni";
      } while (samples.length < trip.count);
      selected = {trip, samples};
      $("csv").disabled = $("report").disabled = false;
      $("trip-state").textContent = number.format(samples.length) + " campioni";
      tripChart();
    } catch (error) {
      if (version === detailVersion) $("trip-state").textContent = error.status === 404
        ? "Viaggio rimosso dall’archivio" : "Lettura interrotta. Seleziona di nuovo il viaggio.";
    }
  }

  function save(extension, blob) {
    const link = make("a");
    const url = URL.createObjectURL(blob);
    link.href = url;
    link.download = "e46-viaggio-" + selected.trip.id + "." + extension;
    document.body.append(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 30000);
  }

  function show(view) {
    visible = view;
    for (const id of ["live", "trips"]) {
      $(id).hidden = id !== view;
      $("show-" + id).setAttribute("aria-pressed", String(id === view));
    }
    if (view === "trips") resetTrips();
    else refresh();
  }

  $("show-live").onclick = () => show("live");
  $("show-trips").onclick = () => show("trips");
  $("start").onclick = () => command("start");
  $("stop").onclick = () => command("stop");
  $("retry").onclick = () => command("retry");
  $("restart").onclick = () => {
    if (window.confirm("Riavviare il monitor? Il viaggio in corso verrà chiuso.")) command("restart");
  };
  $("oled-test").onclick = () => command("oled-test");
  $("ota-form").onsubmit = uploadFirmware;
  $("more-trips").onclick = () => loadTrips(!before);
  $("csv").onclick = () => { if (selected) save("csv", csv(selected.trip, config.fields, selected.samples)); };
  $("report").onclick = () => {
    if (selected) save("html", report(selected.trip, config.fields, selected.samples, series, config.staleMs));
  };
  new ResizeObserver(tripChart).observe($("trip-chart"));
  async function cycle() {
    if (!sendingFirmware) await poll();
    if (!sendingFirmware && !firmwareBoot && visible === "trips" && config &&
        !$("trip-list").children.length && !$("archive-state").textContent)
      loadTrips(true);
    setTimeout(cycle, 1000);
  }
  setInterval(refresh, 500);
  cycle();
}

if (typeof module !== "undefined") module.exports = {ingest, prune, currentSample, duration, csv, report, drawChart};
else dashboard();
