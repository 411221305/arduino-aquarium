// Run with Node 22+ and Microsoft Edge installed on Windows.
import { createServer } from 'node:http';
import { readFile, mkdtemp, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join, extname } from 'node:path';
import { spawn } from 'node:child_process';
import assert from 'node:assert/strict';

const root = new URL('../SmartAquariumIDE/server/', import.meta.url);
const profile = await mkdtemp(join(tmpdir(), 'aquarium-visual-'));
let challenge = 0;
const types = ['timing', 'hold', 'timing', 'taps', 'timing'];
const timing = [0, 0, 1, 0, 2];
const server = createServer(async (req, res) => {
  const path = new URL(req.url, 'http://localhost').pathname;
  if (path === '/api/state') {
    const t = timing[challenge];
    res.setHeader('Content-Type', 'application/json');
    res.end(JSON.stringify({tank_mask: 15, owned_mask: 15, fishing_phase: 'pulling',
      wait_ms: 0, qte: {challenge, mode: types[challenge], round: 0, rounds: 3,
        elapsed_ms: 600, misses: 0, notice: 0, held: false, taps: 2,
        period_ms: [2400, 2100, 1800][t], zone_start: [340, 180, 560][t],
        zone_end: [660, 470, 810][t], hold_min_ms: 900, hold_max_ms: 1700,
        hold_limit_ms: 2200, tap_goal: 4, timeout_ms: 6500}}));
    return;
  }
  if (path === '/api/performance') { res.end('{}'); return; }
  try {
    const file = path === '/' ? 'index.html' : path.slice(1);
    if (file.includes('..')) throw Error();
    const data = await readFile(new URL(file, root));
    res.setHeader('Content-Type', ({'.html':'text/html','.js':'text/javascript','.css':'text/css'})[extname(file)] || 'application/octet-stream');
    res.end(data);
  } catch { res.writeHead(404).end(); }
});
await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
const edge = spawn(process.env.EDGE_PATH || 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
  ['--headless', '--disable-gpu', '--no-first-run', '--remote-debugging-port=19373',
    '--user-data-dir=' + profile, 'http://127.0.0.1:' + server.address().port], {windowsHide: true});
let socket;
try {
  let page;
  for (let i=0; i<100 && !page; i++) {
    try { page = (await (await fetch('http://127.0.0.1:19373/json/list')).json()).find(p => p.type === 'page'); } catch {}
    if (!page) await new Promise(r => setTimeout(r, 150));
  }
  assert.ok(page, 'Edge debugging page unavailable');
  socket = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise((resolve, reject) => { socket.onopen = resolve; socket.onerror = reject; });
  let id = 0;
  const pending = new Map();
  socket.onmessage = event => {
    const message = JSON.parse(event.data);
    if (pending.has(message.id)) { pending.get(message.id)(message); pending.delete(message.id); }
  };
  const send = (method, params={}) => new Promise(resolve => {
    const n = ++id; pending.set(n, resolve); socket.send(JSON.stringify({id:n, method, params}));
  });
  await send('Emulation.setDeviceMetricsOverride', {width: 420, height: 900, deviceScaleFactor: 1, mobile: true});
  for (challenge=0; challenge<5; challenge++) {
    let result;
    for (let i=0; i<30; i++) {
      await new Promise(r => setTimeout(r, 200));
      result = await send('Runtime.evaluate', {expression:
        "JSON.stringify({type:document.querySelector('#qte')?.dataset.challenge, visible:[...document.querySelectorAll('[data-visual]')].filter(g=>getComputedStyle(g).display!=='none').map(g=>g.dataset.visual), hidden:document.querySelector('#qte')?.hidden})", returnByValue:true});
      const state = JSON.parse(result.result?.result?.value || '{}');
      if (state.type === String(challenge) && !state.hidden) {
        assert.deepEqual(state.visible, [String(challenge)]);
        const shot = await send('Page.captureScreenshot', {format:'png'});
        if (process.env.QTE_SCREENSHOTS) await writeFile(join(process.env.QTE_SCREENSHOTS, challenge + '.png'), Buffer.from(shot.result.data, 'base64'));
        result = true; break;
      }
    }
    assert.equal(result, true, 'QTE visual did not update: ' + challenge);
  }
  console.log('Five QTE visuals verified.');
} finally {
  if (socket?.readyState === WebSocket.OPEN)
    socket.send(JSON.stringify({id: 999999, method: 'Browser.close'}));
  await new Promise(r => setTimeout(r, 500));
  socket?.close(); edge.kill(); server.closeAllConnections(); server.close();
  await new Promise(r => setTimeout(r, 500));
  await rm(profile, {recursive:true, force:true, maxRetries:5, retryDelay:200}).catch(() => {});
}
