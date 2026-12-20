// The serial DFU spoken by the Adafruit nRF52 bootloader: Nordic's SDK 11 "legacy"
// DFU in SLIP-framed HCI packets. Mirrors adafruit-nrfutil's dfu_transport_serial.py;
// test/dfu.test.mjs compares the two byte for byte.

export interface DfuPort {
  write(bytes: Uint8Array): Promise<void>;
  /** Resolves with the next chunk, or null when nothing arrived within ms. */
  read(ms: number): Promise<Uint8Array | null>;
}

const START = 3, INIT = 1, DATA = 4, STOP = 5;
const APPLICATION = 4;
const CHUNK = 512;
const PAGE = 4096;
// Worst case erase and write per flash page. The bootloader blocks while it works.
const ERASE_MS = 89.7;
const WRITE_MS = 102.4;

const u32 = (v: number) => [v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255];

export function crc16(bytes: ArrayLike<number>, crc = 0xffff) {
  for (let i = 0; i < bytes.length; i++) {
    crc = ((crc >> 8) & 0xff) | ((crc << 8) & 0xff00);
    crc ^= bytes[i];
    crc ^= (crc & 0xff) >> 4;
    crc ^= (crc << 12) & 0xffff;
    crc ^= ((crc & 0xff) << 5) & 0xffff;
  }
  return crc & 0xffff;
}

export function packet(seq: number, payload: ArrayLike<number>) {
  const n = payload.length;
  const head = [seq | (((seq + 1) % 8) << 3) | 0xc0, 14 | ((n & 15) << 4), (n & 0xff0) >> 4];
  head.push((~(head[0] + head[1] + head[2]) + 1) & 255);
  const body = [...head, ...Array.from(payload)];
  const crc = crc16(body);
  body.push(crc & 255, crc >> 8);
  const out = [0xc0];
  for (const b of body) {
    if (b === 0xc0) out.push(0xdb, 0xdc);
    else if (b === 0xdb) out.push(0xdb, 0xdd);
    else out.push(b);
  }
  out.push(0xc0);
  return new Uint8Array(out);
}

const defaultSleep = (ms: number) => new Promise<void>((r) => setTimeout(r, ms));

export async function flashNordic(
  port: DfuPort,
  image: { bin: Uint8Array; dat: Uint8Array },
  onProgress: (fraction: number) => void,
  sleep = defaultSleep,
) {
  let seq = 0;
  let pending: number[] = [];

  async function ack(): Promise<number | null> {
    const until = Date.now() + 1500;
    while (Date.now() < until) {
      const from = pending.indexOf(0xc0);
      const to = from < 0 ? -1 : pending.indexOf(0xc0, from + 1);
      if (to === from + 1 && to > 0) { pending = pending.slice(to); continue; }
      if (to > 0) {
        const first = pending[from + 1] === 0xdb ? (pending[from + 2] === 0xdc ? 0xc0 : 0xdb) : pending[from + 1];
        pending = pending.slice(to + 1);
        return (first >> 3) & 7;
      }
      const more = await port.read(200);
      if (more) pending.push(...more);
    }
    return null;
  }

  async function send(payload: ArrayLike<number>) {
    seq = (seq + 1) % 8;
    const bytes = packet(seq, payload);
    for (let attempt = 0; attempt < 4; attempt++) {
      await port.write(bytes);
      const got = await ack();
      if (got === (seq + 1) % 8) return;
    }
    throw new Error("The bootloader stopped answering.");
  }

  const pages = Math.floor(image.bin.length / PAGE) + 1;
  await send([...u32(START), ...u32(APPLICATION), ...u32(0), ...u32(0), ...u32(image.bin.length)]);
  await sleep(Math.max(500, pages * ERASE_MS));
  await send([...u32(INIT), ...image.dat, 0, 0]);

  for (let at = 0, n = 0; at < image.bin.length; at += CHUNK, n++) {
    const part = image.bin.subarray(at, at + CHUNK);
    const payload = new Uint8Array(4 + part.length);
    payload[0] = DATA;
    payload.set(part, 4);
    await send(payload);
    onProgress(Math.min(1, (at + part.length) / image.bin.length));
    if (n % 8 === 0) await sleep(WRITE_MS);
  }
  await sleep(WRITE_MS);
  await send(u32(STOP));
  // A dual bank bootloader now copies the new image over the old one. Touching the
  // port during that copy resets the chip halfway through.
  await sleep(Math.max(500, pages * ERASE_MS) + pages * WRITE_MS);
}
