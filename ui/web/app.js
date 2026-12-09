// Sketch-O-Tron browser interface.
// Talks to the device only through the documented local API (/api/v1) and a
// status WebSocket. It never generates motor commands: conversion, path
// planning, validation and execution all happen on the device.
'use strict';
const API = '/api/v1';
const $ = (id) => document.getElementById(id);
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({'&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;'}[c]));
const session = (() => {
  let s = sessionStorage.getItem('sot-session');
  if (!s) { s = 's' + Math.random().toString(36).slice(2, 12); sessionStorage.setItem('sot-session', s); }
  return s;
})();
const state = {status: null, device: null, schema: null, profiles: [], ws: null, view: 'dashboard', mode: 'after', path: null, pathDims: [560, 400], settings: null, wsRev: -1, noticeSeq: -1};

// ---- one request at a time -----------------------------------------------------------------
// The device answers one request at a time and holds each answer in memory
// until it is sent. A page that asks for several things at once (the lists,
// the workspace and the settings when it opens, on a browser's six
// connections) has all those answers in the device's memory together: on the
// board the page's opening took the free memory to 2 KB and the job list was
// refused (REQ-CHAT-20261206-014). So every request of this page waits its
// turn here, the pictures included; what the person asked for (anything that
// is not a GET) goes before what the page loads for itself, and the
// thumbnails come last: they are read from the memory card, whose buffers
// (19 KB with the libraries the firmware is built with today) are then
// held for seconds, and with those taken the board had no memory left for
// a list still on its way (the history was refused at the page's opening).
//
// While the device prepares a picture it needs its memory for that: with
// those libraries the artwork list (10 KB in one block) was refused three
// times during a line drawing and the page said "Not enough memory to serve
// this request" although nothing was wrong, and what the list took before
// it was refused was taken from the picture. So what the page loads for
// itself waits until the status says the picture is done (onStatus goes on
// with the line). What the person asked for does not wait, and neither does
// the status asked for when the WebSocket is down: that is how the page
// learns that the picture is done.
const line = {busy: false, first: [], rest: [], last: []};
let holdUntil = 0;   // a conversion was accepted a moment ago: the status has not said so yet
const preparing = () => !!(state.status && state.status.workspace.processing) || Date.now() < holdUntil;
function inTurn(fn, when) {
  return new Promise((res, rej) => { (line[when] || line.rest).push({fn, res, rej}); turn(); });
}
async function turn() {
  if (line.busy) return;
  const t = line.first.shift() || (preparing() ? null : line.rest.shift() || line.last.shift());
  if (!t) return;
  line.busy = true;
  try { t.res(await t.fn()); } catch (e) { t.rej(e); }
  line.busy = false;
  turn();
}
// An answer that does not come in 30 s is given up, so that one lost answer
// cannot hold every request behind it.
// "No memory for this at the moment" (507) to something the page reads for
// itself is not the person's business yet: what the device was sending has
// gone a moment later. The page waits, with the line standing still, and
// asks again, twice at most; only then is the device's message shown. A
// command (anything that is not a GET) is never sent twice.
// The device can also run out of memory after it has begun to answer: the
// status says success and the body stops short, or the connection is closed
// with no answer at all (docs/KNOWN_LIMITATIONS.md). For the page that is the same as a 507: a GET is
// asked again, and what is shown in the end is a sentence about the device.
// An answer is never handed on half read: whoever asked gets what was asked
// for, or an error (the artwork list read `.artworks` of nothing and the
// page showed the script's own error, REQ-AUTO-20261208-001). The status is
// not asked again when the connection fails: it is asked for all the time,
// and its failing is how the page learns that the device is gone.
const kAgainMs = [800, 1600];
const kNoAnswer = 'The device did not answer';
const kCutShort = 'The device could not finish its answer';
const kClosed = 'The connection to the device was lost';   // closed by the device with no answer, or not made at all
const pause = (ms) => new Promise((res) => setTimeout(res, ms));
function api(method, path, body, raw) {
  return inTurn(async () => {
    for (let again = 0; ; again++) {
      const stop = new AbortController();
      const timer = setTimeout(() => stop.abort(), 30000);
      try {
        const opt = {method, headers: {'X-SOT-Session': session}, signal: stop.signal};
        if (body !== undefined) opt.body = (body instanceof Blob || body instanceof ArrayBuffer) ? body : JSON.stringify(body);
        let r = null, lost = kCutShort;   // lost: why there is no answer to hand on, if there is none
        try { r = await fetch(API + path, opt); } catch (e) {
          if (stop.signal.aborted) throw new Error(kNoAnswer);
          lost = kClosed;
        }
        if (r && raw && r.ok) {
          // Read to its end before the next request is sent.
          const type = r.headers.get('Content-Type') || '';
          let buf = null;
          try { buf = await r.arrayBuffer(); } catch (e) { if (stop.signal.aborted) throw new Error(kNoAnswer); }
          if (buf) return {arrayBuffer: async () => buf, blob: async () => new Blob([buf], {type})};
        } else if (r) {
          let j = null;
          try { j = JSON.parse(await r.text()); } catch (e) { if (stop.signal.aborted) throw new Error(kNoAnswer); /* cut short, or not JSON */ }
          if (r.status === 507 && method === 'GET' && again < kAgainMs.length) {
            await pause(kAgainMs[again]);
            continue;
          }
          if (!r.ok) throw new Error(j && j.error ? j.error.message : 'Request failed (' + r.status + ')');
          if (j !== null) return j;
        }
        // Success was announced and the answer is not there, or nothing came at all.
        if (method === 'GET' && again < kAgainMs.length && !(lost === kClosed && path === '/status')) {
          await pause(kAgainMs[again]);
          continue;
        }
        throw new Error(lost + (method === 'GET' ? '. Try again.' : '. Look whether it was done before asking again.'));
      } finally { clearTimeout(timer); }
    }
  }, method !== 'GET' || path === '/status' ? 'first' : 'rest');
}
function notify(text, level) {
  const n = $('notice');
  n.textContent = text;
  n.className = 'notice ' + (level || 'warn');
  clearTimeout(notify.t);
  notify.t = setTimeout(() => n.classList.add('hidden'), 6000);
}
const run = (fn) => async (...a) => { try { await fn(...a); } catch (e) { notify(e.message, 'error'); } };
const dur = (s) => { s = Math.round(s || 0); return s >= 3600 ? Math.floor(s / 3600) + 'h ' + Math.floor(s % 3600 / 60) + 'm' : s >= 60 ? Math.floor(s / 60) + 'm ' + (s % 60) + 's' : s + 's'; };
const bytes = (b) => b >= 1048576 ? (b / 1048576).toFixed(1) + ' MB' : b >= 1024 ? (b / 1024).toFixed(1) + ' KB' : b + ' B';
const kv = (pairs) => pairs.map(([k, v]) => '<div class="k">' + esc(k) + '</div><div>' + esc(v) + '</div>').join('');

