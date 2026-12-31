// 見比べで流す要求。上から順に流すので、前の要求が書いたものが後の答えに出る
import { DELEGATION, tokenFor } from './identity.mjs';

const get = (path, headers = {}) => ({ method: 'GET', path, headers });
const send = (method, path, body, headers = {}) => ({ method, path, headers, body });
const as = (user, claims) => ({ authorization: `Bearer ${tokenFor(user, claims)}` });
const json = (value) => JSON.stringify(value);
const post = (user, path, value) => send('POST', path, json(value), { ...as(user), 'content-type': 'application/json' });

const BOOK = '9784000000000';
const borrow = (user, source, external_key, extra) => post(user, '/api/loans', { source, external_key, ...extra });
const missing = [undefined, 'null', '0', '""', 'false', '{', '[]', '"text"', '5'];

const anyone = [
  get('/.well-known/corpus-service.json'), get('/api/unknown'), get('/api/'), get('/unknown?x=1'), get('/api'),
  ...['favicon.svg', 'favicon.ico', 'icon-192.svg', 'icon-512.svg', 'apple-touch-icon.png', 'manifest.webmanifest', 'style.css'].map((file) => get(`/${file}`)),
  send('HEAD', '/style.css'), send('HEAD', '/api/unknown'), send('POST', '/unknown', ''), send('DELETE', '/api/loans'),
  send('OPTIONS', '/api/loans', undefined, { origin: 'https://corpus.example.test', 'access-control-request-method': 'POST', 'access-control-request-headers': 'authorization, content-type' }),
  send('OPTIONS', '/unknown'), send('OPTIONS', '/api/integrations/glab/me'),
];

const identity = [
  get('/api/me'), get('/api/me/'), get('/api/me', as('ann')), get('/api/me', as('boss')), send('HEAD', '/api/me', undefined, as('ann')),
  get('/api/me', { authorization: 'Bearer ' }), get('/api/me', { authorization: 'Bearer nothing' }), get('/api/me', { authorization: 'Basic x' }),
  get('/api/me', { authorization: `bearer  ${tokenFor('ann')} ` }), get('/api/me', { cookie: `a=1; cernere_token=${tokenFor('ann')}; b=2` }),
  get('/api/me', { cookie: 'xcernere_token=1' }), get('/api/me', { cookie: 'cernere_token=' }),
  ...[{ kind: 'project' }, { kind: undefined }, { sub: '' }, { sub: 5 }, { sub: undefined }, { aud: 'https://other.example.test' }, { aud: undefined },
    { exp: '2020-01-01T00:00:00.000Z' }, { exp: undefined }, { iat: '2999-01-01T00:00:00.000Z' }, { nbf: '2999-01-01T00:00:00.000Z' },
    { role: 5 }, { role: undefined }, { displayName: null }, { displayName: undefined }].map((claims) => get('/api/me', as('ann', claims))),
];

const items = [
  ...['/api/items/lookup', '/api/items/equipment', '/api/items/books', '/api/items/books/', '/api/items/books/x', '/api/loans/open', '/api/loans/mine'].map((path) => get(path)),
  ...['', '?source=cd', '?source=book', '?source=book&key=', `?source=book&key=${BOOK}`, '?source=book&key=978-4-00-000001-7', '?source=book&key=4-00-000000-X',
    '?source=book&key=9784000000024', '?source=book&key=1', '?source=book&key=%E6%9C%AC', '?source=book&key=5000000000', '?source=book&key=6000000000',
    '?source=equipment&key=BB-CAM-1', '?source=equipment&key=BB-MIC-1', '?source=equipment&key=bb-cam-1', '?source=equipment&source=book&key=BB-CAM-1',
    '?source=equipment&key=BB%2DCAM%2D1&key=2', '?source=equipment&key=BB-CAM-1%zz'].map((query) => get(`/api/items/lookup${query}`, as('ann'))),
  get('/api/items/equipment', as('ann')), get('/api/items/equipment/', as('ann')),
  post('boss', '/api/items/equipment', { qr_code: 'BB-NEW', name: 'x' }), post('ann', '/api/items/equipment/bulk', []), send('POST', '/api/items/equipment'),
  get('/api/items/books', as('ann')), get('/api/items/books/', as('ann')), get('/api/items/books/x', as('ann')), send('DELETE', '/api/items/books/x'),
  send('DELETE', '/api/items/books/x', undefined, as('ann')), post('ann', '/api/items/books', { isbn: BOOK }), send('POST', '/api/items/books', json({ isbn: BOOK })),
  ...missing.map((body) => send('POST', '/api/items/books', body, as('boss'))),
  ...['978-4-00-000000-0', BOOK, '9784000000017', '9784000000024', '1111111111', '123', '978 4 00 000000 0', 'ISBN9784000000000', '123456789012345678901', 5, null]
    .map((isbn) => post('boss', '/api/items/books', { isbn })),
  get('/api/items/books', as('ann')),
  ...missing.map((body) => send('POST', '/api/items/books/bulk', body, as('boss'))), post('ann', '/api/items/books/bulk', { isbns: [] }),
  post('boss', '/api/items/books/bulk', { isbns: [] }), post('boss', '/api/items/books/bulk', { isbns: 'x' }),
  post('boss', '/api/items/books/bulk', { isbns: ['978-4-00-000000-0', '1', '', 5, 1.5, null, true, {}, '4-00-000000-X'] }),
];

