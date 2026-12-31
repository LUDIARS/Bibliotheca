// カメラの代わりに流す 1 枚の絵 (y4m)。本のバーコード (EAN-13) と、画面が出した QR (SVG) を写す
import assert from 'node:assert/strict';
import { renameSync, writeFileSync } from 'node:fs';

const WIDTH = 640;
const HEIGHT = 480;

const LEFT_ODD = ['0001101', '0011001', '0010011', '0111101', '0100011', '0110001', '0101111', '0111011', '0110111', '0001011'];
const RIGHT = LEFT_ODD.map((bars) => [...bars].map((bar) => (bar === '1' ? '0' : '1')).join(''));
const LEFT_EVEN = RIGHT.map((bars) => [...bars].reverse().join(''));
const PARITY = ['OOOOOO', 'OOEOEE', 'OOEEOE', 'OOEEEO', 'OEOOEE', 'OEEOOE', 'OEEEOO', 'OEOEOE', 'OEOEEO', 'OEEOEO'];

function barcodeBars(isbn) {
  const digits = [...isbn].map(Number);
  const left = digits.slice(1, 7).map((digit, index) => (PARITY[digits[0]][index] === 'O' ? LEFT_ODD : LEFT_EVEN)[digit]);
  return `101${left.join('')}01010${digits.slice(7).map((digit) => RIGHT[digit]).join('')}101`;
}

/** 白い紙に、isDark(x, y) の絵を、1 マス scale 画素で真ん中に写す。 */
function film(file, columns, rows, scale, isDark) {
  const light = Buffer.alloc(WIDTH * HEIGHT, 235);
  const left = Math.floor((WIDTH - columns * scale) / 2);
  const top = Math.floor((HEIGHT - rows * scale) / 2);
  assert(left > 20 && top > 20, '絵がカメラに収まらない');
  for (let y = 0; y < rows * scale; y += 1) {
    for (let x = 0; x < columns * scale; x += 1) {
      if (isDark(Math.floor(x / scale), Math.floor(y / scale))) light[(top + y) * WIDTH + left + x] = 16;
    }
  }
  const frame = Buffer.concat([Buffer.from('FRAME\n'), light, Buffer.alloc(WIDTH * HEIGHT / 2, 128)]);
  // 書いている途中のファイルを Chrome に読ませない
  writeFileSync(`${file}.next`, Buffer.concat([Buffer.from(`YUV4MPEG2 W${WIDTH} H${HEIGHT} F10:1 Ip A1:1 C420jpeg\n`), frame, frame]));
  renameSync(`${file}.next`, file);
}

export function filmBarcode(file, isbn) {
  const bars = barcodeBars(isbn);
  film(file, bars.length, 50, 4, (x) => bars[x] === '1');
}

/** svg は、C++ 版が描いた QR。横に続く黒いマスを "M<x> <y>h<幅>v1h-<幅>z" と書いてある。 */
export function filmQr(file, svg) {
  const side = Number(svg.match(/viewbox="0 0 (\d+)/i)[1]);
  const dark = new Set();
  for (const [, x, y, width] of svg.matchAll(/M(\d+) (\d+)h(\d+)v1h-\d+z/g)) {
    for (let step = 0; step < Number(width); step += 1) dark.add(`${Number(x) + step},${y}`);
  }
  film(file, side, side, Math.floor(400 / side), (x, y) => dark.has(`${x},${y}`));
}