// ---- pictures from the device: one at a time, and none during a conversion -----------------
// A browser asks for all the pictures of a page at once, on six connections.
// The device has room for one answer at a time: the artwork list's 32
// thumbnails took 46 KB of its 81 KB free within three seconds of the page
// opening, and left its memory in pieces for the rest of the session
// (REQ-CHAT-20261206-014). So every picture is asked for through this queue,
// one after another and each in its turn among the page's other requests
// (inTurn), and none while the device prepares a picture (it needs
// its memory for that; the queue goes on with the status that ends it).
const pics = {queue: [], busy: false};
function later(task) { pics.queue.push(task); nextPic(); }
async function nextPic() {
  if (pics.busy || (state.status && state.status.workspace.processing)) return;
  const task = pics.queue.shift();
  if (!task) return;
  pics.busy = true;
  try { await task(); } catch (e) { /* that picture stays empty */ }
  pics.busy = false;
  nextPic();
}
// <img data-src> in markup just written: fetched in turn. A picture that is
// not answered in 20 s is given up, so that one lost answer cannot hold the rest.
function loadPics(root) {
  root.querySelectorAll('img[data-src]').forEach((el) => {
    const src = el.dataset.src;
    el.removeAttribute('data-src');
    later(() => inTurn(() => new Promise((res) => {
      if (!el.isConnected) return res();
      const t = setTimeout(res, 20000);
      el.onload = el.onerror = () => { clearTimeout(t); res(); };
      el.src = src;
    }), 'last'));
  });
}

