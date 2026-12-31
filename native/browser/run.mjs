// 本物の Chrome で、C++ 版の画面をひととおり操作する。失敗すれば 1 で終わる。npm の部品は要らない。
//   node native/browser/run.mjs --native <bibliotheca-server> --chrome <Chrome> [--pictures <置き場所>]      (Node 24 以上)
import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { parseArgs } from 'node:util';
import { startNative } from '../parity/lib/editions.mjs';
import { tokenFor } from '../parity/lib/identity.mjs';
import { rowsOf, seed } from '../parity/lib/ledger.mjs';
import { filmBarcode } from './camera.mjs';
import { openPage } from './chrome.mjs';
import { runScenario } from './scenario.mjs';

const { values: args } = parseArgs({ options: { native: { type: 'string' }, chrome: { type: 'string' }, pictures: { type: 'string' } } });
assert(args.native && args.chrome, '--native <bibliotheca-server> と --chrome <Chrome> が要ります');
if (args.pictures) mkdirSync(args.pictures, { recursive: true });

const work = mkdtempSync(join(tmpdir(), 'bibliotheca-browser-'));
const camera = join(work, 'camera.y4m');
filmBarcode(camera, '9784000000000');
const edition = await startNative(resolve(args.native), work);
let page;
try {
  seed(work);
  page = await openPage(args.chrome, `${edition.base}/`, { width: 390, height: 844, camera });
  await runScenario(page, {
    url: edition.base,
    camera,
    rows: () => rowsOf(work),
    // 画面の外から、ほかの人として動かす
    ask: async (user, method, path, body) => {
      const response = await fetch(edition.base + path, { method, body: body && JSON.stringify(body), headers: { authorization: `Bearer ${tokenFor(user)}` } });
      assert(response.ok, `${method} ${path}: ${response.status}`);
      return response.text();
    },
    picture: async (name) => { if (args.pictures) await page.picture(join(args.pictures, `${name}.png`)); },
  });
  assert.deepEqual(page.problems, []);
  console.log('画面の操作は、ひととおり通った');
} finally {
  await page?.close();
  await edition.stop();
  rmSync(work, { recursive: true, force: true });
}
