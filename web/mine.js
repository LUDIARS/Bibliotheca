// 「自分の貸出」: 借りているものの一覧と、返すときに見せる QR。QR は期限の前に出し直す
import { $, sayIn, show, showList } from './session.js';

const RENEW_BEFORE_MS = 10_000;
const SHORTEST_MS = 5_000;

let renewTimer = 0;
let countdownTimer = 0;
let turn = 0;

export function leaveMine() {
  turn += 1;
  clearTimeout(renewTimer);
  clearInterval(countdownTimer);
}

async function renewQr() {
  leaveMine();
  const mine = turn;
  const place = $('#returnQr');
  sayIn(place, '発行中…');
  try {
    const next = document.createElement('div');
    await show(next, '/screen/return-qr', { method: 'POST' });
    if (mine !== turn) return;
    place.replaceChildren(...next.childNodes);
    const expiresAt = new Date($('[data-expires-at]', place).dataset.expiresAt).getTime();
    renewTimer = setTimeout(renewQr, Math.max(expiresAt - Date.now() - RENEW_BEFORE_MS, SHORTEST_MS));
    const count = () => {
      const seconds = Math.max(0, Math.ceil((expiresAt - Date.now()) / 1000));
      $('#returnQrCountdown').textContent = String(seconds);
    };
    count();
    countdownTimer = setInterval(count, 500);
  } catch {
    if (mine !== turn || !place.isConnected) return;
    sayIn(place, 'QR 発行に失敗しました');
    $('#returnQrCountdown').textContent = '--';
  }
}

const showMine = () =>
  showList($('#mineList'), $('#includeReturned').checked ? '/screen/mine?all=1' : '/screen/mine');

export function openMine() {
  void showMine();
  void renewQr();
}

export function startMine() {
  $('#includeReturned').addEventListener('change', showMine);
  $('#returnQrRefresh').addEventListener('click', renewQr);
}
