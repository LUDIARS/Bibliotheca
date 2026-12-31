// 見比べのために、Node 版と C++ 版を、それぞれ空いているポートと別のデータの置き場所で動かす。
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { createServer } from 'node:net';
import { dirname, join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { AUDIENCE, CREDENTIALS, startCernere, tokenFor } from './identity.mjs';
import { startOpenBd } from './openbd.mjs';

export const repoDir = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..');

async function freePort() {
  const server = createServer().listen(0);
  await once(server, 'listening');
  const { port } = server.address();
  server.close();
  await once(server, 'close');
  return port;
}

/** 環境は要るものだけを渡す (手元の設定が結果に混ざらないように)。 */
export function environment(extra) {
  const kept = ['PATH', 'SystemRoot', 'TEMP', 'TMP', 'TMPDIR', 'LANG', 'LC_ALL'];
  return {
    ...Object.fromEntries(kept.filter((name) => process.env[name]).map((name) => [name, process.env[name]])), ...extra,
  };
}

async function start(name, command, args, dataDir) {
  const cernere = await startCernere();
  const openbd = await startOpenBd();
  const port = await freePort();
  const child = spawn(command, args, {
    cwd: repoDir, stdio: ['ignore', 'pipe', 'pipe'],
    env: environment({
      BIBLIOTHECA_PORT: String(port), BIBLIOTHECA_DATA: dataDir, BIBLIOTHECA_PUBLIC_URL: AUDIENCE, BIBLIOTHECA_ADMIN_IDS: 'boss, chief',
      CERNERE_BASE_URL: cernere.base, CERNERE_PROJECT_CLIENT_ID: CREDENTIALS.id, CERNERE_PROJECT_CLIENT_SECRET: CREDENTIALS.secret,
      BIBLIOTHECA_OPENBD_URL: `${openbd.base}/v1/get`, PARITY_OPENBD_URL: `${openbd.base}/v1/get`, VESTIGIUM_LOGS_DIR: join(dataDir, 'logs'),
    }),
  });
  let output = '';
  for (const stream of [child.stdout, child.stderr]) stream.on('data', (chunk) => { output += chunk; });
  const base = `http://127.0.0.1:${port}`;
  // 公開鍵が届くまで待つ (どちらの版も、起動してから取りに行く)
  const isReady = () => fetch(`${base}/api/me`, { headers: { authorization: `Bearer ${tokenFor('ann')}` } })
    .then((response) => response.ok, () => false);
  for (let attempt = 0; !(await isReady()); attempt += 1) {
    assert(attempt < 150 && child.exitCode === null, `${name} が起動しない:\n${output}`);
    await sleep(100);
  }
  return {
    name, base, port, dataDir, cernere, openbd,
    async stop() {
      if (child.exitCode === null) {
        const ended = once(child, 'exit');
        child.kill('SIGTERM');
        await ended;
      }
      await cernere.stop();
      await openbd.stop();
    },
  };
}

const preload = pathToFileURL(join(repoDir, 'native', 'parity', 'lib', 'openbd_preload.mjs')).href;
export const startNode = (dataDir) =>
  start('Node 版', process.execPath, ['--import', 'tsx', '--import', preload, join('server', 'bootstrap.ts')], dataDir);
export const startNative = (executable, dataDir) => start('C++ 版', executable, [], dataDir);
