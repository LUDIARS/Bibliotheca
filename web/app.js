// 最初の画面。サインインを確かめて、タブと 4 つの画面を動かす
import { openAdmin, startAdmin } from './admin.js';
import { startBorrow } from './borrow.js';
import { leaveMine, openMine, startMine } from './mine.js';
import { stopScan } from './scan.js';
import { $, send, show, showList, showSignIn, toast, token } from './session.js';

const showOpen = () => showList($('#openList'), '/screen/open');

const OPENING = { mine: openMine, open: showOpen, admin: openAdmin };

function select(name) {
  stopScan();
  leaveMine();
  for (const tab of document.querySelectorAll('.tab')) {
    tab.classList.toggle('active', tab.dataset.tab === name);
  }
  for (const view of document.querySelectorAll('.view')) view.hidden = view.dataset.view !== name;
  void OPENING[name]?.();
}

async function returnLoan(button) {
  if (!confirm('このアイテムを返却済にしますか?')) return;
  button.disabled = true;
  try {
    await send(`/api/loans/${button.dataset.return}/return`);
    toast('返却しました', 'ok');
    void showOpen();
  } catch (error) {
    toast(error.status === 403 ? '返却は管理者のみ実行できます' : '返却に失敗しました', 'err');
    button.disabled = false;
  }
}

async function start() {
  if (!token()) {
    showSignIn();
    return;
  }
  const shell = $('#shell');
  try {
    await show(shell, '/screen/shell');
  } catch (error) {
    if (error.status !== 401) toast('読み込みに失敗しました', 'err');
    return;
  }
  const account = $('[data-account]', shell);
  $('#account').replaceChildren(...account.childNodes);
  account.remove();
  shell.addEventListener('click', ({ target }) => {
    if (target.dataset.tab) select(target.dataset.tab);
    if (target.dataset.return) void returnLoan(target);
    if (target.matches('[data-stop-scan]')) stopScan();
  });
  startBorrow();
  startMine();
  if ($('#equipmentList')) startAdmin();
}

void start();
