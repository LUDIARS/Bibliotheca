// カメラで本のバーコード (ISBN) か QR を読む。読み取りは ZXing (vendor/)。使うときにだけ取ってくる
const POSSIBLE_FORMATS = 2; // ZXing の DecodeHintType。UMD の束には、名前が入っていない

let library = null;
function loadLibrary() {
  library ??= new Promise((resolve, reject) => {
    const script = document.createElement('script');
    script.src = '/vendor/zxing-browser.min.js';
    script.onload = () => resolve(globalThis.ZXingBrowser);
    script.onerror = () => {
      library = null; // 次に押したときに、取り直す
      reject(new Error('読み取りの部品を取得できませんでした'));
    };
    document.head.append(script);
  });
  return library;
}

let stopCurrent = () => {};
export function stopScan() {
  stopCurrent();
}

// area は video と「キャンセル」を持つ枠。kind は 'book' か 'qr'。1 つ読むか、やめると閉じる
export async function scan(area, kind, onText) {
  stopScan();
  let isOpen = true;
  let controls = null;
  const close = () => {
    isOpen = false;
    controls?.stop();
    area.hidden = true;
    stopCurrent = () => {};
  };
  stopCurrent = close;
  area.hidden = false;
  try {
    const { BarcodeFormat, BrowserMultiFormatReader } = await loadLibrary();
    if (!isOpen) return;
    const formats =
      kind === 'book'
        ? [BarcodeFormat.EAN_13, BarcodeFormat.EAN_8, BarcodeFormat.UPC_A]
        : [BarcodeFormat.QR_CODE];
    const reader = new BrowserMultiFormatReader(new Map([[POSSIBLE_FORMATS, formats]]));
    controls = await reader.decodeFromVideoDevice(undefined, area.querySelector('video'), (result) => {
      if (!result || !isOpen) return;
      close();
      onText(result.getText().trim());
    });
    if (!isOpen) controls.stop(); // カメラが開く前に、読めたかやめた
  } catch (error) {
    if (isOpen) close();
    throw error;
  }
}
