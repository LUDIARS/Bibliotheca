// 画面の操作をひととおり行い、見た目と、台帳に残った結果を確かめる
import assert from 'node:assert/strict';
import { tokenFor } from '../parity/lib/identity.mjs';
import { filmBarcode, filmQr } from './camera.mjs';
import { until } from './chrome.mjs';

const ISBN = '9784000000000';

const click = (page, selector) => page.run((wanted) => document.querySelector(wanted).click(), selector);
const write = (page, selector, value) => page.run((wanted, text) => {
  const box = document.querySelector(wanted);
  box.value = text;
  box.dispatchEvent(new Event('input', { bubbles: true }));
}, selector, value);
const textOf = (page, selector) => page.run((wanted) => document.querySelector(wanted).textContent, selector);
const says = (selector, text) => [(wanted, expected) => document.querySelector(wanted)?.textContent.includes(expected), selector, text];
const isShown = (selector) => [(wanted) => document.querySelector(wanted)?.checkVisibility(), selector];
const isHidden = (selector) => [(wanted) => !document.querySelector(wanted).checkVisibility(), selector];

async function checkWidth(page, name) {
  assert(await page.run(() => document.documentElement.scrollWidth <= window.innerWidth), `${name}: 横にはみ出す`);
}

async function signIn(page, url, user) {
  await page.goto('about:blank'); // # の後ろだけの違いだと、読み直しにならない
  await page.goto(`${url}/#token=${encodeURIComponent(tokenFor(user))}`);
  await until(page, `${user} の画面`, ...says('#account', `${user} さん`));
  assert.equal(await page.run(() => location.hash), '', 'token が URL に残っている');
}

async function checkSignIn(page, { url }) {
  await until(page, 'サインインの案内', ...isShown('#signInLink'));
  const link = new URL(await page.run(() => document.querySelector('#signInLink').href));
  assert.equal(link.pathname, '/auth/login');
  assert.equal(link.searchParams.get('project'), 'bibliotheca');
  await checkWidth(page, 'サインイン');
  // 期限の切れた token は捨てて、案内に戻る
  await page.goto('about:blank');
  await page.goto(`${url}/#token=old`);
  await until(page, 'サインインの案内', ...isShown('#signInLink'));
  assert.equal(await page.run(() => localStorage.length), 0);
}

const isCameraOff = (selector) => [(wanted) => {
  const video = document.querySelector(`${wanted} video`);
  return !video.checkVisibility() && !video.srcObject?.active;
}, selector];

async function checkBorrow(page, { url, camera, rows, ask, picture }) {
  await signIn(page, url, 'ann');
  assert.equal(await page.run(() => document.querySelector('[data-tab="admin"]')), null);
  await picture('borrow');
  await checkWidth(page, '借りる');

  filmBarcode(camera, ISBN);
  await click(page, '#scanBook');
  await until(page, 'バーコードの本', ...says('#lookupResult', '見本の本 "1"'));
  assert.equal(await page.run(() => document.querySelector('#itemKey').value), ISBN);
  await until(page, 'カメラが止まる', ...isCameraOff('#borrowScanner'));
  await write(page, '#note', '<b>第3章</b>まで');
  await write(page, '#dueAt', '2030-01-31');
  await picture('lookup');
  await click(page, '#borrow');
  await until(page, '借りた知らせ', ...says('#toast', `借りました: ${ISBN}`));
  const [loan] = rows().loan.slice(-1);
  assert.deepEqual([loan.external_key, loan.borrower_user_id, loan.note, loan.due_at], [ISBN, 'ann', '<b>第3章</b>まで', '2030-01-31']);

  await write(page, '#itemKey', ISBN);
  await click(page, '#lookUp');
  await until(page, '確かめ終わる', () => !document.querySelector('#borrow').disabled);
  await click(page, '#borrow');
  await until(page, '貸出中の知らせ', ...says('#toast', '既に貸出中です'));
  await write(page, '#itemKey', 'BB-NONE');
  assert(await page.run(() => document.querySelector('#borrow').disabled), '確かめていないものを借りられる');
  await page.run(() => { document.querySelector('#itemSource').value = 'equipment'; });
  await click(page, '#lookUp');
  await until(page, '未登録の知らせ', ...says('#lookupResult', '未登録の機材です'));

  // 印刷するラベルの QR を、そのままカメラに写す
  filmQr(camera, await ask('boss', 'POST', '/screen/labels', { codes: ['BB-CAM-1'] }));
  await click(page, '#scanEquipment');
  await until(page, 'QR の機材', ...says('#lookupResult', '4K & <三脚>'));
  await click(page, '#borrow');
  await until(page, '借りた知らせ', ...says('#toast', '借りました: BB-CAM-1'));

  // 途中でやめれば、カメラは止まり、何も読まない
  await click(page, '#scanEquipment');
  await until(page, 'カメラ', ...isShown('#borrowScanner'));
  await click(page, '#borrowScanner [data-stop-scan]');
  await until(page, 'カメラが止まる', ...isCameraOff('#borrowScanner'));
}

