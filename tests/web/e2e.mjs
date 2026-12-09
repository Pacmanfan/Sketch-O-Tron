// Sketch-O-Tron — browser interface end-to-end test.
// Drives the real web UI in headless Chrome (DevTools protocol, no npm
// dependencies) against a headless simulator, following the optional
// browser workflow of the V1 acceptance criteria.
//
//   node tests/web/e2e.mjs <simulator-binary> [screenshot-dir]
//
// Without a simulator argument it takes $SOT_SIM: scripts/run_tests.py sets
// that to the simulator of the run's build directory (--build-dir), so a run
// tests the tree it built (REQ-AUTO-20261208-004); failing both, the shared
// build/debug/sketch-o-tron-sim.
import {spawn} from 'node:child_process';
import {mkdirSync, mkdtempSync, rmSync, writeFileSync, existsSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';

const simBin = resolve(process.argv[2] || process.env.SOT_SIM || 'build/debug/sketch-o-tron-sim');
console.log('INFO simulator ' + simBin);
const shotDir = process.argv[3] ? resolve(process.argv[3]) : null;
const chrome = ['google-chrome', 'chromium', 'chromium-browser'].map((c) => '/usr/bin/' + c).find(existsSync);
if (!chrome) { console.log('SKIP no Chrome/Chromium found'); process.exit(0); }
const work = mkdtempSync(join(tmpdir(), 'sot-e2e-'));
const port = 18000 + Math.floor(Math.random() * 1000), dbg = port + 1;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let failures = 0;
const check = (cond, what) => { console.log((cond ? 'PASS ' : 'FAIL ') + what); if (!cond) failures++; };

const startSim = () => spawn(simBin, ['--headless', '--data', join(work, 'data'), '--port', String(port), '--wifi', '--skip-setup', '--speed', '32'], {stdio: 'ignore'});
let sim = startSim();
const browser = spawn(chrome, ['--headless=new', '--no-sandbox', '--disable-gpu', '--remote-debugging-port=' + dbg, '--user-data-dir=' + join(work, 'chrome'),
  '--window-size=1100,900', 'about:blank'], {stdio: 'ignore'});
const cleanup = () => { sim.kill(); browser.kill(); try { rmSync(work, {recursive: true, force: true}); } catch (e) { /* best effort */ } };

async function main() {
  const base = 'http://127.0.0.1:' + port;
  for (let i = 0; i < 50; i++) { try { if ((await fetch(base + '/api/v1/device')).ok) break; } catch (e) { await sleep(100); } }
  let target = null;
  for (let i = 0; i < 80 && !target; i++) {
    try { target = (await (await fetch('http://127.0.0.1:' + dbg + '/json')).json()).find((t) => t.type === 'page'); } catch (e) { await sleep(100); }
  }
  if (!target) throw new Error('Chrome did not start');
  const ws = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise((res, rej) => { ws.onopen = res; ws.onerror = rej; });
  let seq = 0;
  const pending = new Map();
  // The page's requests for pictures of the device (REQ-CHAT-20261206-014):
  // how many are under way at once, and how often each address is asked for.
  const pics = {open: new Set(), most: 0, asked: new Map()};
  const calls = {open: new Set(), most: 0, count: 0, together: ''};
  let paused = null;   // what to do with a request held by Fetch.enable; none: let it through
  const isPic = (u) => /\/api\/v1\/(artworks\/[^/]+\/(thumb|image)|workspace\/preview\/(before|after))/.test(u);
  ws.onmessage = (ev) => {
    const m = JSON.parse(ev.data);
    if (m.id && pending.has(m.id)) { pending.get(m.id)(m); pending.delete(m.id); return; }
    const q = m.params || {};
    // A request held for the test to answer in the device's place (Fetch.enable below).
    if (m.method === 'Fetch.requestPaused') { (paused || ((p) => cdp('Fetch.continueRequest', {requestId: p.requestId})))(q); return; }
    // Every request of the page to the device's API, pictures included: how
    // many are under way at once (the page's opening asked for eight
    // things at once and took the board's free memory to 2 KB).
    if (m.method === 'Network.requestWillBeSent' && q.request.url.includes('/api/v1/')) {
      calls.open.add(q.requestId);
      calls.count++;
      if (calls.open.size > calls.most) { calls.most = calls.open.size; calls.together = [...calls.open].length + ' with ' + q.request.url.replace(/^https?:\/\/[^/]+/, ''); }
    } else if (m.method === 'Network.loadingFinished' || m.method === 'Network.loadingFailed') {
      calls.open.delete(q.requestId);
    }
    if (m.method === 'Network.requestWillBeSent' && isPic(q.request.url)) {
      pics.open.add(q.requestId);
      pics.most = Math.max(pics.most, pics.open.size);
      const key = q.request.url.replace(/^https?:\/\/[^/]+/, '');
      pics.asked.set(key, (pics.asked.get(key) || 0) + 1);
    } else if (m.method === 'Network.loadingFinished' || m.method === 'Network.loadingFailed') {
      pics.open.delete(q.requestId);
    }
  };
  const cdp = (method, params = {}) => new Promise((res) => { const id = ++seq; pending.set(id, res); ws.send(JSON.stringify({id, method, params})); });
  const js = async (expr) => {
    const r = await cdp('Runtime.evaluate', {expression: expr, awaitPromise: true, returnByValue: true});
    if (r.result.exceptionDetails) throw new Error('page error: ' + JSON.stringify(r.result.exceptionDetails.exception || r.result.exceptionDetails.text));
    return r.result.result.value;
  };
  const until = async (expr, what, ms = 15000) => {
    // A page that is still loading has no elements yet: an exception means "not yet".
    for (let t = 0; t < ms; t += 100) { try { if (await js(expr)) return true; } catch (e) { /* retry */ } await sleep(100); }
    check(false, what + ' (timed out)');
    return false;
  };
  const shot = async (name) => {
    if (!shotDir) return;
    mkdirSync(shotDir, {recursive: true});
    const r = await cdp('Page.captureScreenshot', {format: 'png'});
    writeFileSync(join(shotDir, name + '.png'), Buffer.from(r.result.data, 'base64'));
  };
  const api = async (method, path, body) => (await fetch(base + '/api/v1' + path, {method, body: body ? JSON.stringify(body) : undefined})).json();

  await cdp('Page.enable');
  await cdp('Runtime.enable');
  await cdp('Network.enable');
  await cdp('Page.navigate', {url: base + '/'});
  // 2. connect a browser
  check(await until("document.getElementById('conn').textContent === 'connected'", 'page connects to the device'), 'dashboard is live');
  check((await js("document.getElementById('view-dashboard').textContent")).includes('open network'), 'dashboard states that the network is open');
  await shot('web-dashboard');

  // 3. upload an image (a picture larger than a constrained device would accept is fine here)
  const png = join(work, 'upload.png');
  writeFileSync(png, Buffer.from(await js(`(async () => {
    const c = document.createElement('canvas'); c.width = 400; c.height = 300; const g = c.getContext('2d');
    const grad = g.createLinearGradient(0, 0, 400, 300); grad.addColorStop(0, '#fff'); grad.addColorStop(1, '#222');
    g.fillStyle = grad; g.fillRect(0, 0, 400, 300); g.fillStyle = '#111'; g.beginPath(); g.arc(200, 150, 90, 0, 7); g.fill();
    g.fillStyle = '#eee'; g.fillRect(150, 110, 100, 30);
    return c.toDataURL('image/png').split(',')[1]; })()`), 'base64'));
  await js("document.querySelector('[data-view=artwork]').click()");
  const before = (await api('GET', '/artworks')).artworks.length;
  const doc = await cdp('DOM.getDocument');
  const node = await cdp('DOM.querySelector', {nodeId: doc.result.root.nodeId, selector: '#upload'});
  await cdp('DOM.setFileInputFiles', {nodeId: node.result.nodeId, files: [png]});
  await until("document.getElementById('uploadInfo').textContent.startsWith('Uploaded')", 'upload finishes');
  const arts = (await api('GET', '/artworks')).artworks;
  check(arts.length === before + 1 && arts.some((a) => a.name === 'upload'), 'uploaded image is in the device library');
  // The artwork list's pictures are asked for one after another, each once:
  // asked for all at once, on a browser's six connections, they took the
  // device's memory down to 5 KB when a phone opened the page.
  check(await until("(() => { const im = [...document.querySelectorAll('#artGrid img')]; return im.length > 1 && im.every((i) => i.complete && i.naturalWidth > 0); })()",
    'every thumbnail of the list is shown'), 'the artwork list shows every thumbnail (' + arts.length + ' artworks)');
  check(pics.most === 1, 'pictures are asked of the device one at a time (most at once: ' + pics.most + ')');
  check(calls.most === 1 && calls.count > 8, 'the page opens with one request to the device at a time (' + calls.count + ' requests, most at once: ' + calls.most +
    (calls.most > 1 ? ', ' + calls.together : '') + ')');
  // The page's line of requests (REQ-CHAT-20261206-014): what the person
  // asked for goes first, the page's own lists next, and the thumbnails
  // last. They are read from the memory card, whose buffers are then held
  // for seconds: on the board the history, asked for right after the first
  // thumbnail, was refused for want of memory while the page opened.
  const order = await js(`(async () => {
    const got = [];
    const held = inTurn(() => new Promise((r) => setTimeout(r, 60)));   // the line is busy meanwhile
    const all = [inTurn(async () => got.push('thumbnail'), 'last'), inTurn(async () => got.push('list')), inTurn(async () => got.push('command'), 'first'),
                 inTurn(async () => got.push('thumbnail'), 'last'), inTurn(async () => got.push('list'))];
    await held; await Promise.all(all);
    return got.join(' ');
  })()`);
  check(order === 'command list list thumbnail thumbnail', 'what the person asked for goes first, the page\'s lists next, thumbnails last (' + order + ')');
  // "No memory for this at the moment" (507) to something the page loads
  // for itself: asked again after a pause, twice at most, and only then
  // shown; a command is never sent twice.
  const noMemory = Buffer.from(JSON.stringify({error: {code: 'out_of_memory', message: 'Not enough memory to serve this request'}})).toString('base64');
  const refuse = (p) => cdp('Fetch.fulfillRequest', {requestId: p.requestId, responseCode: 507, responseHeaders: [{name: 'Content-Type', value: 'application/json'}], body: noMemory});
  await cdp('Fetch.enable', {patterns: [{urlPattern: '*/api/v1/history'}, {urlPattern: '*/api/v1/workspace/deselect'}]});
  let asked = 0;
  paused = (p) => (++asked === 1 ? refuse(p) : cdp('Fetch.continueRequest', {requestId: p.requestId}));
  let t0 = Date.now();
  let got = await js("api('GET', '/history').then((j) => 'answered ' + Array.isArray(j.history), (e) => 'failed: ' + e.message)");
  check(got === 'answered true' && asked === 2 && Date.now() - t0 >= 700, 'a list refused once for want of memory is asked for again and shown (' + got + ', asked ' + asked + ' times, ' + (Date.now() - t0) + ' ms)');
  asked = 0;
  paused = (p) => { asked++; return refuse(p); };
  got = await js("api('GET', '/history').then(() => 'answered', (e) => 'failed: ' + e.message)");
  check(got === 'failed: Not enough memory to serve this request' && asked === 3, 'refused three times, the device\'s message is shown (' + got + ', asked ' + asked + ' times)');
  asked = 0;
  got = await js("api('POST', '/workspace/deselect').then(() => 'answered', (e) => 'failed: ' + e.message)");
  check(got === 'failed: Not enough memory to serve this request' && asked === 1, 'a command that is refused is not sent again (asked ' + asked + ' time(s))');
  // The device can also run out of memory after it has begun to answer: a
  // success status and a body that stops short (REQ-AUTO-20261208-001: the
  // artwork list was then read as nothing, and the page showed "Cannot read
  // properties of null (reading 'artworks')"), or the connection closed with
  // no answer. A GET is asked again as after a 507, nothing half read is
  // handed on, and what is shown in the end is a sentence about the device.
  await cdp('Fetch.enable', {patterns: [{urlPattern: '*/api/v1/history'}, {urlPattern: '*/api/v1/workspace/deselect'}, {urlPattern: '*/api/v1/artworks?filter=*'}]});
  const half = (p) => cdp('Fetch.fulfillRequest', {requestId: p.requestId, responseCode: 200, responseHeaders: [{name: 'Content-Type', value: 'application/json'}],
    body: Buffer.from('{"artworks":[{"id":"a1","name":"Fe').toString('base64')});
  const drop = (p) => cdp('Fetch.failRequest', {requestId: p.requestId, errorReason: 'ConnectionClosed'});
  for (const [how, fault, says] of [['cut short', half, 'The device could not finish its answer'], ['lost', drop, 'The connection to the device was lost']]) {
    asked = 0;
    paused = (p) => (++asked === 1 ? fault(p) : cdp('Fetch.continueRequest', {requestId: p.requestId}));
    t0 = Date.now();
    got = await js("api('GET', '/history').then((j) => 'answered ' + Array.isArray(j.history), (e) => 'failed: ' + e.message)");
    check(got === 'answered true' && asked === 2 && Date.now() - t0 >= 700,
      'a list whose answer was ' + how + ' once is asked for again and shown (' + got + ', asked ' + asked + ' times, ' + (Date.now() - t0) + ' ms)');
    asked = 0;
    paused = (p) => { asked++; return fault(p); };
    got = await js("api('GET', '/history').then((j) => 'answered ' + JSON.stringify(j), (e) => 'failed: ' + e.message)");
    check(got === 'failed: ' + says + '. Try again.' && asked === 3, 'an answer ' + how + ' three times is said to be the device\'s, nothing is handed on (' + got + ', asked ' + asked + ' times)');
    asked = 0;
    got = await js("api('POST', '/workspace/deselect').then((j) => 'answered ' + JSON.stringify(j), (e) => 'failed: ' + e.message)");
    check(got === 'failed: ' + says + '. Look whether it was done before asking again.' && asked === 1,
      'a command whose answer was ' + how + ' is not sent again (' + got + ', asked ' + asked + ' time(s))');
  }
  // The artwork list as the page loads it, the case of 2026-12-07.
  const list = (p) => p.request.url.includes('/artworks?');
  asked = 0;
  paused = (p) => (list(p) && ++asked === 1 ? half(p) : cdp('Fetch.continueRequest', {requestId: p.requestId}));
  got = await js("(async () => { $('notice').textContent = ''; await loadArtwork(); return document.querySelectorAll('#artGrid .art').length + ' shown, notice \"' + $('notice').textContent + '\"'; })()");
  check(/^[1-9][0-9]* shown, notice ""$/.test(got) && asked === 2, 'the artwork list cut short once is shown, and nothing is said (' + got + ', asked ' + asked + ' times)');
  asked = 0;
  paused = (p) => { if (list(p)) { asked++; return half(p); } return cdp('Fetch.continueRequest', {requestId: p.requestId}); };
  got = await js("(async () => { $('notice').textContent = ''; await loadArtwork(); return $('notice').textContent; })()");
  check(got === 'The device could not finish its answer. Try again.' && asked === 3,
    'the artwork list cut short every time: the notice speaks of the device, not of the script (' + got + ', asked ' + asked + ' times)');
  paused = null;
  // While the device prepares a picture the page loads nothing for itself:
  // on the board the artwork list, asked for during a line drawing, was
  // refused three times and shown as an error. What the person asks for
  // and the status are sent all the same, and the list goes when the status
  // says the picture is done.
  await cdp('Fetch.enable', {patterns: [{urlPattern: '*/api/v1/jobs'}, {urlPattern: '*/api/v1/status'}, {urlPattern: '*/api/v1/workspace/deselect'}]});
  const seen = [];
  const answer = (p, body) => cdp('Fetch.fulfillRequest', {requestId: p.requestId, responseCode: 200, responseHeaders: [{name: 'Content-Type', value: 'application/json'}],
    body: Buffer.from(JSON.stringify(body)).toString('base64')});
  paused = (p) => {
    const what = p.request.method + ' ' + p.request.url.replace(/^.*\/api\/v1/, '');
    seen.push(what);
    return what === 'POST /workspace/deselect' ? answer(p, {ok: true}) : cdp('Fetch.continueRequest', {requestId: p.requestId});
  };
  got = await js(`(async () => {
    const real = onStatus;
    onStatus = (s) => { s.workspace.processing = true; real(s); };   // every status says: preparing a picture
    onStatus(JSON.parse(JSON.stringify(state.status)));
    const got = [];
    const list = api('GET', '/jobs').then(() => got.push('list'));
    await api('POST', '/workspace/deselect').then(() => got.push('command'));
    await api('GET', '/status').then(() => got.push('status'));
    await new Promise((r) => setTimeout(r, 400));
    got.push('|');
    onStatus = real;
    const s = JSON.parse(JSON.stringify(state.status));
    s.workspace.processing = false;
    onStatus(s);
    await list;
    return got.join(' ');
  })()`);
  check(got === 'command status | list' && seen.join(', ') === 'POST /workspace/deselect, GET /status, GET /jobs',
    'while the device prepares a picture the page\'s own list waits, a command and the status do not (' + got + '; sent: ' + seen.join(', ') + ')');
  paused = null;
  await cdp('Fetch.disable');
  await shot('web-artwork');

  // 4. convert it
  await js("document.querySelector('[data-view=converter]').click()");
  await until("document.getElementById('convTitle').textContent === 'upload'", 'converter shows the uploaded artwork');
  // a new picture starts on Lines: the line drawing made on the device, without a detail level (ADR-000215)
  check(await until("document.getElementById('algorithm').selectedOptions[0].textContent === 'Line drawing'", 'starts on Lines'), 'a new picture starts on the line drawing');
  check(await js("document.getElementById('profile').value") === 'Lines', 'its profile is Lines');
  check(await js("!document.querySelector('[data-key=detail]') && !document.querySelector('[data-key=threshold]') && !!document.querySelector('[data-key=crop_x]')"),
    'the line drawing shows its framing and no detail level');
  await js("document.getElementById('doPath').click()");
  check(await until("/movements/.test(document.getElementById('convMsg').textContent)", 'line drawing planned'), 'the line drawing is planned on the device');
  await js("(() => { const p = document.getElementById('profile'); p.value = 'Portrait'; p.dispatchEvent(new Event('change')); })()");
  await until("document.getElementById('algorithm').selectedOptions[0].textContent === 'Grayscale'", 'profile applied');
  await js("document.getElementById('doPreview').click()");
  check(await until("document.getElementById('convMsg').textContent.startsWith('Converted')", 'conversion preview is produced'), 'image converted on the device');
  // an adjustment made in the browser reaches the device
  await js("(() => { const el = document.querySelector('[data-key=contrast]'); el.value = 35; el.dispatchEvent(new Event('change', {bubbles: true})); })()");
  await sleep(400);
  check((await api('GET', '/workspace')).settings.contrast === 35, 'conversion setting changed from the browser');

  // 5. preview the actual drawing path
  await js("document.getElementById('doPath').click()");
  check(await until("/movements/.test(document.getElementById('convMsg').textContent)", 'path statistics appear'), 'drawing path generated on the device');
  await until("document.getElementById('pathInfo').textContent.startsWith('movement')", 'path is drawn');
  const inked = await js(`(() => { const c = document.getElementById('stage'); const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    let n = 0; for (let i = 0; i < d.length; i += 4) if (d[i] < 90) n++; return n; })()`);
  check(inked > 300, 'the connected path is rendered in the browser (' + inked + ' dark pixels)');
  await shot('web-converter-path');

  // While the device prepared pictures its status changed many times: the
  // dashboard's picture of the artwork was asked for once, and still one
  // picture at a time.
  const dashThumb = [...pics.asked.entries()].filter(([k]) => k.endsWith('/artworks/' + arts.find((a) => a.name === 'upload').id + '/thumb'));
  check(dashThumb.length === 1 && dashThumb[0][1] <= 3, 'a picture is not asked for again with every status (the uploaded artwork\'s thumbnail: ' +
    (dashThumb.length ? dashThumb[0][1] : 0) + ' requests: the list twice, the dashboard once)');
  check(pics.most === 1, 'still one picture at a time after the conversions (most at once: ' + pics.most + ')');
  check(calls.most === 1, 'still one request to the device at a time after the conversions (' + calls.count + ' requests, most at once: ' + calls.most +
    (calls.most > 1 ? ', ' + calls.together : '') + ')');
  check(await js("(() => { const i = document.getElementById('dashArt'); return !!i && i.complete && i.naturalWidth > 0; })()"), 'the dashboard shows the current artwork');

  // 6. save the job
  await js("document.getElementById('jobName').value = 'Browser job'; document.getElementById('saveJob').click()");
  await until("/saved as a job/.test(document.getElementById('convMsg').textContent)", 'job saved');
  const jobs = (await api('GET', '/jobs')).jobs;
  check(jobs.length === 1 && jobs[0].name === 'Browser job', 'the job is stored on the device');

  // Remote control needs a control session; without it motion is refused.
  await js("document.querySelector('[data-view=manual]').click()");
  // The device's own notice about the saved job may still be on its way to the
  // page; it would replace the refusal message. Wait until the page has it.
  const seqNow = (await api('GET', '/status')).notice.seq;
  await until('state.noticeSeq === ' + seqNow, 'page is up to date');
  await js("document.getElementById('setOrigin').click()");
  check(await until("/does not have control/.test(document.getElementById('notice').textContent)", 'refusal is shown'), 'motion without control is refused with an explanation');
  check((await api('GET', '/position')).origin_set === false, 'the refused command changed nothing');
  await js("document.getElementById('takeControl').click()");
  await until("document.getElementById('ctl').textContent === 'control: this browser'", 'control acquired');
  // The jog pad is a cross: up above stop, left and right beside it, down below (REQ-CHAT-20261205-005).
  const pad = JSON.parse(await js(`JSON.stringify(['0,-1', '-1,0', '1,0', '0,1'].map((d) => {
    const r = document.querySelector('[data-jog="' + d + '"]').getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; })
    .concat([(() => { const r = document.getElementById('jogStop').getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; })()]))`));
  const [up, left, right, down, stop] = pad;
  const near = (a, b) => Math.abs(a - b) < 2;
  check(near(up[0], stop[0]) && near(down[0], stop[0]) && up[1] < stop[1] && down[1] > stop[1] &&
        near(left[1], stop[1]) && near(right[1], stop[1]) && left[0] < stop[0] && right[0] > stop[0],
        'the jog arrows form a cross around stop: ' + JSON.stringify(pad.map((p) => p.map(Math.round))));
  await js("document.querySelector('[data-jog=\"1,0\"]').click()");
  await until("/^[1-9]/.test(document.getElementById('posInfo').children[3].textContent)", 'jog moved the motors');
  await js("document.getElementById('setOrigin').click()");
  check(await until("document.getElementById('posInfo').children[5].textContent === 'set'", 'origin set'), 'manual jog and origin from the browser');
  check((await api('GET', '/position')).source === 'set' && await until("document.getElementById('posInfo').children[7].textContent === 'valid'", 'position valid'),
        'an origin set by hand is reported as set, not restored');
  await shot('web-manual');

  // Start the drawing, then 7. disconnect the browser.
  await js("document.querySelector('[data-view=drawing]').click()");
  await js("document.getElementById('jobStart').click()");
  check(await until("/running/.test(document.getElementById('jobTitle').textContent)", 'job runs'), 'drawing started from the browser');
  await until("parseInt(document.getElementById('jobBar').style.width) > 3", 'progress is reported live');
  await shot('web-drawing');
  await cdp('Page.navigate', {url: 'about:blank'});   // the browser goes away
  await sleep(500);
  const p1 = (await api('GET', '/job')).progress.done;
  await sleep(1500);
  const j2 = await api('GET', '/job');
  // 8. the device executes the saved job independently
  check(j2.state === 'running' || j2.state === 'completed', 'the device keeps drawing without the browser (' + j2.state + ')');
  check(j2.progress.done > p1 || j2.state === 'completed', 'progress continues while disconnected');
  for (let i = 0; i < 300 && (await api('GET', '/job')).state === 'running'; i++) await sleep(200);
  check((await api('GET', '/job')).state === 'completed', 'the job completes on its own');
  // Reconnect: the page retrieves the current status.
  await cdp('Page.navigate', {url: base + '/'});
  await until("document.getElementById('conn').textContent === 'connected'", 'page reconnects');
  check((await js("document.getElementById('view-dashboard').textContent")).includes('completed'), 'after reconnecting the page shows the current status');
  await js("document.querySelector('[data-view=settings]').click()");
  await until("document.querySelectorAll('[data-s]').length > 10", 'settings form is built');
  await shot('web-settings');
  await js("document.querySelector('[data-view=diagnostics]').click()");
  check(await until("/Firmware version/.test(document.getElementById('diag').textContent)", 'diagnostics load'), 'diagnostics page');

  // 10. an SVG line drawing is sent as it is and drawn as its lines (REQ-CHAT-20261205-016)
  const svg = join(work, 'lines.svg');
  writeFileSync(svg, '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 160 120"><path d="M10 10 H150 V110 H10 Z"/><circle cx="80" cy="60" r="30"/></svg>');
  await js("document.querySelector('[data-view=artwork]').click()");
  const doc2 = await cdp('DOM.getDocument');
  const node2 = await cdp('DOM.querySelector', {nodeId: doc2.result.root.nodeId, selector: '#upload'});
  await cdp('DOM.setFileInputFiles', {nodeId: node2.result.nodeId, files: [svg]});
  await until("document.getElementById('uploadInfo').textContent.startsWith('Uploaded')", 'SVG upload finishes');
  const drawn = (await api('GET', '/artworks')).artworks.find((a) => a.name === 'lines');
  check(drawn && drawn.vector && drawn.original_format === 'svg', 'an SVG upload is kept as its lines');
  await js("document.querySelector('[data-view=converter]').click()");
  await until("document.getElementById('convTitle').textContent === 'lines'", 'converter shows the SVG');
  check(await js("document.getElementById('algorithm').selectedOptions[0].textContent") === 'SVG lines', 'the SVG is drawn as its lines');

  // 11. the position survives a restart after a clean stop (SOT-POS-003, REQ-CHAT-20261205-022):
  // it is saved once the machine has been at rest for a second, then the device is switched off.
  let saved = '';
  for (let i = 0; i < 100 && saved !== 'idle'; i++) { saved = (await api('GET', '/diagnostics')).position_saved; if (saved !== 'idle') await sleep(100); }
  check(saved === 'idle', 'the position is saved at rest (' + saved + ')');
  const exited = new Promise((r) => sim.once('exit', r));
  sim.kill();
  await exited;
  sim = startSim();
  for (let i = 0; i < 80; i++) { try { if ((await fetch(base + '/api/v1/device')).ok) break; } catch (e) { await sleep(100); } }
  const pos = await api('GET', '/position');
  check(pos.valid && pos.source === 'restored', 'after a restart the position is restored from the last stop (' + pos.source + ')');
  await cdp('Page.navigate', {url: base + '/'});
  await until("document.getElementById('conn').textContent === 'connected'", 'page reconnects after the restart');
  check(await until("document.getElementById('view-dashboard').textContent.includes('valid (restored from the last stop)')", 'dashboard shows the restored position'),
        'the browser shows a restored position as restored');
  ws.close();
}

main().catch((e) => { console.log('FAIL ' + e.message); failures++; }).finally(() => {
  cleanup();
  console.log(failures ? failures + ' check(s) failed' : 'all checks passed');
  process.exit(failures ? 1 : 0);
});
