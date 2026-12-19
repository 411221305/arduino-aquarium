const feed = document.querySelector('#feed');
const fish = document.querySelector('#fish');
const reel = document.querySelector('#reel');
const pull = document.querySelector('#pull');
const qtePanel = document.querySelector('#qte');
const visual = document.querySelector('.qte-visual');
const svgPart = id => visual.querySelector('#' + id);
const attr = (id, values) => Object.entries(values).forEach(([key, value]) => svgPart(id).setAttribute(key, value));
const tapBubbles = [...visual.querySelectorAll('.tap-bubble')];
const qteIcons = ['crest', 'grip', 'dial', 'taps', 'meter'];
const qteLabels = ['波形時機', '按住拉線', '轉盤時機', '連按拉線', '垂直時機'];
const qteActions = ['抓準波形', '按住拉線', '抓準轉盤', '連按拉線', '抓準刻度'];
function dialPoint(value) {
  const angle = (-140 + 280 * value / 1000) * Math.PI / 180;
  return [160 + 57 * Math.sin(angle), 76 - 57 * Math.cos(angle)];
}
function dialArc(low, high) {
  const a = dialPoint(low), b = dialPoint(high);
  return 'M' + a.join(' ') + ' A57 57 0 ' + (high-low > 643 ? 1 : 0) + ' 1 ' + b.join(' ');
}
function configureVisual(qte) {
  const type = qte.challenge;
  qtePanel.dataset.challenge = String(type);
  document.querySelector('#pull-icon').setAttribute('href', '#i-' + qteIcons[type]);
  document.querySelector('#qte-title').textContent = qteLabels[type];
  document.querySelector('#pull-label').textContent = qteActions[type];
  if (type === 0) {
    const x = 24 + 272 * qte.zone_start / 1000;
    attr('wave-zone', {x, width: 272 * (qte.zone_end-qte.zone_start) / 1000});
    const points = Array.from({length: 69}, (_, i) => {
      const px = 24 + i * 4;
      return (i ? 'L' : 'M') + px + ' ' + waveY(px);
    });
    attr('wave-path', {d: points.join(' ')});
  } else if (type === 1) {
    const low = 61 + 72 * qte.hold_min_ms / qte.hold_limit_ms;
    const high = 61 + 72 * qte.hold_max_ms / qte.hold_limit_ms;
    attr('hold-zone-left', {x: low, width: high-low});
    attr('hold-zone-right', {x: 320-high, width: high-low});
  } else if (type === 2) {
    attr('dial-zone', {d: dialArc(qte.zone_start, qte.zone_end)});
  } else if (type === 4) {
    attr('meter-zone', {y: 136 - 120*qte.zone_end/1000,
      height: 120*(qte.zone_end-qte.zone_start)/1000});
  }
}
function waveY(x) { return 76 + 18 * Math.sin((x-24) * Math.PI / 68); }
const connection = document.querySelector('#connection');
const connectionText = document.querySelector('#connection-text');
const message = document.querySelector('#message');
const fishingPanel = document.querySelector('#fishing-panel');
const phaseBadge = document.querySelector('#phase-badge');
const emptyFish = document.querySelector('#empty-fish');
const emptyAction = document.querySelector('#empty-fish-action');
const qteSteps = [...document.querySelectorAll('.qte-steps i')];
const names = fishCatalog.fish.map(fish => fish.name);
const regionSelect = document.querySelector('#fishing-region');
const regionMasks = fishCatalog.regions.map((name, region) => {
  const option = document.createElement('option');
  option.value = String(region);
  option.textContent = name;
  regionSelect.append(option);
  return fishCatalog.fish.reduce((mask, fish, id) => fish.region === region ? mask | (1 << id) : mask, 0);
});
function regionComplete() {
  const mask = regionMasks[Number(regionSelect.value)];
  return Boolean(current && (current.owned_mask & mask) === mask);
}
const phaseNames = {idle:'待命', waiting:'等待中', bite:'咬鉤', pulling:'拉線中', landing:'起魚中', escaped:'已脫鉤'};
let ready = false;
let busy = false;
let availableAt = 0;
let current = null;
let qteAnchor = 0;
let revision = 0;
let lastFishingResult = null;
let qteQueue = Promise.resolve();
let qtePending = 0;
let localHoldStart = null;
let holdPointer = null;
let holdKey = false;
let tapRound = -1;
let localTaps = 0;

