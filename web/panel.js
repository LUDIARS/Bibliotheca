// Corpus に渡す宣言だけで描いた貸出の画面。C++ が描いた部品の、送信と操作だけをここで受ける
import { $, reason, send, show, showSignIn, token } from './session.js';

const root = $('#root');

function say(place, text, kind) {
  const line = $('.corpus-status', place.closest('.corpus-section'));
  line.textContent = text;
  line.className = `corpus-status ${kind}`;
}

const section = (index) => root.querySelectorAll('.corpus-section')[index];

// 送って、画面を取り直して、同じ所に結果を出す
async function act(place, path, body, success) {
  const at = [...root.querySelectorAll('.corpus-section')].indexOf(place.closest('.corpus-section'));
  try {
    await send(path, body);
    await show(root, '/screen/panel');
    say(section(at).firstChild, success, 'ok');
  } catch (error) {
    if (place.isConnected) say(place, `失敗 (${reason(error)})`, 'err');
  }
}

root.addEventListener('submit', (event) => {
  event.preventDefault();
  const form = event.target;
  const values = [...new FormData(form)].filter(([, value]) => value !== '');
  void act(form, form.dataset.submit, Object.fromEntries(values), form.dataset.success);
});

root.addEventListener('click', ({ target }) => {
  const { post, confirm: question, success } = target.dataset;
  if (post && (!question || confirm(question))) void act(target, post, undefined, success);
});

if (!token()) {
  showSignIn();
} else {
  show(root, '/screen/panel').catch((error) => {
    if (error.status !== 401) root.textContent = `読み込みに失敗しました (${reason(error)})`;
  });
}
