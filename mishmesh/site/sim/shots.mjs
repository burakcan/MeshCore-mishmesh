// Stills of both UIs, from the same WebAssembly the page runs: public/shots/*.png.
//   node sim/shots.mjs
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { crc32, deflateSync } from "node:zlib";

const sim = new URL("../public/sim/", import.meta.url);
const out = new URL("../public/shots/", import.meta.url);
mkdirSync(out, { recursive: true });

function png(file, w, h, rgb) {
  const rows = Buffer.alloc(h * (1 + w * 3));
  for (let y = 0; y < h; y++) rgb.copy(rows, y * (1 + w * 3) + 1, y * w * 3, (y + 1) * w * 3);
  const chunk = (type, data) => {
    const body = Buffer.concat([Buffer.from(type), data]);
    const b = Buffer.alloc(8 + body.length);
    b.writeUInt32BE(data.length, 0); body.copy(b, 4); b.writeUInt32BE(crc32(body), 4 + body.length);
    return b;
  };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(w, 0); head.writeUInt32BE(h, 4); head.set([8, 2, 0, 0, 0], 8);
  writeFileSync(new URL(file, out), Buffer.concat([
    Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", head), chunk("IDAT", deflateSync(rows, { level: 9 })), chunk("IEND", Buffer.alloc(0))]));
}

async function boot(kind, self, eink = 0) {
  const make = (await import(new URL(`${kind}.js`, sim))).default;
  const m = await make({ wasmBinary: readFileSync(new URL(`${kind}.wasm`, sim)) });
  let t = 1000;
  m._sim_begin(self, eink, 60, t);
  const call = (fn, ...a) => m.ccall(fn, null, a.map((v) => (typeof v === "string" ? "string" : "number")), a);
  const run = (ms) => { for (const end = t + ms; t < end; t += 16) m._sim_loop(t); };
  const shot = (name) => {
    const w = m._sim_width(), h = m._sim_height(), p = m._sim_pixels(), touch = kind === "touch";
    const rgb = Buffer.alloc(w * h * 3);
    for (let i = 0; i < w * h; i++) {
      if (touch) {
        const v = (m.HEAPU8[p + i * 2] << 8) | m.HEAPU8[p + i * 2 + 1];
        rgb.set([((v >> 11) * 255) / 31, (((v >> 5) & 63) * 255) / 63, ((v & 31) * 255) / 31], i * 3);
      } else if (eink) rgb.set(m.HEAPU8[p + i] ? [28, 28, 34] : [236, 236, 226], i * 3);
      else rgb.set(m.HEAPU8[p + i] ? [203, 233, 244] : [11, 17, 27], i * 3);
    }
    png(`${name}.png`, w, h, rgb);
  };
  return { m, call, run, shot };
}

const APPS = [["Messages", 0], ["Contacts", 1], ["Clock", 3], ["Airtime", 4], ["2048", 5], ["Settings", 6]];
for (const [kind, self, other] of [["button", 0xb1, 0xf1], ["touch", 0xf1, 0xb1]]) {
  const r = await boot(kind, self);
  r.run(1500);
  r.shot(`${kind}-home`);
  for (const [label, id] of APPS) { r.call("sim_app", label, id); r.run(900); r.shot(`${kind}-${label.toLowerCase()}`); }
  r.call("sim_chat", other); r.run(900); r.shot(`${kind}-chat`);
}

// Quick settings, and the touch home in each wallpaper.
const b = await boot("button", 0xb1);
b.run(1500);
b.call("sim_pin", 1, 1); b.run(60); b.call("sim_pin", 1, 0); b.run(600);
b.shot("button-quick");
// Pictures that stand for a product, not for somebody's radio in the demo, show the product's name.
b.call("sim_set_name", "Wio L1"); b.call("sim_app", "Clock", 3); b.run(300); b.m._sim_home(); b.run(900);
b.shot("board-l1");
b.call("sim_set_name", "GAT562"); b.call("sim_app", "Clock", 3); b.run(300); b.m._sim_home(); b.run(900);
b.shot("board-gat562");
const t = await boot("touch", 0xf1);
t.call("sim_set_name", "Wio L2");
t.run(1500);
t.shot("board-l2");
for (const [i, name] of [[1, "aurora"], [2, "dusk"], [3, "mesh"], [4, "waves"]]) {
  t.call("sim_wallpaper", i); t.run(900); t.shot(`wall-${name}`);
}
t.call("sim_wallpaper", 1); t.run(600);
t.call("sim_touch", 1, 160, 4); t.run(40);
for (let y = 20; y <= 200; y += 20) { t.call("sim_touch", 1, 160, y); t.run(20); }
t.call("sim_touch", 0, 160, 200); t.run(900);
t.shot("touch-quick");

const e = await boot("button", 0xb1, 1);
e.call("sim_set_name", "Wio L1"); e.run(1500); e.shot("board-l1-eink");