const rows = names.map((name, id) => {
  const row = document.createElement('li');
  row.className = 'fish-row';
  const thumb = document.createElement('span');
  thumb.className = 'fish-thumb';
  thumb.setAttribute('aria-hidden', 'true');
  const image = document.createElement('img');
  image.src = '/fish/' + id + '.png';
  image.alt = '';
  thumb.append(image);
  const details = document.createElement('div');
  details.className = 'fish-details';
  const title = document.createElement('span');
  title.className = 'fish-name';
  const status = document.createElement('small');
  status.className = 'fish-status';
  const buttons = document.createElement('div');
  buttons.className = 'fish-actions';
  const add = document.createElement('button');
  const remove = document.createElement('button');
  title.textContent = name;
  add.textContent = '放入魚缸';
  remove.textContent = '移除';
  remove.className = 'remove';
  add.addEventListener('click', () => action('/api/fish/manage', {id, action: 'add'}));
  remove.addEventListener('click', () => action('/api/fish/manage', {id, action: 'remove'}));
  buttons.append(add, remove);
  details.append(title, status);
  row.append(thumb, details, buttons);
  document.querySelector('#fish-list').append(row);
  return {row, status, add, remove};
});

function countBits(mask) {
  let count = 0;
  for (let i = 0; i < names.length; i++) if (mask & (1 << i)) count++;
  return count;
}

function controls() {
  const seconds = Math.max(0, Math.ceil((availableAt - Date.now()) / 1000));
  const phase = current ? current.fishing_phase : 'idle';
  const fishing = phase !== 'idle';
  feed.disabled = !ready || busy || seconds > 0 || fishing;
  regionSelect.disabled = !ready || busy || fishing;
  fish.disabled = !ready || busy || fishing || regionComplete();
  phaseBadge.textContent = phase === 'idle' && regionComplete() ? '已集滿' : phaseNames[phase] || '待命';
  fish.hidden = fishing;
  reel.hidden = phase !== 'waiting' && phase !== 'bite';
  reel.disabled = !ready || busy;
  reel.classList.toggle('bite', phase === 'bite');
  qtePanel.hidden = phase !== 'pulling';
  emptyAction.disabled = !ready || busy || fishing;
  rows.forEach(({row, add, remove}, id) => {
    const owned = current && Boolean(current.owned_mask & (1 << id));
    const inTank = current && Boolean(current.tank_mask & (1 << id));
    row.hidden = !owned;
    add.hidden = inTank;
    add.disabled = !ready || busy || fishing || !current || countBits(current.tank_mask) >= 4;
    remove.disabled = !ready || busy || fishing;
  });
  document.querySelector('#feed-label').textContent = seconds
    ? '冷卻中 ' + seconds + ' 秒' : '餵食一次';
}

function showState(state) {
  current = state;
  ready = true;
  connection.dataset.online = 'true';
  connection.classList.remove('offline');
  connectionText.textContent = 'UNO Q 已連線';
  availableAt = Date.now() + Math.max(0, state.wait_ms);
  if (state.qte) {
    qteAnchor = state.sampleAt - state.qte.elapsed_ms;
    const qte = state.qte;
    if (tapRound !== qte.round) {
      tapRound = qte.round;
      localTaps = qte.taps;
    } else if (qte.notice === 2 && !qte.taps && !qtePending) localTaps = 0;
    const mode = qte.mode;
    configureVisual(qte);
    document.querySelector('#qte-info').textContent = '第 ' + (qte.round + 1) + ' / ' + qte.rounds + ' 輪　失誤 ' + qte.misses + ' / 2' +
      (mode === 'taps' ? '　連按 ' + localTaps + ' / ' + qte.tap_goal : '');
  } else {
    tapRound = -1;
    localTaps = 0;
  }
  const total = countBits(state.tank_mask);
  emptyFish.hidden = state.owned_mask !== 0;
  fishingPanel.dataset.phase = state.fishing_phase;
  if (state.fishing_region !== null && state.fishing_region !== undefined)
    regionSelect.value = String(state.fishing_region);
  qteSteps.forEach((step, index) => step.classList.toggle('complete', Boolean(state.qte && index < state.qte.round)));
  document.querySelector('#tank-count').textContent = total;
  document.querySelector('#collection-count').textContent = countBits(state.owned_mask & ~state.tank_mask);
  const result = state.fishing_result;
  if (!result) lastFishingResult = null;
  if (state.fishing_phase === 'idle' && result) {
    const key = result.outcome + ':' + (result.fish_id ?? '');
    if (key !== lastFishingResult) {
      lastFishingResult = key;
      message.textContent = result.outcome === 'caught' ? '釣到 ' + names[result.fish_id]
        : result.outcome === 'early' ? '收竿過早'
        : result.outcome === 'pull_failed' ? '拉線失敗' : '錯過收竿時機';
    }
  }
  rows.forEach(({status}, id) => {
    status.textContent = fishCatalog.regions[fishCatalog.fish[id].region] + ' · ' +
      (state.tank_mask & (1 << id) ? '魚缸內' : '收藏中');
  });
  controls();
}