async function checkMine(page, { picture }) {
  await click(page, '[data-tab="mine"]');
  await until(page, '借りているもの', () => document.querySelectorAll('#mineList .loan-item').length === 2);
  await until(page, '返却の QR', ...isShown('#returnQr svg'));
  const seconds = Number(await textOf(page, '#returnQrCountdown'));
  assert(seconds > 40 && seconds <= 60, `残りの秒数が ${seconds}`);
  assert((await textOf(page, '#mineList')).includes('📝 <b>第3章</b>まで'));
  assert(!(await textOf(page, '#mineList time')).includes('T'), '時刻が、見る人の時計の表示になっていない');
  await picture('mine');
  await checkWidth(page, '自分の貸出');
  const before = await page.run(() => document.querySelector('#returnQr svg').outerHTML);
  await click(page, '#returnQrRefresh');
  await until(page, '新しい QR', (old) => ![old, undefined].includes(document.querySelector('#returnQr svg')?.outerHTML), before);
  await click(page, '#includeReturned');
  await until(page, '返したものも入る', () => document.querySelectorAll('#mineList .loan-item').length === 3);
  await click(page, '[data-tab="open"]');
  await until(page, '貸出中の一覧', () => document.querySelectorAll('#openList .loan-item').length === 3);
  assert.equal(await page.run(() => document.querySelector('[data-return]')), null, '返却のボタンが、管理者でない人に出ている');
}

async function checkAdminReturn(page, { url, camera, rows, ask, picture }) {
  await signIn(page, url, 'boss');
  await click(page, '[data-tab="open"]');
  await until(page, '返却のボタン', () => document.querySelectorAll('#openList [data-return]').length === 3);
  await picture('open');
  await page.run(() => [...document.querySelectorAll('#openList .loan-item')].find((item) => item.textContent.includes('BB-LOST')).querySelector('button').click());
  await until(page, '返した知らせ', ...says('#toast', '返却しました'));
  assert.deepEqual(page.questions, ['このアイテムを返却済にしますか?']);
  await until(page, '減った一覧', () => document.querySelectorAll('#openList .loan-item').length === 2);

  await click(page, '[data-tab="admin"]');
  filmQr(camera, await ask('ann', 'POST', '/screen/return-qr'));
  await click(page, '#scanReturn');
  await until(page, '借りた人の一覧', ...says('#returnResult', 'ann さん の貸出中アイテム'));
  assert(await page.run(() => document.querySelector('[data-confirm-return]').disabled));
  await page.run(() => [...document.querySelectorAll('#returnResult li')].find((item) => item.textContent.includes('カメラ')).querySelector('input').click());
  await page.run(() => document.querySelector('#returnResult').scrollIntoView());
  await picture('return');
  await click(page, '[data-confirm-return]');
  await until(page, '返した知らせ', ...says('#toast', '1 件を返却しました'));
  await until(page, '一覧が閉じる', ...isHidden('#returnResult'));
  assert.deepEqual(rows().loan.filter((loan) => !loan.returned_at).map((loan) => loan.external_key), [ISBN]);
}

async function checkAdminItems(page, { url, picture }) {
  await until(page, '機材の一覧', () => document.querySelectorAll('#equipmentList .equip-item').length === 2);
  await write(page, '#bulkBooks', `${ISBN}\n\n9780000000000`);
  await click(page, '#bulkBooksSubmit');
  await until(page, '控えの結果', ...says('#bulkBooksResult', '1 / 2 件キャッシュ済'));
  await page.run(() => document.querySelector('#equipmentList input[value="BB-MIC-1"]').click());
  assert.equal(await textOf(page, '#selectedCount'), '1');
  await page.run(() => window.scrollTo(0, 0));
  await picture('admin');
  await checkWidth(page, '管理');
  const address = await page.run(() => {
    let opened = '';
    window.open = (to) => { opened = to; return window; };
    document.querySelector('#printSelected').click();
    return opened;
  });
  await page.goto(url + address);
  await until(page, '選んだラベルだけ', ...says('#labels', 'QR Labels — 1 items'));
  assert((await textOf(page, '.label')).includes('マイク'));
  await page.goto(`${url}/labels`);
  await until(page, 'すべてのラベル', ...says('#labels', 'QR Labels — 2 items'));
  await page.resize({ width: 900, height: 600 });
  await picture('labels');
}

async function checkPanel(page, { url, rows, picture }) {
  await page.goto(`${url}/declarative.html`);
  await until(page, '宣言の画面', ...says('.corpus-panel-title', '蔵書・機材 貸出'));
  await page.run(() => { document.querySelector('[name="source"]').value = 'equipment'; });
  await write(page, '[name="external_key"]', 'BB-MIC-1');
  await page.run(() => document.querySelector('.corpus-form').requestSubmit());
  await until(page, '記録した知らせ', ...says('.corpus-status.ok', '貸出を記録しました'));
  await picture('declarative');
  const [loan] = rows().loan.slice(-1);
  assert.deepEqual([loan.external_key, loan.borrower_user_id, loan.due_at], ['BB-MIC-1', 'boss', null]);
  await page.run(() => [...document.querySelectorAll('.corpus-list-item')].find((item) => item.textContent.includes('BB-MIC-1')).querySelector('button').click());
  await until(page, '返した知らせ', ...says('.corpus-status.ok', '返却しました'));
  assert.equal(page.questions.at(-1), '返却済みにしますか?');
}

export async function runScenario(page, tools) {
  await checkSignIn(page, tools);
  await checkBorrow(page, tools);
  await checkMine(page, tools);
  await checkAdminReturn(page, tools);
  await checkAdminItems(page, tools);
  await checkPanel(page, tools);
}
