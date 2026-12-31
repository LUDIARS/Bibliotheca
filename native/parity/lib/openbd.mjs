// 見比べだけで使う OpenBD の代わり。中身は作り話
import { serve } from './serve.mjs';

const books = {
  9784000000000: { isbn: '9784000000000', title: '見本の本 "1"', author: '著者/著', publisher: '出版社', cover: '' },
  9784000000017: { isbn: '9784000000017', title: '題名だけ' },
  9784000000024: {},
  '400000000X': { isbn: '9784000000031', title: '古い番号の本' },
};

export async function startOpenBd() {
  const received = [];
  const server = await serve(async ({ path, headers }) => {
    received.push({ path, accept: headers.accept });
    const isbn = new URL(path, 'http://openbd.test').searchParams.get('isbn');
    if (isbn === '5000000000') return { status: 500, text: 'error' };
    if (isbn === '6000000000') return { text: '<html>' };
    return { json: [books[isbn] ? { summary: books[isbn], onix: { 使わない: true } } : null] };
  });
  return { ...server, received };
}
