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

// 手に持ったスマホのように、少しずつ向きを変えて写す。ZXing は、向きが 1 つだけだと、正しい QR でも 4% ほどを見つけられない
const ANGLES = [0, 3, -4, 7, -2, 10, -7, 5];

/** 白い紙に、isDark(x, y) の絵を、1 マス scale 画素で真ん中に写す。 */
function film(file, columns, rows, scale, isDark) {
  assert(Math.hypot(columns, rows) * scale < WIDTH && rows * scale < HEIGHT - 40, '絵がカメラに収まらない');
  const frames = ANGLES.map((degrees) => {
    const light = Buffer.alloc(WIDTH * HEIGHT, 235);
    const cos = Math.cos((degrees * Math.PI) / 180) / scale;
    const sin = Math.sin((degrees * Math.PI) / 180) / scale;
    for (let y = 0; y < HEIGHT; y += 1) {
      for (let x = 0; x < WIDTH; x += 1) {
        const [right, down] = [x + 0.5 - WIDTH / 2, y + 0.5 - HEIGHT / 2];
        const column = Math.floor(right * cos + down * sin + columns / 2);
        const row = Math.floor(down * cos - right * sin + rows / 2);
        if (column >= 0 && column < columns && row >= 0 && row < rows && isDark(column, row)) light[y * WIDTH + x] = 16;
      }
    }
    return Buffer.concat([Buffer.from('FRAME\n'), light, Buffer.alloc((WIDTH * HEIGHT) / 2, 128)]);
  });
  // 書いている途中のファイルを Chrome に読ませない
  writeFileSync(`${file}.next`, Buffer.concat([Buffer.from(`YUV4MPEG2 W${WIDTH} H${HEIGHT} F10:1 Ip A1:1 C420jpeg\n`), ...frames]));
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
  film(file, side, side, Math.floor(360 / side), (x, y) => dark.has(`${x},${y}`));
}