const loans = [
  ...missing.map((body) => send('POST', '/api/loans', body, as('ann'))),
  borrow('ann', 'cd', 'x'), borrow('ann', 'book', ''), borrow('ann', 'book', undefined), borrow('ann', 'book', '1'), borrow('ann', 'equipment', 'BB-NONE'),
  borrow('ann', 'book', BOOK, { due_at: '2026-02-01', note: '「メモ」\n<b>' }), borrow('ben', 'book', BOOK), borrow('ann', 'book', BOOK),
  borrow('ben', 'book', '978-4-00-000000-0'), borrow('ben', 'equipment', 'BB-CAM-1', { due_at: '', note: '' }), borrow('ann', 'equipment', 'BB-MIC-1', { due_at: null, borrower_user_id: 'x' }),
  borrow('boss', 'book', '9784000000017'),
  get('/api/loans/open', as('ann')), get('/api/loans/mine', as('ann')), get('/api/loans/mine?all=1', as('ann')), get('/api/loans/mine?all=0', as('ann')),
  get('/api/loans/mine?all=1&all=0', as('ann')), get('/api/loans/mine', as('new')), get('/api/items/books', as('ann')), get('/api/loans', as('ann')), get('/api/loans/', as('ann')),
  post('ann', '/api/loans/3/return', {}), send('POST', '/api/loans/3/return'), send('GET', '/api/loans/3/return', undefined, as('boss')),
  ...['x', '99', '1', '3.5', '%20', '-1', '0x3', '3', '3', '1e99', 'Infinity', '+4'].map((id) => send('POST', `/api/loans/${id}/return`, undefined, as('boss'))),
  get('/api/loans/open', as('ann')),
];

/** 返却の QR は版ごとに違うので、答えから取った値を後の要求に入れる。 */
const returns = [
  borrow('ann', 'book', '4-00-000000-X'), borrow('ann', 'equipment', 'BB-CAM-1'),
  send('POST', '/api/returns/token'), get('/api/returns/token', as('ann')), { ...send('POST', '/api/returns/token', undefined, as('ann')), keepToken: true },
  ...['lookup', 'confirm'].flatMap((name) => [
    send('POST', `/api/returns/${name}`), post('ann', `/api/returns/${name}`, {}), ...missing.map((body) => send('POST', `/api/returns/${name}`, body, as('boss'))),
    post('boss', `/api/returns/${name}`, { token: 'unknown', loanIds: [1] }), post('boss', `/api/returns/${name}`, { token: '', loanIds: [1] }),
  ]),
  post('boss', '/api/returns/lookup', { token: '{{token}}' }),
  ...[undefined, [], 'x', ['1'], [null], [1, 99, 1.5]].map((loanIds) => post('boss', '/api/returns/confirm', { token: '{{token}}', loanIds })),
  post('boss', '/api/returns/confirm', { token: '{{token}}', loanIds: [7, 7, 2] }), post('boss', '/api/returns/lookup', { token: '{{token}}' }),
  post('boss', '/api/returns/confirm', { token: '{{token}}', loanIds: ['7', 8] }), post('boss', '/api/returns/confirm', { token: '{{token}}', loanIds: [8] }),
  post('boss', '/api/returns/lookup', { token: '{{token}}' }), get('/api/loans/mine?all=1', as('ann')), get('/api/loans/open', as('ann')),
];

