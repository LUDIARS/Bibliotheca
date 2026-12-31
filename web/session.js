// 画面の共通部品: サインインの token、サーバーへの要求、サーバーが作った HTML の入れ方。
// HTML はすべて C++ 側 (native/src/screens) が作り、値のエスケープもそこで済んでいる
const TOKEN_KEY = 'bibliotheca:cernere_token';

export const $ = (selector, root = document) => root.querySelector(selector);

// Cernere から戻ったときは、URL の # の後ろに token が付いている。取り込んで、URL からは消す
export function token() {
  const arrived = location.hash.match(/token=([^&]+)/);
  if (arrived) {
    localStorage.setItem(TOKEN_KEY, decodeURIComponent(arrived[1]));
    history.replaceState(null, '', location.pathname + location.search);
  }
  return localStorage.getItem(TOKEN_KEY);
}

export class RequestError extends Error {
  constructor(status, code) {
    super(code ?? `HTTP ${status}`);
    this.status = status;
    this.code = code;
  }
}

export function showSignIn() {
  localStorage.removeItem(TOKEN_KEY);
  for (const place of [$('#shell'), $('#account'), $('#root')]) place?.replaceChildren();
  $('#signIn').hidden = false;
}

// 断られたら RequestError。401 (期限切れなど) のときは、サインインの案内に戻す
export async function request(path, { method = 'GET', body } = {}) {
  const headers = { authorization: `Bearer ${token() ?? ''}` };
  if (body !== undefined) headers['content-type'] = 'application/json';
  const response = await fetch(path, {
    method,
    headers,
    body: body === undefined ? undefined : JSON.stringify(body),
  });
  if (response.ok) return response;
  if (response.status === 401) showSignIn();
  const detail = await response.json().catch(() => null);
  throw new RequestError(response.status, detail?.error);
}

export async function send(path, body) {
  return (await request(path, { method: 'POST', body })).json();
}

export function put(place, content) {
  place.innerHTML = content;
  for (const time of place.querySelectorAll('time[datetime]')) {
    const at = new Date(time.dateTime);
    if (!Number.isNaN(at.getTime())) time.textContent = at.toLocaleString();
  }
}

// サーバーが作った断片を取ってきて入れる
export async function show(place, path, options) {
  put(place, await (await request(path, options)).text());
}

export function sayIn(place, text, tag = 'span') {
  const line = document.createElement(tag);
  line.className = 'muted';
  line.textContent = text;
  place.replaceChildren(line);
}

// 一覧 (ul) を取り直す。続けて押されたときは、最後の 1 回だけを出す
const newest = new WeakMap();
export async function showList(list, path) {
  const turn = {};
  newest.set(list, turn);
  sayIn(list, '読み込み中…', 'li');
  try {
    const content = await (await request(path)).text();
    if (newest.get(list) === turn) put(list, content);
  } catch {
    if (newest.get(list) === turn) sayIn(list, '読み込みに失敗しました', 'li');
  }
}

let toastTimer = 0;
export function toast(text, kind = '') {
  const place = $('#toast');
  place.textContent = text;
  place.className = `toast ${kind}`.trim();
  place.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => {
    place.hidden = true;
  }, 2500);
}

export const reason = (error) => error.code ?? error.status ?? '?';
