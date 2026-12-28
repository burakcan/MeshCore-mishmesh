// Runs our DFU and adafruit-nrfutil against the same fake bootloader and compares what
// each sent. Skips the comparison when PlatformIO's copy of nrfutil is not installed.
//   node --experimental-strip-types test/dfu.test.mjs
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { homedir, tmpdir } from "node:os";
import { join } from "node:path";
import { flashNordic } from "../src/scripts/nordic-dfu.ts";
import { Companion, deframer, hashtagKey, pretendLink } from "../src/scripts/companion.ts";
import { installEsp, isMerged } from "../src/scripts/esp-install.ts";
import { edits, fromCopy, layout, toCopy } from "../src/scripts/settings.ts";
import { to565 } from "../src/scripts/picture.ts";

const dir = mkdtempSync(join(tmpdir(), "dfu-"));
const bin = Uint8Array.from({ length: 9001 }, (_, i) => (i * 7 + (i >> 5)) & 255);
const dat = Uint8Array.from([0x52, 0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 1, 0, 0x23, 1, 0xc0, 0xdb]);

function bootloader(dropFirst = false) {
  const sent = [];
  const replies = [];
  let dropped = false;
  return {
    sent,
    async write(b) {
      if (dropFirst && !dropped && sent.length > 900) { dropped = true; return; }
      sent.push(...b);
      const seq = (b[1] === 0xdb ? (b[2] === 0xdc ? 0xc0 : 0xdb) : b[1]) & 7;
      const h = ((seq + 1) % 8) << 3;
      // Split across two reads, as a real port does.
      replies.push(Uint8Array.from([0xc0, h]), Uint8Array.from([0, 0, (-h) & 255, 0xc0]));
    },
    async read(ms) { if (!replies.length) await new Promise((r) => setTimeout(r, ms)); return replies.shift() ?? null; },
  };
}

const ours = bootloader();
let last = 0;
await flashNordic(ours, { bin, dat }, (p) => { assert.ok(p >= last); last = p; }, async () => {});
assert.equal(last, 1);

const lossy = bootloader(true);
await flashNordic(lossy, { bin, dat }, () => {}, async () => {});
assert.deepEqual(lossy.sent, ours.sent, "a lost packet is sent again unchanged");

const nrfutil = join(homedir(), ".platformio/packages/tool-adafruit-nrfutil/site-packages");
if (existsSync(nrfutil)) {
  writeFileSync(join(dir, "fw.bin"), bin);
  writeFileSync(join(dir, "fw.dat"), dat);
  writeFileSync(join(dir, "run.py"), `
import sys, types, time
sys.path.insert(0, ${JSON.stringify(nrfutil)})
time.sleep = lambda s: None
from nordicsemi.dfu import dfu_transport_serial as t
out = bytearray()
class Fake:
    def __init__(self): self.rx = b""
    def write(self, b):
        out.extend(b)
        first = b[1] if b[1] != 0xdb else (0xc0 if b[2] == 0xdc else 0xdb)
        h = (((first & 7) + 1) % 8) << 3
        self.rx += bytes([0xc0, h, 0, 0, (-h) & 255, 0xc0])
    def read(self, n):
        r, self.rx = self.rx[:n], self.rx[n:]
        return r
d = t.DfuTransportSerial("x")
d.serial_port = Fake()
fw = open(sys.argv[1] + "/fw.bin", "rb").read()
d.send_start_dfu(4, 0, 0, len(fw))
d.send_init_packet(open(sys.argv[1] + "/fw.dat", "rb").read())
d.send_firmware(fw)
open(sys.argv[1] + "/out", "wb").write(out)
`);
  execFileSync("python3", [join(dir, "run.py"), dir], { stdio: "inherit" });
  assert.deepEqual(Buffer.from(ours.sent), readFileSync(join(dir, "out")));
  console.log(`dfu: ${ours.sent.length} bytes, identical to adafruit-nrfutil`);
} else console.log("dfu: ok (nrfutil not installed, not compared)");

const frames = [];
const feed = deframer((f) => frames.push([...f]));
feed(Uint8Array.from([...Buffer.from("boot log\n"), 0x3e, 2]));
feed(Uint8Array.from([0, 9, 8, 0x3e, 1, 0, 7]));
assert.deepEqual(frames, [[9, 8], [7]]);
assert.equal(await hashtagKey("#test"), "9cd8fcf22a47333b591d96a2b848b73f");

