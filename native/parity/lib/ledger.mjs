// 見比べに使う DB の用意と、読み取り
import { join } from 'node:path';
import { DatabaseSync } from 'node:sqlite';

const open = (dataDir, options = {}) => new DatabaseSync(join(dataDir, 'bibliotheca.db'), options);

/** 機材は取り込みのコマンドでしか増やせないので、始める前に入れておく。 */
export function seed(dataDir) {
  const db = open(dataDir);
  try {
    db.exec('PRAGMA busy_timeout = 5000');
    const equipment = db.prepare('INSERT INTO equipment (qr_code, name, spec, added_at, added_by_user_id) VALUES (?, ?, ?, ?, ?)');
    equipment.run('BB-CAM-1', 'カメラ', '4K & <三脚>', '2026-01-02T03:04:05.678Z', 'service:cc-equipment-import');
    equipment.run('BB-MIC-1', 'マイク', null, '2026-01-02T03:04:06.000Z', 'service:cc-equipment-import');
    const loan = db.prepare(`INSERT INTO loan (source, external_key, borrower_user_id, borrower_display_name, borrowed_at, due_at,
      returned_at, returned_by_user_id, note) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)`);
    loan.run('book', '9784000000000', 'ann', 'ann さん', '2025-01-01T00:00:00.000Z', null, '2025-01-05T00:00:00.000Z', 'boss', '前の貸出');
    loan.run('equipment', 'BB-LOST', 'ben', null, '2025-02-01T00:00:00.000Z', '2025-03-01', null, null, null);
  } finally { db.close(); }
}

/** 書いた時刻と、返却の QR は、2 つの版で違うので伏せる。 */
export const masked = (text) => text
  .replace(/"token":"[A-Za-z0-9_-]{32}"/g, '"token":"(QR)"')
  .replace(/"20\d\d-\d\d-\d\dT[\d:.]+Z"/g, (time) => (Date.parse(time.slice(1, -1)) > Date.now() - 10 * 60_000 ? '"(今)"' : time));

export function rowsOf(dataDir) {
  const db = open(dataDir, { readOnly: true });
  try {
    const tables = db.prepare("SELECT name FROM sqlite_schema WHERE type = 'table' AND name NOT LIKE 'sqlite_%' ORDER BY name").all();
    return JSON.parse(masked(JSON.stringify(Object.fromEntries(
      tables.map(({ name }) => [name, db.prepare(`SELECT * FROM "${name}" ORDER BY rowid`).all()])))));
  } finally { db.close(); }
}

export function shapeOf(dataDir) {
  const db = open(dataDir, { readOnly: true });
  try {
    return db.prepare("SELECT type, name, tbl_name, sql FROM sqlite_schema WHERE name NOT LIKE 'sqlite_%' ORDER BY type, name").all();
  } finally { db.close(); }
}
