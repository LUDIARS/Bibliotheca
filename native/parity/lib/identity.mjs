// 見比べだけで使う Cernere の代わり。token に署名し、公開鍵、資格の発行、委譲の許可の使い切りに答える
import { generateKeyPairSync, sign } from 'node:crypto';
import { serve } from './serve.mjs';

export const AUDIENCE = 'https://bb.example.test';
export const DELEGATION = 'a'.repeat(43);
export const CREDENTIALS = { id: 'parity-client', secret: 'parity-only' }; // 本物の資格ではない

const { publicKey, privateKey } = generateKeyPairSync('ed25519');
const rawPublicKey = Buffer.from(publicKey.export({ format: 'jwk' }).x, 'base64url');

function preAuthenticationEncoding(pieces) {
  const length = (n) => { const bytes = Buffer.alloc(8); bytes.writeBigUInt64LE(BigInt(n)); return bytes; };
  return Buffer.concat([length(pieces.length), ...pieces.flatMap((piece) => [length(piece.length), piece])]);
}

/** PASETO v4.public。claims で中身を差し替えられる */
export function tokenFor(sub, claims = {}) {
  const now = Date.now();
  const message = Buffer.from(JSON.stringify({
    kind: 'user_for_project', sub, role: 'general', displayName: `${sub} さん`, projectKey: 'bibliotheca', aud: AUDIENCE,
    iat: new Date(now - 60_000).toISOString(), exp: new Date(now + 3_600_000).toISOString(), ...claims,
  }));
  const header = Buffer.from('v4.public.');
  const signature = sign(null, preAuthenticationEncoding([header, message, Buffer.alloc(0), Buffer.alloc(0)]), privateKey);
  return header.toString() + Buffer.concat([message, signature]).toString('base64url');
}

const users = {
  ann: { id: 'ann', role: 'general', displayName: 'ann さん', email: null },
  boss: { id: 'boss', role: 'general', displayName: 'boss さん', email: 'boss@example.test' },
};
const riskOf = (action) => (['equipment.list', 'items.lookup', 'inventory.books.list'].includes(action) ? 'read'
  : ['identity.self.read', 'loans.own.read'].includes(action) ? 'sensitive_read' : 'important');

/** 答えは要求の id の前半で決める: "<利用者>.<答え方>.<番号>"。届いた要求は received に残す */
export async function startCernere() {
  const received = [];
  const server = await serve(async ({ method, path, headers, body }) => {
    if (path === '/.well-known/cernere-public-key') {
      return { json: { keys: [{ kid: 'short', public_key: 'AAAA' }, { kid: 'parity', public_key: rawPublicKey.toString('base64') }] } };
    }
    const value = JSON.parse(body);
    received.push({ method, path, authorization: headers.authorization, contentType: headers['content-type'], body: value });
    if (path === '/api/auth/login') {
      return { json: { accessToken: 'project-credential', expiresIn: 900, tokenType: 'project', project: { key: 'bibliotheca' } } };
    }
    const [user, manner] = value.requestId.split('.');
    if (manner === 'refused') return { status: 403, json: { error: 'denied' } };
    if (manner === 'broken') return { text: '<html>' };
    const answer = {
      allowed: true, requestId: value.requestId, sourceProject: 'glab', projectKey: 'bibliotheca', user: users[user],
      risk: riskOf(value.action), expiresAt: new Date(Date.now() + 20_000).toISOString(),
    };
    const changes = {
      ok: {}, other_source: { sourceProject: 'other' }, other_target: { projectKey: 'other' }, other_request: { requestId: 'other' },
      other_risk: { risk: 'none' }, long: { expiresAt: new Date(Date.now() + 90_000).toISOString() },
      ended: { expiresAt: new Date(Date.now() - 1000).toISOString() }, with_token: { accessToken: 'x' }, not_allowed: { allowed: false },
    };
    return { json: { ...answer, ...changes[manner] } };
  });
  return { ...server, received };
}
