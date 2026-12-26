import { unzipSync } from "fflate";
import { installEsp } from "./esp-install";
import { flashNordic, type DfuPort } from "./nordic-dfu";

const wait = (ms: number) => new Promise<void>((r) => setTimeout(r, ms));

export interface Say {
  status(text: string): void;
  progress(fraction: number): void;
  /** Browsers only show the port picker after a click, so some steps need a fresh one. */
  click(text: string, button: string): Promise<void>;
}

export function readDfuZip(zip: Uint8Array) {
  const files = unzipSync(zip);
  const text = files["manifest.json"];
  if (!text) throw new Error("That zip is not an nRF52 firmware package.");
  const app = JSON.parse(new TextDecoder().decode(text)).manifest?.application;
  const bin = files[app?.bin_file], dat = files[app?.dat_file];
  if (!bin || !dat) throw new Error("That zip has no application firmware in it.");
  return { bin, dat };
}

function dfuPort(port: SerialPort) {
  const writer = port.writable!.getWriter();
  const reader = port.readable!.getReader();
  // One read stays outstanding across timeouts: cancelling it would close the stream.
  let pending: Promise<ReadableStreamReadResult<Uint8Array>> | null = null;
  const io: DfuPort = {
    write: (b) => writer.write(b),
    async read(ms) {
      pending ??= reader.read();
      pending.catch(() => {});
      const got = await Promise.race([pending, wait(ms)]);
      if (!got) return null;
      pending = null;
      if (got.done) throw new Error("The radio went away.");
      return got.value;
    },
  };
  return { io, async close() {
    await reader.cancel().catch(() => {});
    reader.releaseLock();
    writer.releaseLock();
    await port.close().catch(() => {});
  } };
}

export async function flashNrf(zip: Uint8Array, say: Say) {
  const image = readDfuZip(zip);
  let port = await navigator.serial.requestPort();

  // Opening at 1200 baud and hanging up is how you ask an nRF52 to start its bootloader.
  say.status("Knocking on the bootloader...");
  const here = async () => (await navigator.serial.getPorts()).filter((p) => p.connected !== false);
  const before = await here();
  let left = false, onGone = (_e: Event) => {};
  const gone = new Promise<void>((r) => { onGone = (e) => { if (e.target === port) { left = true; r(); } }; });
  navigator.serial.addEventListener("disconnect", onGone);
  await port.open({ baudRate: 1200 });
  await wait(100);
  await port.setSignals({ dataTerminalReady: false }).catch(() => {});
  await port.close().catch(() => {});
  await Promise.race([gone, wait(3000)]);
  navigator.serial.removeEventListener("disconnect", onGone);

  // No disconnect means it was sitting in the bootloader already.
  if (left) {
    await wait(1800);
    // Only a port that was not there before can be ours: another radio may be plugged in too.
    const now = await here();
    const fresh = now.filter((p) => !before.includes(p));
    const back = now.includes(port) ? port : fresh.length === 1 ? fresh[0] : undefined;
    if (back) port = back;
    else {
      await say.click("Your radio is awake in flashing mode, and to the browser that looks like a new device. Pick it once more.", "Pick it again");
      port = await navigator.serial.requestPort();
    }
  }

  say.status("Clearing a space...");
  await port.open({ baudRate: 115200 });
  await wait(100);
  const p = dfuPort(port);
  try {
    await flashNordic(p.io, image, (f) => { say.status(f < 1 ? "Sending mishmesh over..." : "Settling in. Do not unplug it yet..."); say.progress(f); });
  } finally { await p.close(); }
}

export async function flashEsp(image: Uint8Array, say: Say) {
  const { ESPLoader, Transport } = await import("esptool-js");
  // Espressif's own USB, or Seeed's for firmware that brings its own USB stack.
  const port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }, { usbVendorId: 0x2886 }] });
  const transport = new Transport(port, false);
  try {
    say.status("Knocking on the bootloader...");
    const loader = new ESPLoader({ transport, baudrate: 921600, terminal: { clean() {}, write() {}, writeLine() {} } });
    const chip = await loader.main();
    if (!/S3/.test(chip)) throw new Error(`That is an ${chip}. The Wio Tracker L2 has an ESP32-S3.`);
    await installEsp({
      readFlash: (addr, size) => loader.readFlash(addr, size),
      async writeFlash(parts, eraseAll) {
        say.status(eraseAll ? "Wiping it first. This takes a moment..." : "Sending mishmesh over...");
        const sizes = parts.map((p) => p.data.length), all = sizes.reduce((a, b) => a + b);
        await loader.writeFlash({
          fileArray: parts, flashMode: "keep", flashFreq: "keep", flashSize: "keep", eraseAll, compress: true,
          // Counts compressed bytes, so only the share of each part means anything.
          reportProgress(i, done, total) {
            say.status("Sending mishmesh over...");
            say.progress((sizes.slice(0, i).reduce((a, b) => a + b, 0) + sizes[i] * (done / total)) / all);
          },
        });
      },
    }, image, () => say.click("This radio has other firmware on it. Installing mishmesh wipes everything on the radio, including its messages and keys.", "Wipe it and install"));
    await loader.after("hard_reset");
  } finally { await transport.disconnect().catch(() => {}); }
}