async function request(path, data) {
  const started = performance.now();
  const options = data === undefined ? {} : {
    method: 'POST', headers: {'Content-Type': 'application/json'}, body: JSON.stringify(data)
  };
  const response = await fetch(path, options);
  const result = await response.json();
  if (!response.ok) throw new Error(result.error || '操作失敗。');
  result.sampleAt = (started + performance.now()) / 2;
  return result;
}

async function refresh() {
  if (busy || qtePending) return;
  const version = revision;
  try {
    const state = await request('/api/state');
    if (version === revision && !busy) showState(state);
  } catch (error) {
    if (version === revision && !busy) {
      ready = false; connection.dataset.online = 'false'; connection.classList.add('offline');
      connectionText.textContent = '連線中斷'; message.textContent = error.message;
    }
  } finally { controls(); }
}

async function action(path, data) {
  if (busy || !ready) return;
  busy = true;
  revision++;
  message.textContent = '';
  controls();
  try { showState(await request(path, data)); }
  catch (error) { message.textContent = error.message; }
  finally { busy = false; controls(); }
}

feed.addEventListener('click', () => action('/api/feed', {}));
emptyAction.addEventListener('click', () => {
  fishingPanel.scrollIntoView({behavior: 'smooth', block: 'center'});
  fish.focus({preventScroll: true});
});
regionSelect.addEventListener('change', controls);
fish.addEventListener('click', () => action('/api/fishing/start', {region: Number(regionSelect.value)}));
reel.addEventListener('click', () => action('/api/fishing/reel', {}));
function sendQteInput(input) {
  const round = current?.qte?.round;
  if (round === undefined) return;
  qtePending++;
  revision++;
  qteQueue = qteQueue.then(async () => {
    if (current?.qte?.round !== round) return;
    await request('/api/fishing/input', {action: input, round});
  }).catch(error => {
    localTaps = 0;
    message.textContent = error.message;
  }).finally(() => {
    qtePending--;
    revision++;
    if (!qtePending) refresh();
  });
}
function beginHold() {
  if (localHoldStart !== null) return;
  localHoldStart = performance.now();
  sendQteInput('hold_start');
}
function endHold(cancel) {
  if (localHoldStart === null) return;
  const duration = performance.now() - localHoldStart;
  localHoldStart = null;
  if (current?.qte?.mode === 'hold' && duration <= current.qte.hold_limit_ms)
    sendQteInput(cancel ? 'hold_cancel' : 'hold_release');
}
pull.addEventListener('pointerdown', event => {
  if (current?.qte?.mode !== 'hold' || pull.disabled || event.button !== 0 || holdPointer !== null) return;
  event.preventDefault();
  holdPointer = event.pointerId;
  pull.setPointerCapture(event.pointerId);
  beginHold();
});
function finishPointer(event, cancel) {
  if (event.pointerId !== holdPointer) return;
  holdPointer = null;
  endHold(cancel);
}
pull.addEventListener('pointerup', event => finishPointer(event, false));
pull.addEventListener('pointercancel', event => finishPointer(event, true));
pull.addEventListener('lostpointercapture', event => finishPointer(event, true));
pull.addEventListener('keydown', event => {
  if (current?.qte?.mode !== 'hold' || ![' ', 'Enter'].includes(event.key)) return;
  event.preventDefault();
  if (!event.repeat && !pull.disabled) { holdKey = true; beginHold(); }
});
pull.addEventListener('keyup', event => {
  if (!holdKey || ![' ', 'Enter'].includes(event.key)) return;
  event.preventDefault();
  holdKey = false;
  endHold(false);
});
window.addEventListener('blur', () => {
  if (holdKey || holdPointer !== null) {
    holdKey = false;
    holdPointer = null;
    endHold(true);
  }
});
pull.addEventListener('click', () => {
  const qte = current?.qte;
  if (!qte || qte.mode === 'hold') return;
  if (qte.mode === 'taps') {
    if (localTaps >= qte.tap_goal) return;
    localTaps++;
  }
  sendQteInput('press');
});
function animateQte(now) {
  const qte = current && current.fishing_phase === 'pulling' && current.qte;
  if (qte) {
    const elapsed = Math.max(0, now - qteAnchor);
    let inZone = false;
    if (qte.mode === 'hold') {
      const heldMs = localHoldStart !== null ? now - localHoldStart : qte.held ? elapsed : 0;
      const jaw = 72 * Math.min(1, heldMs / qte.hold_limit_ms);
      attr('jaw-left', {transform: 'translate(' + jaw + ' 0)'});
      attr('jaw-right', {transform: 'translate(' + (-jaw) + ' 0)'});
      inZone = heldMs >= qte.hold_min_ms && heldMs <= qte.hold_max_ms;
      document.querySelector('#pull-label').textContent = localHoldStart !== null ? '放開拉線' : '按住拉線';
      pull.disabled = !ready || busy || (localHoldStart === null && !qte.held && elapsed < 300);
    } else if (qte.mode === 'taps') {
      tapBubbles.forEach((bubble, index) => bubble.classList.toggle('filled', index < localTaps));
      inZone = localTaps > 0;
      pull.disabled = !ready || busy || localTaps >= qte.tap_goal || (localTaps === 0 && elapsed < 300);
    } else {
      const p = Math.floor(elapsed) % qte.period_ms;
      const position = Math.floor((p * 2 <= qte.period_ms ? p : qte.period_ms-p) * 2000 / qte.period_ms);
      if (qte.challenge === 0) {
        const x = 24 + 272 * position / 1000;
        attr('wave-dot', {cx: x, cy: waveY(x)});
      } else if (qte.challenge === 2) {
        attr('dial-needle', {transform: 'rotate(' + (-140 + 280*position/1000) + ' 160 76)'});
      } else {
        attr('meter-needle', {transform: 'translate(0 ' + (60 - 120*position/1000) + ')'});
      }
      inZone = position >= qte.zone_start && position <= qte.zone_end;
      pull.disabled = !ready || busy || elapsed < 300 || elapsed >= qte.timeout_ms;
    }
    pull.classList.toggle('in-zone', inZone);
  } else {
    pull.disabled = true;
    pull.classList.remove('in-zone');
  }
  requestAnimationFrame(animateQte);
}
requestAnimationFrame(animateQte);
setInterval(controls, 250);
async function poll() {
  await refresh();
  setTimeout(poll, current && current.fishing_phase !== 'idle' ? 300 : 1500);
}
poll();

async function pollFrameStats() {
  const label = document.querySelector('#frame-stats');
  try {
    const response = await fetch('/api/performance');
    if (!response.ok) throw new Error('stats unavailable');
    const stats = await response.json();
    label.textContent = stats.fps > 0 ? '螢幕 ' + stats.fps.toFixed(1) + ' FPS' : '螢幕更新中';
    label.title = '每幀繪圖 ' + stats.render_ms + ' ms，傳輸 ' + stats.transfer_ms +
      ' ms，' + stats.windows_per_frame + ' 個視窗，' +
      (stats.pixel_bytes_per_frame / 1024).toFixed(1) + ' KiB';
  } catch {
    label.textContent = '螢幕更新 —';
  }
  setTimeout(pollFrameStats, 8000);
}
pollFrameStats();
