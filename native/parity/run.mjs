// Node 版と C++ 版を並べて動かし、HTTP の応答、Cernere と OpenBD に送った要求、終わったときの DB を比べる。違いがあれば 1 で終わる。
//   node native/parity/run.mjs --native <bibliotheca-server>      (Node 24 以上。先に npm ci)
import assert from 'node:assert/strict';
import { once } from 'node:events';
import { mkdtempSync, rmSync } from 'node:fs';
import { request as httpRequest } from 'node:http';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { buffer } from 'node:stream/consumers';
import { parseArgs } from 'node:util';
import { startNative, startNode } from './lib/editions.mjs';
import { masked, rowsOf, seed, shapeOf } from './lib/ledger.mjs';
import { READS, REQUESTS } from './lib/requests.mjs';

const { values: args } = parseArgs({ options: { native: { type: 'string' } } });
assert(args.native, '--native <bibliotheca-server> が要ります');

// 届け方だけの見出し。答えの中身には関わらない。last-modified は、共通部品 (Portus) が画面の部品に足す
const IGNORED_HEADERS = ['last-modified', 'connection', 'content-length', 'date', 'keep-alive', 'transfer-encoding', 'x-request-id'];

async function answer(edition, { method, path, headers, body, keepToken }) {
  const sent = body?.replaceAll('{{token}}', edition.token ?? '');
  const length = sent === undefined ? {} : { 'content-length': Buffer.byteLength(sent) };
  const request = httpRequest(edition.base + path, { method, headers: { ...headers, ...length } });
  request.on('error', () => {}); // 本文を読まずに断られたときの書き込みの失敗。応答は読める
  request.end(sent);
  const [response] = await once(request, 'response');
  const bytes = await buffer(response);
  const type = response.headers['content-type'] ?? '';
  if (type === 'image/svg+xml; charset=utf-8') response.headers['content-type'] = 'image/svg+xml'; // SVG の文字コードは Portus だけが書く
  const isText = !type.startsWith('image/') || type.includes('svg');
  if (keepToken) edition.token = JSON.parse(bytes.toString('utf8')).token;
  return {
    status: response.statusCode,
    headers: Object.fromEntries(Object.entries(response.headers).filter(([name]) => !IGNORED_HEADERS.includes(name)).sort()),
    body: isText ? masked(bytes.toString('utf8')) : bytes.toString('base64'),
  };
}

let failures = 0;
let compared = 0;
function compare(title, native, node) {
  compared += 1;
  try {
    assert.deepEqual(native, node);
  } catch (error) {
    failures += 1;
    console.log(`FAIL ${title}\n${error.message}`);
  }
}

const work = mkdtempSync(join(tmpdir(), 'bibliotheca-parity-'));
const folders = { node: join(work, 'node'), native: join(work, 'native') };

/** 2 つの版を起こして、同じ要求を同じ順に流す。 */
async function sideBySide(title, folderOf, requests, before, after) {
  const editions = [];
  try {
    editions.push(await startNode(folderOf.node), await startNative(resolve(args.native), folderOf.native));
    const [node, native] = editions;
    before?.();
    for (const [index, request] of requests.entries()) {
      const label = `${title} ${index}: ${request.method} ${request.path} ${request.body?.slice(0, 80) ?? ''}`;
      compare(label, await answer(native, request), await answer(node, request));
    }
    after?.(node, native);
  } finally {
    for (const edition of editions) await edition.stop();
  }
}

try {
  await sideBySide('同じ要求', folders, REQUESTS, () => {
    compare('作ったばかりの DB の表と索引', shapeOf(folders.native), shapeOf(folders.node));
    seed(folders.node);
    seed(folders.native);
  }, (node, native) => {
    compare('Cernere に送った要求', native.cernere.received, node.cernere.received);
    compare('OpenBD に送った要求', native.openbd.received, node.openbd.received);
    compare('終わりの全部の行', rowsOf(folders.native), rowsOf(folders.node));
  });
  // 切り替えても戻しても読めるように、相手が書いた DB を開く
  await sideBySide('相手の DB', { node: folders.native, native: folders.node }, READS);
  compare('相手が開いたあとの表と索引', shapeOf(folders.native), shapeOf(folders.node));
} finally {
  rmSync(work, { recursive: true, force: true });
}
console.log(`${compared} 件を比べて、違いは ${failures} 件`);
process.exitCode = failures === 0 ? 0 : 1;
