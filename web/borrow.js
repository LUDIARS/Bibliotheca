// 「借りる」: カメラか手入力で key を入れ、中身を確かめてから借りる
import { scan } from './scan.js';
import { $, reason, request, put, send, toast } from './session.js';

const NOT_FOUND = {
  book: '書誌が見つかりませんでした (OpenBD 未登録の可能性)',
  equipment: '未登録の機材です。 admin に登録を依頼してください',
};

let found = null; // 確かめ終わった {source, key}

function say(text, isError = false) {
  const place = $('#lookupResult');
  place.textContent = text;
  place.className = isError ? 'lookup-result err' : 'lookup-result';
}

function forget() {
  found = null;
  $('#borrow').disabled = true;
  say('');
}

async function lookUp() {
  forget();
  const wanted = { source: $('#itemSource').value, key: $('#itemKey').value.trim() };
  if (!wanted.key) {
    say('key を入力してください', true);
    return;
  }
  say('照会中…');
  const isCurrent = () =>
    $('#itemKey')?.value.trim() === wanted.key && $('#itemSource').value === wanted.source;
  try {
    const content = await (await request(`/screen/lookup?${new URLSearchParams(wanted)}`)).text();
    if (!isCurrent()) return;
    put($('#lookupResult'), content);
    found = wanted;
    $('#borrow').disabled = false;
  } catch (error) {
    if (isCurrent()) say(error.status === 404 ? NOT_FOUND[wanted.source] : '照会に失敗しました', true);
  }
}

async function borrow() {
  if (!found) return;
  const { source, key } = found;
  $('#borrow').disabled = true;
  try {
    await send('/api/loans', {
      source,
      external_key: key,
      due_at: $('#dueAt').value || null,
      note: $('#note').value.trim() || null,
    });
    toast(`借りました: ${key}`, 'ok');
    for (const id of ['#itemKey', '#note', '#dueAt']) $(id).value = '';
    forget();
  } catch (error) {
    toast(
      error.status === 409 ? 'このアイテムは既に貸出中です' : `貸出に失敗しました (${reason(error)})`,
      'err',
    );
    if ($('#borrow')) $('#borrow').disabled = !found;
  }
}

async function scanInto(kind, source) {
  try {
    await scan($('#borrowScanner'), kind, (text) => {
      $('#itemKey').value = text;
      $('#itemSource').value = source;
      void lookUp();
    });
  } catch (error) {
    toast(`カメラを開けませんでした: ${error.message}`, 'err');
  }
}

export function startBorrow() {
  $('#scanBook').addEventListener('click', () => scanInto('book', 'book'));
  $('#scanEquipment').addEventListener('click', () => scanInto('qr', 'equipment'));
  $('#lookUp').addEventListener('click', lookUp);
  $('#borrow').addEventListener('click', borrow);
  $('#itemKey').addEventListener('input', forget);
  $('#itemSource').addEventListener('change', forget);
}