// ---- live status: WebSocket with polling fallback -----------------------------------------
function connect() {
  let ws;
  try { ws = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/ws'); } catch (e) { return; }
  state.ws = ws;
  ws.onmessage = (ev) => { try { onStatus(JSON.parse(ev.data)); } catch (e) { /* ignore */ } };
  ws.onclose = () => { state.ws = null; setConn(false); setTimeout(connect, 2000); };
}
async function poll() {
  // The device does not need this page: if the link drops we simply ask again later.
  if (!state.ws || state.ws.readyState !== 1 || !state.status) {
    try { onStatus(await api('GET', '/status')); } catch (e) { setConn(false); }
  }
  setTimeout(poll, 1500);
}
function setConn(ok) { $('conn').textContent = ok ? 'connected' : 'disconnected'; $('conn').className = 'pill ' + (ok ? 'ok' : 'off'); }

function onStatus(s) {
  const first = !state.status;
  const wsRev = s.workspace.revision + ':' + s.workspace.processing;
  state.status = s;
  setConn(true);
  const fault = s.motion.state === 'fault' || s.job.state === 'fault';
  $('machine').textContent = fault ? 'FAULT' : !s.motion.available ? 'no motors' : s.motion.simulated ? 'demo (simulated motors)' : s.motion.state;
  $('machine').className = 'pill ' + (fault ? 'off' : s.motion.available ? 'ok' : 'warn');
  const mine = s.control.owner === 'browser' && state.mine;
  $('ctl').textContent = 'control: ' + (mine ? 'this browser' : s.control.owner);
  $('ctl').className = 'pill ' + (mine ? 'ok' : '');
  if (s.control.owner !== 'browser') state.mine = false;
  if (s.notice.seq !== state.noticeSeq) {
    if (state.noticeSeq !== -1 && s.notice.text) notify(s.notice.text, s.notice.level === 'error' ? 'error' : s.notice.level === 'warn' ? 'warn' : 'info');
    state.noticeSeq = s.notice.seq;
  }
  renderDashboard();
  renderJob();
  renderPosition();
  nextPic();
  turn();   // what waited for a picture to be done
  $('progress').classList.toggle('hidden', !s.workspace.processing);
  $('progress').firstElementChild.style.width = s.workspace.percent + '%';
  $('doCancel').classList.toggle('hidden', !s.workspace.processing);
  if (wsRev !== state.wsRev) { state.wsRev = wsRev; if (!s.workspace.processing) refreshWorkspace(); }
  if (first) { loadArtwork(); loadJobs(); }
}

// ---- dashboard ---------------------------------------------------------------------------
function renderDashboard() {
  const s = state.status;
  if (!s) return;
  const art = s.workspace.artwork_id || s.job.artwork_id;
  // Written again only when something on it changed, and the picture's
  // element is kept while the artwork is the same: a status arrives up to
  // four times a second, and a new <img> each time was a new request to the
  // device each time (the answers are not cached).
  const html =
    '<div class="cols"><div class="card"><h2>Device</h2><div class="kv">' + kv([
      ['Status', s.motion.state + (s.motion.simulated ? ' (simulated motors)' : '')], ['Version', s.device.version], ['Hardware', s.device.hardware],
      ['Machine', s.machine.name], ['Drawing area', s.machine.draw_width + ' x ' + s.machine.draw_height + ' units'],
      ['Position', posText(s.position)]]) + '</div></div>' +
    '<div class="card"><h2>Current artwork</h2>' + (art ? '<span id="dashArtSlot"></span>' : '<div class="muted">None selected</div>') + '</div>' +
    '<div class="card"><h2>Current job</h2><div class="kv">' + kv([['State', s.job.state], ['Name', s.job.name || '-'], ['Progress', s.job.progress.percent + '%'],
      ['Remaining', s.job.progress.total ? dur(s.job.progress.remaining_seconds) : '-']]) + '</div></div>' +
    '<div class="card"><h2>Storage</h2><div class="kv">' + kv([['Used', bytes(s.storage.used) + ' of ' + bytes(s.storage.total)], ['Free', bytes(s.storage.free)],
      ['Artwork', s.storage.artworks], ['Jobs', s.storage.jobs]]) + '</div></div>' +
    '<div class="card"><h2>Network</h2><div class="kv">' + kv([['Access point', s.network.active ? s.network.ssid : 'off'], ['Address', s.network.address || '-'],
      ['Clients', s.network.clients], ['Security', 'open network (no password)']]) + '</div></div></div>';
  if (html === state.dashHtml) return;
  state.dashHtml = html;
  let img = $('dashArt');
  $('view-dashboard').innerHTML = html;
  if (!art) return;
  if (!img || img.dataset.art !== art) {
    img = document.createElement('img');
    img.id = 'dashArt';
    img.width = 128;
    img.alt = '';
    img.style.cssText = 'image-rendering:pixelated;background:#fff;border-radius:4px';
    img.dataset.art = art;
    img.dataset.src = API + '/artworks/' + art + '/thumb';
  }
  $('dashArtSlot').replaceWith(img);
  loadPics($('view-dashboard'));
}

// ---- artwork -----------------------------------------------------------------------------
const loadArtwork = run(async () => {
  const list = (await api('GET', '/artworks?filter=' + $('artFilter').value)).artworks;
  $('artGrid').innerHTML = list.length ? list.map((a) =>
    '<div class="art" data-id="' + a.id + '"><img data-src="' + API + '/artworks/' + a.id + '/thumb" alt=""><div class="name">' + (a.favorite ? '&#9733; ' : '') + esc(a.name) + '</div>' +
    '<div class="meta">' + (a.processed ? esc(a.algorithm + ' / ' + a.style) : 'original') + (a.job_id ? ' &middot; job saved' : '') + (a.drawn_count ? ' &middot; drawn ' + a.drawn_count + 'x' : '') + '</div>' +
    '<div class="acts"><button class="small primary" data-act="convert">Convert</button><button class="small" data-act="fav">' + (a.favorite ? 'Unfavorite' : 'Favorite') + '</button>' +
    '<button class="small" data-act="rename">Rename</button><button class="small" data-act="dup">Duplicate</button><button class="small danger" data-act="del">Delete</button></div></div>').join('')
    : '<div class="muted">No artwork here yet. Upload an image to begin.</div>';
  state.art = list;
  loadPics($('artGrid'));
});
$('artFilter').onchange = loadArtwork;
$('artGrid').onclick = run(async (ev) => {
  const act = ev.target.dataset.act;
  if (!act) return;
  const id = ev.target.closest('.art').dataset.id;
  const a = state.art.find((x) => x.id === id);
  if (act === 'convert') { await api('POST', '/workspace/select', {artwork_id: id}); show('converter'); await refreshWorkspace(); return; }
  if (act === 'fav') await api('PATCH', '/artworks/' + id, {favorite: !a.favorite});
  if (act === 'rename') { const n = prompt('New name', a.name); if (!n) return; await api('PATCH', '/artworks/' + id, {name: n}); }
  if (act === 'dup') await api('POST', '/artworks/' + id + '/duplicate', {});
  if (act === 'del') { if (!confirm('Delete "' + a.name + '"? Saved jobs are kept.')) return; await api('DELETE', '/artworks/' + id); }
  loadArtwork();
});
// Images larger than the device can decode are reduced here before the
// upload; the device still validates whatever it receives. An SVG line
// drawing is sent as it is: the device draws its lines, so a picture of it
// would lose them.
const isSvg = (file) => file.type === 'image/svg+xml' || /\.svg$/i.test(file.name);
async function fitForDevice(file) {
  const lim = state.device.limits;
  if (isSvg(file)) {
    if (file.size > lim.max_upload_bytes) throw new Error('This SVG is ' + bytes(file.size) + '; this device accepts at most ' + bytes(lim.max_upload_bytes) + ' in one upload. Copy larger drawings to the memory card\'s gallery instead.');
    return file;
  }
  // A small device decodes a baseline JPEG in little more than the picture's own memory, a PNG
  // or a progressive JPEG in several times that (more than it has with Wi-Fi on): it always gets
  // a JPEG made here (canvas JPEGs are baseline). A desktop keeps the file when it fits.
  const small = lim.max_upload_bytes < 1024 * 1024;
  const bmp = await createImageBitmap(file);
  const scale = Math.min(1, lim.max_source_dim / Math.max(bmp.width, bmp.height), Math.sqrt(lim.max_source_pixels / (bmp.width * bmp.height)));
  if (!small && scale >= 1 && file.size <= lim.max_upload_bytes) return file;
  const c = document.createElement('canvas');
  c.width = Math.max(1, Math.floor(bmp.width * scale));
  c.height = Math.max(1, Math.floor(bmp.height * scale));
  const g = c.getContext('2d');
  g.fillStyle = '#fff';
  g.fillRect(0, 0, c.width, c.height);
  g.drawImage(bmp, 0, 0, c.width, c.height);
  // A desktop gets the lossless PNG when it fits.
  let blob = small ? null : await new Promise((res) => c.toBlob(res, 'image/png'));
  if (!blob || blob.size > lim.max_upload_bytes) blob = await new Promise((res) => c.toBlob(res, 'image/jpeg', 0.9));
  $('uploadInfo').textContent = (scale < 1 ? 'Reduced to ' : 'Sent as ') + c.width + ' x ' + c.height + ' for this device';
  return blob;
}
$('upload').onchange = run(async (ev) => {
  const file = ev.target.files[0];
  ev.target.value = '';
  if (!file) return;
  $('uploadInfo').textContent = 'Uploading...';
  const t0 = performance.now();
  const blob = await fitForDevice(file);
  const name = file.name.replace(/\.[^.]*$/, '').slice(0, 40) || 'Upload';
  const a = await api('POST', '/artworks?name=' + encodeURIComponent(name), blob);
  $('uploadInfo').textContent = 'Uploaded ' + bytes(blob.size) + ' in ' + ((performance.now() - t0) / 1000).toFixed(1) + ' s';
  await loadArtwork();
  await api('POST', '/workspace/select', {artwork_id: a.id});
  refreshWorkspace();
});

// ---- converter -----------------------------------------------------------------------------
async function loadSchema() {
  state.schema = await api('GET', '/conversion/params');
  state.profiles = (await api('GET', '/profiles')).profiles;
  $('profile').innerHTML = state.profiles.map((p) => '<option>' + esc(p.name) + '</option>').join('') + '<option>Custom</option>';
  $('algorithm').innerHTML = state.schema.algorithms.map((a, i) => '<option value="' + i + '">' + esc(a.label) + '</option>').join('');
}
function applies(p, alg, style) {
  if (alg === 'vector') return p.group === 'plan';   // SVG lines are drawn as they are: only the planning applies
  // The line drawing: its framing, adjustments and planning; its resolution follows the device's free memory
  if (alg === 'line_drawing') return ['frame', 'adjust', 'plan'].includes(p.group) && p.key !== 'detail' && p.key !== 'threshold';
  if (!/^(alg|style):/.test(p.group)) return p.group !== 'core';
  return p.group.split(';').some((cl) => {
    const [kind, list] = cl.split(':');
    return list.split(',').includes(kind === 'alg' ? alg : style);
  });
}
function renderParams(ws) {
  const s = ws.settings, sc = state.schema;
  const alg = sc.algorithms[s.algorithm].key;
  const ok = sc.compatible[alg];
  $('style').innerHTML = sc.styles.map((st, i) => ok.includes(st.key) ? '<option value="' + i + '">' + esc(st.label) + '</option>' : '').join('');
  $('style').value = s.style;
  $('algorithm').value = s.algorithm;
  // "SVG lines" only for a picture that has them.
  const art = (state.art || []).find((x) => x.id === ws.artwork_id);
  for (const o of $('algorithm').options) if (sc.algorithms[+o.value].key === 'vector') o.disabled = !(art && art.vector);
  $('profile').value = state.profiles.some((p) => p.name === s.name) ? s.name : 'Custom';
  const style = sc.styles[s.style].key;
  $('params').innerHTML = sc.params.filter((p) => applies(p, alg, style)).map((p) => {
    const v = s[p.key];
    if (p.choices) return '<div class="row"><label>' + esc(p.label) + '</label><select data-key="' + p.key + '">' + p.choices.map((c, i) => '<option value="' + (p.min + i) + '"' + (v === p.min + i ? ' selected' : '') + '>' + esc(c) + '</option>').join('') + '</select><span></span></div>';
    return '<div class="row"><label>' + esc(p.label) + '</label><input type="range" data-key="' + p.key + '" min="' + p.min + '" max="' + p.max + '" value="' + v + '"><span class="val">' + fmt(p, v) + '</span></div>';
  }).join('');
}
const fmt = (p, v) => p.unit === 'x0.01' ? (v / 100).toFixed(2) : p.unit.startsWith('x0.1') ? (v / 10).toFixed(1) : v + (p.unit === '%' ? '%' : '');
const refreshWorkspace = run(async () => {
  if (!state.schema) return;
  const ws = await api('GET', '/workspace');
  state.workspace = ws;
  const a = (state.art || []).find((x) => x.id === ws.artwork_id);
  $('convTitle').textContent = ws.artwork_id ? (a ? a.name : ws.artwork_id) : 'No artwork selected - choose one under Artwork';
  renderParams(ws);
  let msg = '';
  if (ws.error) msg = ws.error.message;
  else if (ws.path) msg = ws.path.movements + ' movements, ' + Math.round(ws.path.length) + ' units of line (' + Math.round(ws.path.connector_length) + ' joining strokes), about ' + dur(ws.path.estimated_seconds) + (ws.saved_job_id ? ' - saved as a job' : '');
  else if (ws.has_conversion) msg = 'Converted. Generate the drawing path to see what will really be drawn.';
  if (ws.note && !ws.error) msg += (msg ? ' ' : '') + ws.note;
  $('convMsg').textContent = msg;
  $('saveJob').disabled = !ws.has_path || !!ws.saved_job_id;
  [...$('prevTabs').children].forEach((b) => { if (b.dataset.mode === 'path') b.disabled = !ws.has_path; });
  if (state.mode === 'path' && !ws.has_path) state.mode = 'after';
  state.path = null;
  drawStage();
});
async function drawStage() {
  const ws = state.workspace, cv = $('stage'), g = cv.getContext('2d');
  [...$('prevTabs').children].forEach((b) => b.classList.toggle('active', b.dataset.mode === state.mode));
  $('pathTools').classList.toggle('hidden', state.mode !== 'path');
  g.fillStyle = '#c9ccc6';
  g.fillRect(0, 0, cv.width, cv.height);
  const want = state.stageSeq = (state.stageSeq || 0) + 1;   // a picture still waiting for an earlier call is dropped
  if (!ws || !ws.artwork_id) return;
  try {
    if (state.mode === 'path' && ws.has_path) {
      if (!state.path) {
        const buf = await (await api('GET', '/workspace/preview/path.bin', undefined, true)).arrayBuffer();
        state.path = new Int16Array(buf);
        state.pathDims = [ws.path.width, ws.path.height];
      }
      drawPath(+$('pathPos').value / 1000);
    } else {
      // In its turn after the other pictures, and only the newest one asked
      // for. Fetched rather than set as an <img>'s address, so that a
      // refusal's own text (what the device says to do) can be shown in the
      // picture's place. The device may answer with fewer pixels than the
      // artwork has when its memory is short: scaled to the same place.
      const path = ws.has_conversion ? '/workspace/preview/' + (state.mode === 'before' ? 'before' : 'after') + '?r=' + ws.revision : '/artworks/' + ws.artwork_id + '/image';
      // The picture last shown is kept: the converter draws its stage
      // again with every change of the workspace, and the same picture was
      // asked of the device three times for one "Convert".
      const draw = (img) => {
        g.imageSmoothingEnabled = false;
        const f = Math.min(cv.width / img.width, cv.height / img.height);
        g.drawImage(img, (cv.width - img.width * f) / 2, (cv.height - img.height * f) / 2, img.width * f, img.height * f);
      };
      if (state.stagePic && state.stagePic.path === path) { draw(state.stagePic.img); return; }
      later(async () => {
        if (want !== state.stageSeq) return;
        let img;
        try {
          img = await createImageBitmap(await (await api('GET', path, undefined, true)).blob());
        } catch (e) {
          if (want === state.stageSeq) stageText('The picture could not be shown: ' + e.message);
          return;
        }
        state.stagePic = {path, img};
        if (want === state.stageSeq) draw(img);
      });
    }
  } catch (e) { /* the preview is replaced on the next refresh */ }
}
// A message in the picture's place, wrapped to the canvas.
function stageText(text) {
  const cv = $('stage'), g = cv.getContext('2d');
  g.fillStyle = '#2a2a2a';
  g.font = '15px sans-serif';
  let line = '', y = 30;
  for (const word of text.split(' ')) {
    if (line && g.measureText(line + ' ' + word).width > cv.width - 32) { g.fillText(line, 16, y); y += 20; line = word; } else line = line ? line + ' ' + word : word;
  }
  g.fillText(line, 16, y);
}
// Draws the first `fraction` of the path exactly as the device will draw it:
// one unbroken line, including the strokes that join separate features.
function drawPath(fraction) {
  const cv = $('stage'), g = cv.getContext('2d'), p = state.path;
  if (!p) return;
  const sx = cv.width / state.pathDims[0], sy = cv.height / state.pathDims[1];
  const n = Math.max(1, Math.floor(p.length / 2 * fraction));
  g.fillStyle = '#c9ccc6';
  g.fillRect(0, 0, cv.width, cv.height);
  g.strokeStyle = '#2a2a2a';
  g.lineWidth = 1;
  g.beginPath();
  g.moveTo(p[0] * sx, p[1] * sy);
  for (let i = 1; i < n; i++) g.lineTo(p[i * 2] * sx, p[i * 2 + 1] * sy);
  g.stroke();
  g.fillStyle = '#e5484d';
  g.fillRect(p[(n - 1) * 2] * sx - 2, p[(n - 1) * 2 + 1] * sy - 2, 5, 5);
  $('pathInfo').textContent = 'movement ' + (n - 1) + ' of ' + (p.length / 2 - 1);
}
$('prevTabs').onclick = (ev) => { if (ev.target.dataset.mode) { state.mode = ev.target.dataset.mode; drawStage(); } };
$('pathPos').oninput = () => drawPath(+$('pathPos').value / 1000);
$('pathPlay').onclick = () => {
  let v = 0;
  clearInterval(state.play);
  state.play = setInterval(() => { v += 5; $('pathPos').value = v; drawPath(v / 1000); if (v >= 1000) clearInterval(state.play); }, 30);
};
const putSettings = run(async (patch) => { await api('PUT', '/workspace/settings', patch); await refreshWorkspace(); });
$('params').onchange = (ev) => { const k = ev.target.dataset.key; if (k) putSettings({[k]: +ev.target.value, name: 'Custom'}); };
$('params').oninput = (ev) => { const k = ev.target.dataset.key; const p = state.schema.params.find((x) => x.key === k); if (p && ev.target.type === 'range') ev.target.nextElementSibling.textContent = fmt(p, +ev.target.value); };
$('algorithm').onchange = () => {
  const alg = state.schema.algorithms[+$('algorithm').value].key;
  const ok = state.schema.compatible[alg];
  let style = +$('style').value;
  if (!ok.includes(state.schema.styles[style].key)) style = state.schema.styles.findIndex((s) => s.key === ok[0]);
  putSettings({algorithm: +$('algorithm').value, style, name: 'Custom'});
};
$('style').onchange = () => putSettings({style: +$('style').value, name: 'Custom'});
$('profile').onchange = run(async () => { if ($('profile').value !== 'Custom') { await api('POST', '/workspace/profile', {name: $('profile').value}); await refreshWorkspace(); } });
// The device prepares the picture from the moment it has accepted this:
// the page's own requests wait from then on, for the second in which the
// next status arrives, and after that for as long as the status says so.
const convert = async (path) => { await api('POST', '/workspace/convert', {path}); holdUntil = Date.now() + 1000; setTimeout(turn, 1050); };
$('doPreview').onclick = run(async () => { state.mode = 'after'; await convert(false); });
$('doPath').onclick = run(async () => { state.mode = 'path'; $('pathPos').value = 1000; await convert(true); });
$('doCancel').onclick = run(() => api('POST', '/workspace/cancel', {}));
$('saveConv').onclick = run(async () => { await api('POST', '/workspace/save', {}); notify('Conversion settings saved with the artwork', 'info'); loadArtwork(); });
$('saveJob').onclick = run(async () => { const body = {}; if ($('jobName').value) body.name = $('jobName').value; await api('POST', '/jobs', body); await refreshWorkspace(); loadJobs(); });
$('saveProfile').onclick = run(async () => {
  const name = prompt('Profile name', 'My profile');
  if (!name) return;
  await api('POST', '/profiles', Object.assign({}, state.workspace.settings, {name}));
  await loadSchema();
  await putSettings({name});
});

// ---- drawing -------------------------------------------------------------------------------
function renderJob() {
  const j = state.status.job, p = j.progress;
  $('jobTitle').textContent = j.name ? j.name + ' (' + j.state + ')' : 'No job (' + j.state + ')';
  $('jobDetails').innerHTML = j.id ? kv([['Size', j.width + ' x ' + j.height + ' units'], ['Movements', j.movements], ['Estimated time', dur(j.estimated_seconds)],
    ['Method', j.algorithm + ' / ' + j.style]]) : '<div class="muted">Prepare a job in the Converter or load a saved one.</div>';
  $('jobBar').style.width = p.percent + '%';
  $('jobProgress').textContent = p.total ? p.percent + '% - ' + p.done + ' of ' + p.total + ' movements - elapsed ' + dur(p.elapsed_seconds) + ', remaining ' + dur(p.remaining_seconds) + ' - ' + Math.round(p.speed) + ' units/s' : '';
  const active = j.state === 'running' || j.state === 'paused';
  $('jobBlocker').textContent = active || j.can_start ? '' : j.blocker;
  $('jobReady').disabled = j.state !== 'prepared';
  $('jobStart').disabled = active || !(j.state === 'ready' || j.state === 'prepared');
  $('jobPause').disabled = j.state !== 'running';
  $('jobResume').disabled = j.state !== 'paused';
  $('jobStop').disabled = !active;
}
const jobOp = (op) => run(async () => { await api('POST', '/job/' + op, {}); });
$('jobReady').onclick = jobOp('ready');
$('jobStart').onclick = jobOp('start');
$('jobPause').onclick = jobOp('pause');
$('jobResume').onclick = jobOp('resume');
$('jobStop').onclick = run(async () => { if (confirm('Stop the drawing? It cannot be continued.')) await api('POST', '/job/stop', {}); });
const loadJobs = run(async () => {
  const jobs = (await api('GET', '/jobs')).jobs;
  $('jobList').innerHTML = jobs.length ? jobs.map((j) => '<div class="job" data-id="' + j.id + '"><div class="t"><b>' + esc(j.name) + '</b><div class="muted">' + j.movements + ' movements, ' + dur(j.estimated_seconds) + ', ' + bytes(j.bytes) + '</div></div>' +
    '<button class="small primary" data-act="load">Load</button><button class="small" data-act="check">Validate</button><a class="btn small" href="' + API + '/jobs/' + j.id + '/file" download="' + esc(j.name) + '.sotj">Export</a><button class="small danger" data-act="del">Delete</button></div>').join('')
    : '<div class="muted">No saved jobs.</div>';
  const hist = (await api('GET', '/history')).history;
  $('history').innerHTML = hist.length ? hist.slice(0, 8).map((h) => esc(h.job_name) + ': ' + h.result + (h.result !== 'completed' ? ' at ' + h.percent + '%' : '') + ' (' + dur(h.seconds) + ')').join('<br>') : 'Nothing drawn yet.';
});
$('jobList').onclick = run(async (ev) => {
  const act = ev.target.dataset.act;
  if (!act) return;
  const id = ev.target.closest('.job').dataset.id;
  if (act === 'load') await api('POST', '/jobs/' + id + '/load', {});
  if (act === 'check') { const r = await api('POST', '/jobs/' + id + '/validate', {}); notify(r.valid ? 'The job is valid for this machine' : 'Invalid: ' + r.message, r.valid ? 'info' : 'error'); }
  if (act === 'del') { if (!confirm('Delete this job?')) return; await api('DELETE', '/jobs/' + id); }
  loadJobs();
});
$('jobImport').onchange = run(async (ev) => { const f = ev.target.files[0]; ev.target.value = ''; if (f) { await api('POST', '/jobs/import', f); loadJobs(); } });

// ---- manual control ----------------------------------------------------------------------------
// A position restored at start-up from the last clean stop says so (SOT-POS-003).
function posText(p) {
  return p.valid ? (p.source === 'restored' ? 'valid (restored from the last stop)' : 'valid') : 'not valid - ' + p.reason;
}
function renderPosition() {
  const p = state.status.position;
  $('posInfo').innerHTML = kv([['Logical X / Y', p.logical ? p.logical.x.toFixed(1) + ' / ' + p.logical.y.toFixed(1) : 'unknown (no origin)'],
    ['Motor steps X / Y', p.physical.x + ' / ' + p.physical.y], ['Origin', p.origin_set ? 'set' : 'not set'],
    ['Position', posText(p)], ['Travel limits', 'X ' + p.travel.min_x + '..' + p.travel.max_x + ', Y ' + p.travel.min_y + '..' + p.travel.max_y]]);
}
document.querySelectorAll('[data-jog]').forEach((b) => b.onclick = run(async () => {
  const [dx, dy] = b.dataset.jog.split(',').map(Number), step = +$('jogStep').value;
  await api('POST', '/manual/jog', {dx: dx * step, dy: dy * step, speed: +$('jogSpeed').value});
}));
$('jogSpeed').oninput = () => { $('jogSpeedVal').textContent = $('jogSpeed').value; };
$('jogStop').onclick = run(() => api('POST', '/job/stop', {}));
$('setOrigin').onclick = run(() => api('POST', '/manual/origin', {}));
$('clearOrigin').onclick = run(() => api('DELETE', '/manual/origin'));
$('gotoOrigin').onclick = run(() => api('POST', '/manual/goto-origin', {}));
$('takeControl').onclick = run(async () => {
  try { await api('POST', '/control/acquire', {}); } catch (e) {
    if (!confirm(e.message + '. Take control anyway?')) return;
    await api('POST', '/control/acquire', {force: true});
  }
  state.mine = true;
  notify('This browser now controls the machine', 'info');
});

// ---- settings -----------------------------------------------------------------------------------
const SECTIONS = {machine: 'Machine', motion: 'Motors and motion', drawing: 'Drawing', display: 'Display', network: 'Wi-Fi and network'};
const loadSettings = run(async () => {
  const s = await api('GET', '/settings');
  state.settings = s;
  $('settingsForm').innerHTML = Object.keys(SECTIONS).map((sec) => '<div class="card"><h2>' + SECTIONS[sec] + '</h2>' + Object.keys(s[sec]).map((k) => {
    const v = s[sec][k], id = sec + '.' + k, label = esc(sec === 'machine' && k === 'margin' ? 'edge safe zone (margin, units)' : k.replace(/_/g, ' '));
    if (sec === 'machine' && k === 'driver') return '<div class="row"><label>' + label + '</label><select data-s="' + id + '">' + s.machine_profiles.map((m) => '<option value="' + m.driver + '"' + (m.driver === v ? ' selected' : '') + '>' + esc(m.name) + '</option>').join('') + '</select><span></span></div>';
    if (typeof v === 'boolean') return '<div class="row"><label>' + label + '</label><select data-s="' + id + '" data-t="b"><option value="1"' + (v ? ' selected' : '') + '>yes</option><option value="0"' + (v ? '' : ' selected') + '>no</option></select><span></span></div>';
    return '<div class="row"><label>' + label + '</label><input data-s="' + id + '" data-t="' + (typeof v === 'number' ? 'n' : 's') + '" value="' + esc(v) + '"><span></span></div>';
  }).join('') + (sec === 'machine' ? '<div class="warn">' + (s.machine.calibrated ? '' : 'Uncalibrated: steps per unit are placeholders until the motor hardware is characterized.') + '</div>' : '') +
    (sec === 'network' ? '<div class="warn">The access point is open: it has no password.</div>' : '') + '</div>').join('');
});
$('saveSettings').onclick = run(async () => {
  const out = {};
  document.querySelectorAll('[data-s]').forEach((el) => {
    const [sec, k] = el.dataset.s.split('.');
    out[sec] = out[sec] || {};
    out[sec][k] = el.dataset.t === 'b' ? el.value === '1' : el.dataset.t === 'n' ? Number(el.value) : el.value;
  });
  if (out.machine && out.machine.driver) { const m = state.settings.machine_profiles.find((x) => x.driver === out.machine.driver); if (m) out.machine.name = m.name; }
  await api('PUT', '/settings', out);
  $('settingsMsg').textContent = 'Saved';
  loadSettings();
});
$('clearTemp').onclick = run(async () => { const r = await api('POST', '/system/clear-temp', {}); notify(r.removed + ' temporary file(s) removed', 'info'); });
$('clearFault').onclick = run(() => api('POST', '/system/clear-fault', {}));
$('restart').onclick = run(async () => { if (confirm('Restart the device? A running drawing is not resumed.')) await api('POST', '/system/restart', {confirm: 'RESTART'}); });
$('factoryReset').onclick = run(async () => {
  if (prompt('This erases ALL artwork, jobs, profiles and settings. Type RESET to confirm.') !== 'RESET') return;
  await api('POST', '/system/factory-reset', {confirm: 'RESET'});
  location.reload();
});

// ---- diagnostics -----------------------------------------------------------------------------------
const loadDiag = run(async () => {
  const d = await api('GET', '/diagnostics');
  $('diag').innerHTML = kv([['Firmware version', d.firmware_version], ['Hardware profile', d.hardware_profile], ['Uptime', dur(d.uptime_ms / 1000)],
    ['Available memory', d.memory.available ? bytes(d.memory.free_heap) + ' free, largest block ' + bytes(d.memory.largest_block) + ', minimum ' + bytes(d.memory.min_free_heap) : 'not reported on this platform'],
    ['Storage', bytes(d.storage.used) + ' used of ' + bytes(d.storage.total) + ' (' + d.storage.kind + ')'], ['Wi-Fi', d.wifi.active ? d.wifi.ssid + ', ' + d.wifi.clients + ' client(s)' : 'off'],
    ['Active job', (d.active_job || 'none') + ' / ' + d.job_state], ['Position', d.position_valid ? 'valid' : 'invalid - ' + d.position_reason],
    ['Motion', d.motion.state + ', driver ' + d.motion.driver + ' (' + d.motion.driver_state + '), ' + d.motion.steps_executed + ' steps' + (d.motion.fault ? ', ' + d.motion.fault : '')],
    ['Errors / warnings', d.error_count + ' / ' + d.warning_count], ['Problems', [d.settings_problem].concat(d.storage_problems).filter(Boolean).join('; ') || 'none']]);
  $('diagLog').textContent = d.log.map((e) => (e.time_ms / 1000).toFixed(1).padStart(8) + 's ' + e.level.padEnd(5) + ' ' + e.tag.padEnd(8) + ' ' + e.message).join('\n');
});
$('diagRefresh').onclick = loadDiag;

// ---- navigation -----------------------------------------------------------------------------------
function show(view) {
  state.view = view;
  document.querySelectorAll('.view').forEach((v) => v.classList.toggle('hidden', v.id !== 'view-' + view));
  document.querySelectorAll('#nav button').forEach((b) => b.classList.toggle('active', b.dataset.view === view));
  if (view === 'artwork') loadArtwork();
  if (view === 'converter') refreshWorkspace();
  if (view === 'drawing') loadJobs();
  if (view === 'settings') loadSettings();
  if (view === 'diagnostics') loadDiag();
}
$('nav').onclick = (ev) => { if (ev.target.dataset.view) show(ev.target.dataset.view); };

run(async () => {
  state.device = await api('GET', '/device');
  // The user manual is on the memory card when its folder was copied there.
  $('userManual').classList.toggle('hidden', !state.device.manual);
  await loadSchema();
  connect();
  poll();
})();
