// Node 版は OpenBD の宛先を変えられないので、見比べの間だけ、fetch の宛先を差し替える (node --import で読む)
const original = globalThis.fetch;
const real = 'https://api.openbd.jp/v1/get';
globalThis.fetch = (input, init) => {
  const url = String(input instanceof Request ? input.url : input);
  return original(url.startsWith(real) ? process.env.PARITY_OPENBD_URL + url.slice(real.length) : input, init);
};
