#!/usr/bin/env node
// Sketch-O-Tron — a phone's session on the device's page, in a real browser.
//
// Headless Chrome with a phone's window and user agent opens the page and
// does what a person does there: the dashboard, the artwork list with every
// thumbnail, Convert on a picture, Generate drawing path, back to the list,
// the next picture. It never opens Drawing or Manual: nothing here can move
// the machine. One line per event; at the end the requests per path, the
// most requests to the device and the most picture requests under way at
// once (both are 1 for this page), the HTTP errors with their
// message and the notices the page showed.
//
// Why a browser and not curl (REQ-CHAT-20261206-014): a browser opens six
// connections and asks for everything a page shows at once, keeps a
// WebSocket open, and asks again when the status changes. On the board of
// 2026-12-06 that, and only that, used the heap up (5 KB free, 20 refused
// allocations within 3.5 s of the page opening, shipped libraries) and left
// it in pieces for the rest of the boot; the same requests one after
// another with curl left it whole.
//
//   node tests/web/phone_session.mjs [options] [base]
//     base                 the page's address; default http://192.168.4.1 (the
//                          device's access point: join it first, e.g.
//                          nmcli device wifi connect Sketch-O-Tron ifname wlo1)
//     --pictures A,B       artwork names to convert in turn (default Cat,Pinecone)
//     --no-path            do not press "Generate drawing path"
//     --log FILE           also append every line to FILE
//     --rounds N           the whole walk N times (default 1)
//   exit 0: every step worked, no HTTP error, no failed load; 1: something
//   did not (named in the output); 2: the page did not come up; 3: no Chrome.
//
// Against the simulator (no board):
//   build/debug/sketch-o-tron-sim --headless --data tmp/phone-sim --port 18555 --wifi --skip-setup &
//   node tests/web/phone_session.mjs --pictures Cat http://127.0.0.1:18555
// What the device's heap did meanwhile is read on its serial console
// (`heap`, `heap fails`, `heapmap`) or from GET /api/v1/diagnostics
// ("runtime": failed_allocations_by_size, failed_allocation_log); this script
// reads the latter at the end when the device answers it.
import {spawn} from 'node:child_process';
import {mkdtempSync, rmSync, appendFileSync, existsSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';

const args = process.argv.slice(2);
const opt = (name, fallback) => { const i = args.indexOf(name); if (i < 0) return fallback; const v = args[i + 1]; args.splice(i, 2); return v; };
const flag = (name) => { const i = args.indexOf(name); if (i < 0) return false; args.splice(i, 1); return true; };
const logFile = opt('--log', null);
const names = opt('--pictures', 'Cat,Pinecone').split(',').filter(Boolean);
const rounds = Math.max(1, parseInt(opt('--rounds', '1'), 10) || 1);
const noPath = flag('--no-path');
const base = (args[0] || 'http://192.168.4.1').replace(/\/$/, '');

const chrome = ['google-chrome', 'chromium', 'chromium-browser'].map((c) => '/usr/bin/' + c).find(existsSync);
if (!chrome) { console.log('NO BROWSER: Chrome or Chromium is needed'); process.exit(3); }
const work = mkdtempSync(join(tmpdir(), 'sot-phone-'));
const dbg = 19000 + Math.floor(Math.random() * 900);
const t0 = Date.now();
const say = (...a) => { const line = ((Date.now() - t0) / 1000).toFixed(1).padStart(6) + ' ' + a.join(' '); console.log(line); if (logFile) appendFileSync(logFile, line + '\n'); };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const browser = spawn(chrome, ['--headless=new', '--no-sandbox', '--disable-gpu', '--no-proxy-server', '--remote-debugging-port=' + dbg,
  '--user-data-dir=' + join(work, 'chrome'), '--window-size=412,915',
  '--user-agent=Mozilla/5.0 (Linux; Android 14; Pixel 8) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Mobile Safari/537.36', 'about:blank'], {stdio: 'ignore'});
const cleanup = () => { browser.kill(); try { rmSync(work, {recursive: true, force: true}); } catch (e) { /* best effort */ } };

const counts = {requests: 0, ok: 0, httpErrors: 0, loadFailures: 0, sockets: 0};
const urls = new Map(), methods = new Map(), perPath = new Map();
const pics = {open: new Set(), most: 0};
const calls = {open: new Set(), most: 0};   // every request to the device's API, pictures included
const isPic = (u) => /\/api\/v1\/(artworks\/[^/]+\/(thumb|image)|workspace\/preview\/(before|after))/.test(u);
const short = (u) => u.replace(base, '').slice(0, 70);

async function main() {
  let target = null;
  for (let i = 0; i < 80 && !target; i++) {
    try { target = (await (await fetch('http://127.0.0.1:' + dbg + '/json')).json()).find((t) => t.type === 'page'); } catch (e) { await sleep(100); }
  }
  if (!target) throw new Error('Chrome did not start');
  const ws = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise((res, rej) => { ws.onopen = res; ws.onerror = rej; });
  let seq = 0;
  const pending = new Map();
  const cdp = (method, params = {}) => new Promise((res) => { const id = ++seq; pending.set(id, res); ws.send(JSON.stringify({id, method, params})); });
  ws.onmessage = (ev) => {
    const m = JSON.parse(ev.data);
    if (m.id && pending.has(m.id)) { pending.get(m.id)(m); pending.delete(m.id); return; }
    const p = m.params || {};
    if (m.method === 'Network.requestWillBeSent') {
      urls.set(p.requestId, p.request.url); methods.set(p.requestId, p.request.method); counts.requests++;
      const key = p.request.method + ' ' + p.request.url.replace(base, '').replace(/\?.*$/, '');
      perPath.set(key, (perPath.get(key) || 0) + 1);
      if (isPic(p.request.url)) { pics.open.add(p.requestId); pics.most = Math.max(pics.most, pics.open.size); }
      if (p.request.url.includes('/api/v1/')) { calls.open.add(p.requestId); calls.most = Math.max(calls.most, calls.open.size); }
    } else if (m.method === 'Network.responseReceived') {
      const st = p.response.status;
      if (st >= 400 && !/favicon/.test(p.response.url)) {
        counts.httpErrors++;
        setTimeout(async () => {
          const b = await cdp('Network.getResponseBody', {requestId: p.requestId});
          say('  HTTP', st, methods.get(p.requestId) || '?', short(p.response.url), '|', ((b.result && b.result.body) || '').replace(/\s+/g, ' ').slice(0, 220));
        }, 400);
      } else counts.ok++;
    } else if (m.method === 'Network.loadingFinished') { pics.open.delete(p.requestId); calls.open.delete(p.requestId);
    } else if (m.method === 'Network.loadingFailed') {
      pics.open.delete(p.requestId); calls.open.delete(p.requestId);
      counts.loadFailures++;
      say('  LOAD FAILED', short(urls.get(p.requestId) || '?'), '|', p.errorText, p.canceled ? '(canceled)' : '');
    } else if (m.method === 'Network.webSocketCreated') { counts.sockets++; say('  websocket opened', short(p.url));
    } else if (m.method === 'Network.webSocketClosed') { say('  websocket closed');
    } else if (m.method === 'Network.webSocketFrameError') { say('  websocket error', p.errorMessage);
    } else if (m.method === 'Runtime.exceptionThrown') { say('  PAGE EXCEPTION', JSON.stringify(p.exceptionDetails.exception || p.exceptionDetails.text).slice(0, 200));
    } else if (m.method === 'Runtime.consoleAPICalled' && (p.type === 'error' || p.type === 'warning')) {
      say('  console', p.type, p.args.map((a) => a.value || a.description || '').join(' ').slice(0, 200));
    }
  };
  const js = async (expr) => {
    const r = await cdp('Runtime.evaluate', {expression: expr, awaitPromise: true, returnByValue: true});
    if (r.result.exceptionDetails) throw new Error('page error: ' + JSON.stringify(r.result.exceptionDetails.exception || r.result.exceptionDetails.text));
    return r.result.result.value;
  };
  const until = async (expr, ms) => {
    for (let t = 0; t < ms; t += 200) { try { const v = await js(expr); if (v) return v; } catch (e) { /* not yet */ } await sleep(200); }
    return false;
  };
  let seen = 0;
  const notes = async () => {
    let list = [];
    try { list = await js('window.__notes || []'); } catch (e) { return; }
    for (; seen < list.length; seen++) say('  NOTICE on the page:', list[seen]);
  };
  // Every notice the page shows is kept: it hides them after six seconds.
  const watch = `(() => { if (window.__notes) return true; window.__notes = []; const n = document.getElementById('notice'); let last = '', at = 0;
    new MutationObserver(() => { if (n.classList.contains('hidden') || !n.textContent) return; const t = n.className.replace('notice ', '') + ': ' + n.textContent;
      if (t !== last || performance.now() - at > 1500) { window.__notes.push(t); last = t; at = performance.now(); } })
      .observe(n, {childList: true, characterData: true, subtree: true, attributes: true}); return true; })()`;

  await cdp('Page.enable'); await cdp('Runtime.enable'); await cdp('Network.enable');
  say('open', base + '/');
  await cdp('Page.navigate', {url: base + '/'});
  const live = await until("document.getElementById('conn') && document.getElementById('conn').textContent === 'connected'", 25000);
  say(live ? 'page is live (status connected)' : 'PAGE NOT LIVE after 25 s: ' + (await js("document.body ? document.body.innerText.slice(0, 120) : 'no body'").catch(() => 'no page')));
  if (!live) return 2;
  await js(watch);
  await sleep(5000); await notes();
  say('dashboard for 5 s: requests', counts.requests, '| most requests to the device at once', calls.most, '| most picture requests at once', pics.most);

  const openArtwork = async () => {
    await js("document.querySelector('[data-view=artwork]').click()");
    const n = await until("document.querySelectorAll('#artGrid .art').length", 30000);
    // One at a time takes longer than all at once: two seconds a picture are allowed.
    await until("[...document.querySelectorAll('#artGrid img')].every((i) => i.complete && i.naturalWidth > 0)", 20000 + 2000 * (n || 0));
    const shown = await js("(() => { const im = [...document.querySelectorAll('#artGrid img')]; return [im.filter((i) => i.complete && i.naturalWidth > 0).length, im.length]; })()");
    await notes();
    say('Artwork list:', n || 0, 'pictures, thumbnails shown', shown[0], 'of', shown[1]);
    return shown[0] === shown[1] && shown[1] > 0;
  };
  let bad = 0;
  for (let round = 1; round <= rounds; round++) {
    if (rounds > 1) say('round', round);
    if (!await openArtwork()) bad++;
    for (const name of names) {
      const found = await js(`(() => { const el = [...document.querySelectorAll('#artGrid .art')].find((a) => a.querySelector('.name').textContent.replace('\\u2605 ', '').trim() === ${JSON.stringify(name)});
        if (!el) return false; el.querySelector('[data-act=convert]').click(); return true; })()`);
      if (!found) { say('picture', name, 'is not in the list'); bad++; continue; }
      const t1 = Date.now();
      const title = await until(`document.getElementById('convTitle').textContent === ${JSON.stringify(name)} || ((window.__notes || []).length > ${seen} && 'notice')`, 25000);
      await sleep(2500); await notes();
      const shown = await js("document.getElementById('convTitle').textContent + ' | ' + document.getElementById('convMsg').textContent");
      // The converter's picture is drawn on a canvas: something other than its background must be there.
      const drawn = await js(`(() => { const c = document.getElementById('stage'); const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
        let n = 0; for (let i = 0; i < d.length; i += 16) if (Math.abs(d[i] - 0xc9) > 12 || Math.abs(d[i + 1] - 0xcc) > 12) n++; return n; })()`);
      say('Convert on', name, 'after', ((Date.now() - t1) / 1000).toFixed(1), 's ->', title === true ? 'converter shows it' : title === 'notice' ? 'A NOTICE CAME' : 'NOTHING in 25 s', '|',
        shown.slice(0, 160), '| picture drawn:', drawn > 50 ? 'yes' : 'NO');
      if (title !== true || drawn <= 50) bad++;
      if (title === true && !noPath) {
        const t2 = Date.now();
        await js("document.getElementById('doPath').click()");
        const done = await until(`/movements/.test(document.getElementById('convMsg').textContent) || (/Not enough|failed|cannot/i.test(document.getElementById('convMsg').textContent) && 'failed') ||
          ((window.__notes || []).slice(${seen}).some((x) => /^(warn|error)/.test(x)) && 'notice')`, 240000);
        await sleep(1500); await notes();
        say('Generate drawing path on', name, 'after', ((Date.now() - t2) / 1000).toFixed(1), 's ->',
          done === true ? 'planned' : done === 'notice' ? 'A WARNING OR ERROR NOTICE CAME' : done === 'failed' ? 'FAILED' : 'NOTHING in 240 s', '|',
          (await js("document.getElementById('convMsg').textContent")).slice(0, 200));
        if (done !== true) bad++;
        await sleep(3000); await notes();
      }
      if (!await openArtwork()) bad++;
    }
    await js("document.querySelector('[data-view=dashboard]').click()");
    await sleep(4000); await notes();
  }
  say('end: requests', counts.requests, '| answered', counts.ok, '| HTTP errors', counts.httpErrors, '| load failures', counts.loadFailures, '| websockets', counts.sockets,
    '| most requests to the device at once', calls.most, '| most picture requests at once', pics.most, '| notices', seen, '| steps not ok', bad);
  say('requests per path (method path: count), most first:');
  for (const [k, v] of [...perPath.entries()].sort((x, y) => y[1] - x[1]).slice(0, 45)) say('   ', String(v).padStart(4), k);
  // What the device counted meanwhile, when it says (the simulator has no heap figures).
  try {
    const rt = (await (await fetch(base + '/api/v1/diagnostics')).json()).runtime || {};
    if (rt.available) {
      say('device: failed allocations', rt.failed_allocations, '| by size', JSON.stringify(rt.failed_allocations_by_size || {}), '| lowest free heap', (rt.internal || {}).min_free_heap);
      for (const f of rt.failed_allocation_log || [])
        say('   #' + f.seq, 'at', f.time_ms, 'ms:', f.size, 'bytes in', f.task, '| free', f.free_heap, '| largest', f.largest_block === null ? '-' : f.largest_block, '| from', (f.callers || []).join(' '));
    } else say('device: no heap figures (a simulator)');
  } catch (e) { say('device: /diagnostics did not answer:', String(e).slice(0, 120)); }
  return bad || counts.httpErrors || counts.loadFailures ? 1 : 0;
}

main().then((rc) => { cleanup(); process.exit(rc); }).catch((e) => { say('SCRIPT ERROR', String(e).slice(0, 300)); cleanup(); process.exit(4); });
