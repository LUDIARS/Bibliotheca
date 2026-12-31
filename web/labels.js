// QR ラベルの印刷。# の後ろに機材の QR 文字列の並び (JSON) があれば、それだけを出す
import { $, reason, show, token } from './session.js';

const wanted = decodeURIComponent(location.hash.slice(1));

$('#print').addEventListener('click', () => window.print());
$('#close').addEventListener('click', () => window.close());

if (!token()) {
  $('#labels').textContent = 'サインインしてから開いてください';
} else {
  const body = wanted ? { codes: JSON.parse(wanted) } : {};
  show($('#labels'), '/screen/labels', { method: 'POST', body }).catch((error) => {
    $('#labels').textContent = `読み込みに失敗しました (${reason(error)})`;
  });
}
