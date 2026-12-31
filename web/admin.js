// 「管理」: 書誌の控え、QR ラベルの印刷、借りた人の QR を読んでの返却
import { scan } from './scan.js';
import { $, put, reason, request, send, show, showList, toast } from './session.js';

const chosen = new Set(); // 印刷に選んだ機材の QR 文字列。一覧を取り直しても残す

const boxes = () => [...document.querySelectorAll('#equipmentList input')];

function showChosen() {
  $('#selectedCount').textContent = String(chosen.size);
  $('#printSelected').disabled = chosen.size === 0;
}

export async function openAdmin() {
  await showList($('#equipmentList'), '/screen/equipment');
  if (!$('#equipmentList')) return;
  const known = new Set(boxes().map((box) => box.value));
  for (const code of chosen) if (!known.has(code)) chosen.delete(code);
  for (const box of boxes()) box.checked = chosen.has(box.value);
  showChosen();
}

function print(codes) {
  if (boxes().length === 0 || codes?.length === 0) {
    toast('印刷対象がありません', 'err');
    return;
  }
  const address = codes ? `/labels#${encodeURIComponent(JSON.stringify(codes))}` : '/labels';
  if (!window.open(address, '_blank')) {
    alert('ポップアップがブロックされました。 ブラウザ設定で許可してください。');
  }
}

async function warmBooks() {
  const isbns = $('#bulkBooks').value.split(/\r?\n/).map((line) => line.trim()).filter(Boolean);
  if (isbns.length === 0) {
    toast('ISBN がありません', 'err');
    return;
  }
  const result = $('#bulkBooksResult');
  result.textContent = '取得中…';
  $('#bulkBooksSubmit').disabled = true;
  try {
    await show(result, '/screen/books', { method: 'POST', body: { isbns } });
    const total = result.querySelectorAll('li').length;
    const ok = result.querySelectorAll('li.ok').length;
    toast(`書籍キャッシュ: ${ok} / ${total}`, ok === total ? 'ok' : '');
  } catch (error) {
    result.replaceChildren();
    toast(error.status === 403 ? '管理者のみ実行できます' : 'キャッシュ取得に失敗しました', 'err');
  }
  if ($('#bulkBooksSubmit')) $('#bulkBooksSubmit').disabled = false;
}

// ── 返却: 借りた人の QR を読み、返すものを選ぶ ──
let returnToken = null;

const picked = () =>
  [...document.querySelectorAll('#returnResult input:checked')].map((box) => Number(box.value));

function closeReturn() {
  returnToken = null;
  $('#returnResult').replaceChildren();
  $('#returnResult').hidden = true;
}

async function showReturn(token) {
  try {
    const content = await request('/screen/return', { method: 'POST', body: { token } });
    put($('#returnResult'), await content.text());
    $('#returnResult').hidden = false;
    returnToken = token;
  } catch (error) {
    toast(
      error.status === 404
        ? 'QR が無効または期限切れです'
        : `スキャン結果の解決に失敗しました (${reason(error)})`,
      'err',
    );
  }
}

async function scanReturn() {
  closeReturn();
  try {
    await scan($('#returnScanner'), 'qr', showReturn);
  } catch {
    toast('カメラを起動できませんでした', 'err');
  }
}

async function confirmReturn(button) {
  const loanIds = picked();
  if (!returnToken || loanIds.length === 0) return;
  button.disabled = true;
  try {
    const { returned, skipped } = await send('/api/returns/confirm', { token: returnToken, loanIds });
    const left = skipped.length ? ` (スキップ ${skipped.length})` : '';
    toast(`${returned.length} 件を返却しました${left}`, 'ok');
    closeReturn();
  } catch (error) {
    toast(`返却に失敗しました (${reason(error)})`, 'err');
    button.disabled = picked().length === 0;
  }
}

export function startAdmin() {
  $('#equipmentList').addEventListener('change', ({ target }) => {
    if (target.checked) chosen.add(target.value);
    else chosen.delete(target.value);
    showChosen();
  });
  $('#printAll').addEventListener('click', () => print());
  $('#printSelected').addEventListener('click', () =>
    print(boxes().filter((box) => box.checked).map((box) => box.value)),
  );
  $('#bulkBooksSubmit').addEventListener('click', warmBooks);
  $('#scanReturn').addEventListener('click', scanReturn);
  $('#returnResult').addEventListener('change', () => {
    $('[data-confirm-return]').disabled = picked().length === 0;
  });
  $('#returnResult').addEventListener('click', ({ target }) => {
    if (target.matches('[data-confirm-return]')) void confirmReturn(target);
    if (target.matches('[data-cancel-return]')) closeReturn();
  });
}
