// 機材の署名と取り込み、台帳の書き出しと取り込みを、2 つの版で行き来させて比べる。違いがあれば 1 で終わる。
//   node native/parity/commands.mjs --native <bibliotheca-server>      (Node 24 以上。先に npm ci)
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createHash, generateKeyPairSync } from 'node:crypto';
import { once } from 'node:events';
import { cpSync, existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
import { parseArgs } from 'node:util';
import { environment, repoDir } from './lib/editions.mjs';
import { rowsOf, seed, shapeOf } from './lib/ledger.mjs';
import { serve } from './lib/serve.mjs';

const { values: args } = parseArgs({ options: { native: { type: 'string' } } });
assert(args.native, '--native <bibliotheca-server> が要ります');
const server = resolve(args.native);

const native = (command) => [server, command];
const node = (script) => [process.execPath, '--import', 'tsx', join(repoDir, ...script.split('/'))];
const editions = {
  node: { sign: node('server/cli/sign-equipment.ts'), import: node('server/cli/import-equipment.ts'), save: node('scripts/site/export-data.mjs'), load: node('scripts/site/import-data.mjs') },
  native: { sign: native('equipment-sign'), import: native('equipment-import'), save: native('data-export'), load: native('data-import') },
};

const work = mkdtempSync(join(tmpdir(), 'bibliotheca-commands-'));
const place = (name) => join(work, name);
const { publicKey, privateKey } = generateKeyPairSync('ed25519');
const pem = (key, type) => key.export({ type, format: 'pem' }).toString();

const message = { id: 42, author_type: 'user', content: '機材を足して', metadata: { inject_source: 'discord:123:456:789', inject_is_cc: false } };
const concordia = await serve(async ({ path }) => ({
  json: path === '/v1/staff?platform=discord' ? { members: [{ platform_user_id: '123', role: 'executive' }] }
    : { messages: path.startsWith('/v1/sessions/%E3%81%82%20b/messages?after=41&limit=1') ? [message] : [] },
}));

async function run([command, ...rest], options, dataDir) {
  const child = spawn(command, [...rest, ...options], {
    cwd: repoDir, stdio: ['ignore', 'pipe', 'pipe'],
    env: environment({
      BIBLIOTHECA_DATA: dataDir, CONCORDIA_URL: concordia.base, BIBLIOTHECA_IMPORT_SIGNING_KEY: pem(privateKey, 'pkcs8'),
      BIBLIOTHECA_IMPORT_PUBLIC_KEY: pem(publicKey, 'spki'),
    }),
  });
  let output = '';
  child.stdout.on('data', (chunk) => { output += chunk; });
  const [code] = await once(child, 'close');
  return { isOk: code === 0, output };
}

let compared = 0;
function same(title, actual, expected) {
  compared += 1;
  assert.deepEqual(actual, expected, title);
}

/** Node 版が作った台帳の写しを、試験ごとに用意する。 */
async function createTemplate() {
  const script = `const { openDb } = await import(${JSON.stringify(pathToFileURL(join(repoDir, 'server', 'db.ts')).href)}); openDb(process.argv[1]).close();`;
  const made = await run([process.execPath, '--import', 'tsx', '--input-type=module', '-e', script], [join(place('template'), 'bibliotheca.db')], work);
  assert(made.isOk, 'Node 版の台帳を作れない');
  seed(place('template'));
}

function ledger(name) {
  cpSync(place('template'), place(name), { recursive: true });
  return place(name);
}

/** 片方で署名して、両方で取り込む。 */
async function exchangeEquipment(list) {
  const payloads = {};
  for (const signer of ['node', 'native']) {
    const input = place(`${signer}.list.json`);
    const signed = place(`${signer}.signed.json`);
    writeFileSync(input, JSON.stringify(list));
    const options = ['--input', input, '--output', signed, '--session', 'あ b', '--message', '42'];
    same(`${signer} の署名`, await run(editions[signer].sign, options, work), { isOk: true, output: '' });
    same(`${signer} は前の結果を書き換えない`, (await run(editions[signer].sign, options, work)).isOk, false);
    const bundle = JSON.parse(readFileSync(signed, 'utf8'));
    payloads[signer] = Buffer.from(bundle.payload, 'base64').toString('utf8').replace(/"(issuedAt|expiresAt)":\d+/g, '"$1":0');
    const rows = {};
    for (const importer of ['node', 'native']) {
      const data = ledger(`${signer}-${importer}`);
      for (const replay of [false, true]) {
        same(`${signer} → ${importer} の取り込み (${replay})`, await run(editions[importer].import, ['--input', signed], data),
          { isOk: true, output: `{"count":${list.length},"replay":${replay}}\n` });
      }
      rows[importer] = rowsOf(data);
    }
    same(`${signer} の署名で入った行`, rows.native, rows.node);
  }
  same('署名した中身', payloads.native, payloads.node);
}

/** 断るものは、どちらの版も断り、台帳を変えない。 */
async function refuseEquipment(title, list) {
  for (const edition of ['node', 'native']) {
    const input = place('refused.json');
    writeFileSync(input, JSON.stringify(list));
    rmSync(place('refused.signed.json'), { force: true });
    const signed = await run(editions[edition].sign, ['--input', input, '--output', place('refused.signed.json'), '--session', 'あ b', '--message', '42'], work);
    same(`${edition}: ${title}`, [signed.isOk, existsSync(place('refused.signed.json'))], [false, false]);
  }
}

async function exchangeLedger() {
  const source = ledger('source');
  for (const [writer, reader] of [['node', 'native'], ['native', 'node'], ['native', 'native']]) {
    const bundle = place(`${writer}-${reader}.bundle`);
    const target = place(`${writer}-${reader}-target`);
    same(`${writer} の書き出し`, await run(editions[writer].save, ['--output', bundle], source), { isOk: true, output: '' });
    const { sqlite, ...envelope } = JSON.parse(readFileSync(bundle, 'utf8'));
    same(`${writer} の束の形`, [envelope, typeof sqlite], [{ service: 'bibliotheca', version: 1 }, 'string']);
    const sha256 = createHash('sha256').update(readFileSync(bundle)).digest('hex');
    const load = (hash) => run(editions[reader].load, ['--input', bundle, '--sha256', hash], target);
    same(`${reader} は違う SHA-256 を断る`, [(await load('0'.repeat(64))).isOk, existsSync(join(target, 'bibliotheca.db'))], [false, false]);
    same(`${writer} → ${reader} の取り込み`, await load(sha256), { isOk: true, output: '' });
    same(`${reader} は上書きしない`, (await load(sha256)).isOk, false);
    same(`${writer} → ${reader} の表`, shapeOf(target), shapeOf(source));
    same(`${writer} → ${reader} の行`, rowsOf(target), rowsOf(source));
  }
}

try {
  await createTemplate();
  await exchangeEquipment([{ qr_code: 'BB-CAMERA-1', name: ' カメラ "A" ', spec: '  4K\n<三脚> ' }, { qr_code: 'BB-2', name: 'x' }, { spec: '', name: 'y', qr_code: 'BB-3', extra: 1 }]);
  await refuseEquipment('空の一覧', []);
  await refuseEquipment('重なり', [{ qr_code: 'BB-1', name: 'x' }, { qr_code: 'BB-1', name: 'y' }]);
  await refuseEquipment('長い名前', [{ qr_code: 'BB-1', name: '😀'.repeat(101) }]);
  await exchangeLedger();
  console.log(`${compared} 件を比べて、違いは無い`);
} finally {
  await concordia.stop();
  rmSync(work, { recursive: true, force: true });
}