// The page against the firmware's own settings code, as compiled for the site.
async function sim(kind) {
  const dir = new URL("../public/sim/", import.meta.url);
  const m = await (await import(new URL(`${kind}.js`, dir))).default({ wasmBinary: readFileSync(new URL(`${kind}.wasm`, dir)) });
  let t = 1000;
  m._sim_begin(kind === "touch" ? 0xf1 : 0xb1, 0, 60, t);
  const timer = setInterval(() => m._sim_loop((t += 50)), 5);
  return {
    stop: () => clearInterval(timer),
    command: (text) => m.ccall("sim_command", "string", ["string"], [text]),
    get name() { return m.ccall("sim_name", "string", [], []); },
    set name(n) { m.ccall("sim_set_name", null, ["string"], [n]); },
    get radio() { const p = m._sim_radio() >> 2; return [0, 1, 2, 3, 4, 5].map((i) => new Int32Array(m.HEAPU8.buffer)[p + i]); },
    set radio(r) { m._sim_set_radio(...r); },
  };
}

const quirks = {};
for (const kind of ["button", "touch"]) {
  const puppet = await sim(kind), c = new Companion(pretendLink(puppet));
  let info = await c.hello();
  assert.equal(info.name, kind === "touch" ? "Pickle" : "Biscuit");
  await c.setName("Zoë " + "x".repeat(40));
  await c.setTxPower(-3);
  await c.setRadio({ freq: 910.525, bw: 62.5, sf: 7, cr: 5 }, 0);
  await c.setPosition(-33.5, 151.25);
  await c.setSharing(info, true, 0b100110);
  await c.setPin(654321);
  info = await c.hello();
  assert.equal(Buffer.byteLength(info.name), 31);
  assert.deepEqual([info.txPower, info.radio, info.repeat, info.lat, info.lon, info.shareLocation, info.telemetry, info.pin],
    [-3, { freq: 910.525, bw: 62.5, sf: 7, cr: 5 }, 0, -33.5, 151.25, 1, 0b100110, 654321]);
  await c.setChannel(2, "#gossip", await hashtagKey("#gossip"));
  assert.deepEqual((await c.channels(info.maxChannels)).map((x) => [x.index, x.name]), [[0, "Public"], [2, "#gossip"]]);
  await assert.rejects(c.setTxPower(60), /did not like/);

  // Every setting has a place on the page, and takes each end of its range.
  let all = await c.settings();
  const shown = layout(all).flatMap((g) => g.items);
  assert.deepEqual(shown.filter((i) => i.label === i.key), []);
  assert.equal(shown.length, all.length - 1);
  quirks[kind] = all.map((s) => s.key);
  for (const s of all) {
    // Custom needs a picture, and repeating needs one of a few frequencies.
    if (s.key === "wall" || s.key === "repeat") continue;
    for (const v of [s.max, s.min, s.value]) await c.setSetting(s.key, v);
    if (s.kind === "c") assert.equal(s.names.filter(Boolean).length, s.max + 1, s.key);
  }
  assert.ok((await c.settings()).find((s) => s.key === "tz").names.includes("Tokyo"));

  const copy = toCopy(all, { ...Object.fromEntries(all.map((s) => [s.key, s.value])), dark: 0, tz: 5 });
  const back = fromCopy(all, copy);
  assert.deepEqual([back.dark, back.tz, back.battcal, back.tzoff], [0, 5, undefined, undefined]);
  for (const s of edits(all, { ...Object.fromEntries(all.map((s) => [s.key, s.value])), ...back })) await c.setSetting(s.key, back[s.key]);
  all = await c.settings();
  assert.equal(all.find((s) => s.key === "dark").value, 0);
  assert.equal(all.find((s) => s.key === "tz").value, 5);

  const replies = await c.replies();
  await c.setReplies(replies, ["On my way", "Yes"]);
  assert.deepEqual(await c.replies(), ["On my way", "Yes"]);

  if (kind === "touch") {
    const px = to565(new Uint8Array(320 * 240 * 4).fill(200), 320, 240);
    assert.equal(px.length, 153600);
    let last = 0;
    await c.setPicture(px, px, (f) => { last = f; });
    assert.equal(last, 1);
    const wall = (await c.settings()).find((s) => s.key === "wall");
    assert.equal(wall.names[wall.value], "Custom");
    await c.setSetting("wifi", 1);
    const nets = await c.networks();
    assert.ok(nets.some((n) => n.ssid === "Bakery Guest" && !n.secure));
    await c.joinWifi("Nonna_5G", "soup1234");
    for (let i = 0; i < 40 && (await c.wifi()).state !== "connected"; i++) await new Promise((r) => setTimeout(r, 50));
    assert.deepEqual(await c.wifi(), { state: "connected", ssid: "Nonna_5G", address: "192.168.1.42" });
    await c.forgetWifi("Nonna_5G");
  } else await assert.rejects(c.setPicture(new Uint8Array(240), new Uint8Array(240), () => {}), /said no/);
  puppet.stop();
}
assert.ok(quirks.touch.includes("wall") && !quirks.button.includes("wall"));