let sequence = 0;
const delegated = (method, path, { user = 'ann', manner = 'ok', body, headers = {} } = {}) => {
  sequence += 1;
  return send(method, `/api/integrations/glab${path}`, body, {
    authorization: `Cernere-Delegation ${DELEGATION}`, 'x-cernere-request-id': `${user}.${manner}.${sequence}`, ...(body ? { 'content-type': 'application/json' } : {}), ...headers,
  });
};

const glab = [
  ...['', '/', '/items/equipment', '/items/lookup?source=equipment&key=BB-CAM-1', '/items/lookup', '/items/books', '/items/books/', '/me', '/me/', '/loans/mine',
    '/loans/mine?all=1&userId=ben', '/loans/open', '/items/equipment/', '/items/%65quipment', '/unknown'].map((path) => delegated('GET', path)),
  ...['refused', 'broken', 'other_source', 'other_target', 'other_request', 'other_risk', 'long', 'ended', 'with_token', 'not_allowed'].map((manner) => delegated('GET', '/me', { manner })),
  delegated('HEAD', '/items/equipment'), delegated('PUT', '/me'), delegated('POST', '/items/equipment', { body: '{}' }), delegated('POST', '/items/books/bulk', { body: '{}' }),
  delegated('POST', '/loans/', { body: '{}' }), delegated('POST', '/loans/3/return', { body: '{}' }), delegated('POST', '/returns/token'),
  delegated('GET', '/me', { user: 'boss' }), delegated('GET', '/me', { headers: { cookie: 'cernere_token=x' } }), delegated('GET', '/me', { headers: { authorization: 'Bearer x' } }),
  delegated('GET', '/me', { headers: { authorization: 'Cernere-Delegation short' } }), delegated('GET', '/me', { headers: { 'x-cernere-request-id': 'a,b' } }),
  delegated('GET', '/me', { headers: { 'x-cernere-request-id': 'a'.repeat(129) } }), get('/api/integrations/glab/me', as('ann')), get('/api/integrations/glab/unknown', as('ann')),
  delegated('GET', '/me', { headers: { accept: 'application/json', 'accept-language': 'ja, en;q=0.5', 'if-none-match': '"x"', range: 'bytes=0-1', 'idempotency-key': '鍵'.length + '-é' } }),
  ...missing.map((body) => delegated('POST', '/loans', { body })),
  send('POST', '/api/loans/5/return', undefined, as('boss')),
  delegated('POST', '/loans', { body: json({ source: 'equipment', external_key: 'BB-MIC-1' }) }), delegated('POST', '/loans', { body: json({ source: 'equipment', external_key: 'BB-CAM-1', borrower_user_id: 'ben', note: 'GLAB から' }) }),
  delegated('POST', '/loans', { body: json({ source: 'equipment', external_key: 'BB-CAM-1' }) }), delegated('POST', '/loans', { body: json({ source: 'book', external_key: BOOK }), manner: 'refused' }),
  delegated('POST', '/items/books', { body: json({ isbn: BOOK }) }), delegated('POST', '/items/books', { user: 'boss', body: json({ isbn: '4-00-000000-X' }) }),
  delegated('POST', '/items/books/', { user: 'boss', body: json({ isbn: BOOK }) }), delegated('POST', '/loans', { body: 'x'.repeat(65 * 1024) }),
  delegated('GET', '/items/equipment'), delegated('GET', '/loans/mine?all=1'), delegated('GET', '/items/books'),
];

export const REQUESTS = [...anyone, ...identity, ...items, ...loans, ...returns, ...glab];
/** もう片方の版が書いた DB を開いたときの読み取り。 */
export const READS = ['/api/items/equipment', '/api/items/books', '/api/loans/open', '/api/loans/mine?all=1'].map((path) => get(path, as('ann')));
