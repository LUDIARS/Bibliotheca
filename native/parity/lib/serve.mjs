// 見比べの相手役に使う、小さな HTTP の口
import { once } from 'node:events';
import { createServer } from 'node:http';
import { text } from 'node:stream/consumers';

/** answer は {status, json | text} を返す */
export async function serve(answer) {
  const server = createServer(async (request, response) => {
    const body = await text(request);
    const reply = await answer({ method: request.method, path: request.url, headers: request.headers, body });
    response.writeHead(reply.status ?? 200, { 'content-type': reply.json ? 'application/json' : 'text/html' });
    response.end(reply.json ? JSON.stringify(reply.json) : reply.text);
  }).listen(0, '127.0.0.1');
  await once(server, 'listening');
  return {
    base: `http://127.0.0.1:${server.address().port}`,
    async stop() { server.closeAllConnections(); server.close(); await once(server, 'close'); },
  };
}