// Firmware from before the settings commands, and from before it had a command line at all.
const mute = { command: () => "", name: "Old", radio: [869525, 250000, 11, 5, 22, 0] };
assert.equal(await new Companion(pretendLink(mute)).settings(), null);
const older = pretendLink(mute), send = older.send;
older.send = (f) => (f[0] === 66 ? (setTimeout(() => older.onFrame(Uint8Array.of(1, 1))), Promise.resolve()) : send(f));
assert.equal(await new Companion(older).settings(), null);

// Pairing: the first write waits for the PIN to be typed, and the first question may then go unheard.
const pairing = pretendLink(mute), hear = pairing.send;
let asked = 0;
pairing.send = async (f) => {
  if (++asked === 1) await new Promise((r) => setTimeout(r, 4500));
  return hear(f);
};
assert.equal((await new Companion(pairing).hello()).name, "Old");
assert.equal(asked, 2, "typing the PIN slowly is not a lost question");
const deaf = pretendLink(mute), hear2 = deaf.send;
let lost = false;
deaf.send = async (f) => { if (lost) return hear2(f); lost = true; };
assert.equal((await new Companion(deaf).hello()).name, "Old");
console.log("companion: ok");

{
  const entry = (n) => Uint8Array.from({ length: 32 }, (_, i) => (i === 0 ? 0xaa : i === 1 ? 0x50 : n + i));
  const merged = new Uint8Array(0x10000 + 5000).fill(0xff);
  merged.fill(1, 0, 0x4000); merged.set(entry(1), 0x8000); merged.fill(2, 0xe000, 0xe010); merged.fill(3, 0x10000);
  const app = merged.slice(0x10000);
  // A chip with settings in NVS and files past the app, holding `tableEntry` as its layout.
  const run = async (image, tableEntry) => {
    const chip = new Uint8Array(0x20000).fill(0xff);
    if (tableEntry) { chip.set(tableEntry, 0x8000); chip.fill(7, 0x9000, 0xe000); chip.fill(8, 0x1f000); }
    let asked = 0;
    await installEsp({
      readFlash: async (a, n) => chip.slice(a, a + n),
      writeFlash: async (parts, eraseAll) => { if (eraseAll) chip.fill(0xff); for (const p of parts) chip.set(p.data, p.address); },
    }, image, async () => { asked++; });
    return { asked, nvs: chip[0x9000], files: chip[0x1f000], boot: chip[0], ota: chip[0xe000], app: chip[0x10000], table: chip[0x8002] };
  };
  const whole = { boot: 1, ota: 2, app: 3, table: 3 };
  assert(isMerged(merged) && !isMerged(app));
  assert.deepEqual(await run(merged, entry(1)), { ...whole, asked: 0, nvs: 7, files: 8 }, "update keeps settings");
  assert.deepEqual(await run(merged, entry(9)), { ...whole, asked: 1, nvs: 0xff, files: 0xff }, "other firmware asks, then wipes");
  assert.deepEqual(await run(merged, null), { ...whole, asked: 0, nvs: 0xff, files: 0xff }, "blank chip");
  assert.equal((await run(app, entry(1))).app, 3);
  await assert.rejects(run(app, null), /merged/);
  console.log("esp install: ok");
}
