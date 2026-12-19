const ui = new WebUI();
const feedButton = document.querySelector('#feed');
const colors = [...document.querySelectorAll('[data-palette]')];
const connection = document.querySelector('#connection');
const message = document.querySelector('#message');
const cooldown = document.querySelector('#cooldown');
let connected = false;
let ready = false;
let pending = false;
let availableAt = 0;
let pendingTimer;

function updateControls() {
  const seconds = Math.max(0, Math.ceil((availableAt - Date.now()) / 1000));
  feedButton.disabled = !connected || !ready || pending || seconds > 0;
  colors.forEach(button => { button.disabled = !connected || !ready || pending; });
  cooldown.textContent = seconds > 0 ? `冷卻中，請等 ${seconds} 秒。` : '此版本只在螢幕播放動畫。';
}

function sendAction(event, data) {
  pending = true;
  updateControls();
  ui.send_message(event, data);
  clearTimeout(pendingTimer);
  pendingTimer = setTimeout(() => {
    pending = false;
    ready = false;
    message.textContent = '操作回應逾時，請確認狀態。';
    if (connected) ui.send_message('get_state');
    updateControls();
  }, 10000);
}

ui.on_connect(() => {
  connected = true;
  ready = false;
  connection.textContent = '已連線，讀取狀態中';
  message.textContent = '';
  ui.send_message('get_state');
  updateControls();
});
ui.on_disconnect(() => {
  connected = false;
  ready = false;
  pending = false;
  clearTimeout(pendingTimer);
  connection.textContent = '連線中斷';
  updateControls();
});
ui.on_message('aquarium_state', state => {
  if (!connected) return;
  pending = false;
  clearTimeout(pendingTimer);
  ready = true;
  connection.textContent = '● UNO Q 已連線';
  document.querySelector('#count').textContent = state.count;
  availableAt = Date.now() + Math.max(0, state.wait_ms);
  colors.forEach(button => button.setAttribute('aria-pressed', String(Number(button.dataset.palette) === state.palette)));
  updateControls();
});
ui.on_message('aquarium_error', error => {
  pending = false;
  clearTimeout(pendingTimer);
  message.textContent = error.message;
  if (!ready && connected) {
    connection.textContent = '讀取失敗，重試中';
    setTimeout(() => { if (connected && !ready) ui.send_message('get_state'); }, 3000);
  }
  updateControls();
});
feedButton.addEventListener('click', () => {
  message.textContent = '';
  sendAction('simulate_feed');
});
colors.forEach(button => button.addEventListener('click', () => {
  message.textContent = '';
  sendAction('set_palette', {palette: Number(button.dataset.palette)});
}));
setInterval(updateControls, 250);
