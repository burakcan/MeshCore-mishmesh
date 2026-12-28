// The MeshCore companion protocol, as far as the workshop needs it.
// Reference: docs/companion_protocol.md and MyMesh::handleCmdFrame.

export interface Link {
  send(frame: Uint8Array): Promise<void>;
  close(): Promise<void>;
  onFrame: (frame: Uint8Array) => void;
  onClose: () => void;
}

export interface Channel { index: number; name: string; key: string }
export interface Radio { freq: number; bw: number; sf: number; cr: number }
export interface Info {
  name: string; publicKey: string; lat: number; lon: number;
  radio: Radio; txPower: number; maxTxPower: number;
  shareLocation: number; multiAcks: number; telemetry: number; manualAdd: number;
  model: string; version: string; repeat: number; maxChannels: number; pin: number;
}

/** One on-device setting, as `mm list` describes it (mishmesh/core/SettingsCommand.h). */
export interface Setting { key: string; kind: "b" | "c" | "n"; value: number; min: number; max: number; names: string[] }
export interface Wifi { state: string; ssid: string; address: string }
export interface Network { ssid: string; signal: number; secure: boolean; saved: boolean; failed: boolean }

const enc = new TextEncoder();
const dec = new TextDecoder();
export const hex = (b: Uint8Array) => Array.from(b, (v) => v.toString(16).padStart(2, "0")).join("");
export const unhex = (s: string) => new Uint8Array((s.match(/../g) ?? []).map((p) => parseInt(p, 16)));
const cstr = (b: Uint8Array) => { const z = b.indexOf(0); return dec.decode(z < 0 ? b : b.subarray(0, z)); };

/** Cuts to a byte length without splitting a character. */
export function clip(s: string, max: number) {
  let out = "";
  for (const ch of s) { if (enc.encode(out + ch).length > max) break; out += ch; }
  return out;
}

export async function hashtagKey(name: string) {
  const digest = await crypto.subtle.digest("SHA-256", enc.encode(name));
  return hex(new Uint8Array(digest).subarray(0, 16));
}
export const PUBLIC_KEY = "8b3387e9c5cdea6ac9e5edbaa115cd72";

const ERRORS = ["", "that firmware does not know this command", "nothing there", "no room left",
  "not right now", "its storage failed", "it did not like that value"];

export class Companion {
  private waiting: { codes: number[]; ok: (f: Uint8Array) => void; no: (e: Error) => void } | null = null;
  private queue: Promise<unknown> = Promise.resolve();
  onClose = () => {};

  private link: Link;

  constructor(link: Link) {
    this.link = link;
    link.onFrame = (f) => {
      const w = this.waiting;
      if (!w || !f.length || f[0] >= 0x80) return;
      if (f[0] === 1) { this.waiting = null; w.no(new Error(`The radio said no: ${ERRORS[f[1]] || "error " + f[1]}.`)); }
      else if (w.codes.includes(f[0])) { this.waiting = null; w.ok(f); }
    };
    link.onClose = () => {
      this.waiting?.no(new Error("The radio went away."));
      this.waiting = null;
      this.onClose();
    };
  }

  private ask(frame: ArrayLike<number>, ...codes: number[]) { return this.askFor(4000, frame, ...codes); }

  private askFor(ms: number, frame: ArrayLike<number>, ...codes: number[]) {
    const run = async () => {
      let timer: ReturnType<typeof setTimeout> | undefined, late = () => {};
      const reply = new Promise<Uint8Array>((ok, no) => {
        this.waiting = { codes, ok, no };
        late = () => { this.waiting = null; no(new Error("The radio did not answer.")); };
      });
      reply.catch(() => {});
      try {
        // The first write can sit behind the computer's PIN dialog for as long as it takes, so the clock starts after it.
        await this.link.send(Uint8Array.from(frame));
        timer = setTimeout(late, ms);
        return await reply;
      } finally { clearTimeout(timer); }
    };
    const next = this.queue.then(run, run);
    this.queue = next.catch(() => {});
    return next;
  }

  async hello(): Promise<Info> {
    // Asked again once: a radio that has only just paired may not have been listening yet.
    const d = await this.ask([22, 14], 13).catch((e) => { if (/did not answer/.test(String(e))) return this.ask([22, 14], 13); throw e; });
    const pin = new DataView(d.buffer, d.byteOffset).getUint32(4, true);
    const s = await this.ask([1, 0, 0, 0, 0, 0, 0, 0, ...enc.encode("mishmesh")], 5);
    const v = new DataView(s.buffer, s.byteOffset);
    return {
      txPower: v.getInt8(2), maxTxPower: v.getInt8(3), publicKey: hex(s.subarray(4, 36)),
      lat: v.getInt32(36, true) / 1e6, lon: v.getInt32(40, true) / 1e6,
      multiAcks: s[44], shareLocation: s[45], telemetry: s[46], manualAdd: s[47],
      radio: { freq: v.getUint32(48, true) / 1000, bw: v.getUint32(52, true) / 1000, sf: s[56], cr: s[57] },
      name: dec.decode(s.subarray(58)),
      maxChannels: d[3], model: cstr(d.subarray(20, 60)), version: cstr(d.subarray(60, 80)), repeat: d[80] ?? 0, pin,
    };
  }

  setName(name: string) { return this.ask([8, ...enc.encode(clip(name, 31))], 0); }
  setTxPower(dbm: number) { return this.ask([12, dbm & 255], 0); }
  setTime(epoch: number) { return this.ask([6, ...le(epoch)], 0); }
  /** repeat has to be sent back as it was: leaving it out switches it off. */
  setRadio(r: Radio, repeat: number) {
    return this.ask([11, ...le(Math.round(r.freq * 1000)), ...le(Math.round(r.bw * 1000)), r.sf, r.cr, repeat], 0);
  }
  setPosition(lat: number, lon: number) {
    return this.ask([14, ...le(Math.round(lat * 1e6)), ...le(Math.round(lon * 1e6))], 0);
  }
  setSharing(info: Info, location: boolean, telemetry: number) {
    return this.ask([38, info.manualAdd, telemetry, location ? 1 : 0, info.multiAcks], 0);
  }
  /** 0 lets the radio make one up each time it starts. */
  setPin(pin: number) { return this.ask([37, ...le(pin)], 0); }
  async channels(max: number): Promise<Channel[]> {
    const out: Channel[] = [];
    for (let i = 0; i < max; i++) {
      let f: Uint8Array;
      try { f = await this.ask([31, i], 18); }
      catch (e) { if (/nothing there/.test(String(e))) break; throw e; }
      const name = cstr(f.subarray(2, 34));
      if (name) out.push({ index: i, name, key: hex(f.subarray(34, 50)) });
    }
    return out;
  }
  setChannel(index: number, name: string, key: string) {
    const f = new Uint8Array(50);
    f[0] = 32; f[1] = index;
    f.set(enc.encode(clip(name, 31)), 2);
    f.set(unhex(key).subarray(0, 16), 34);
    return this.ask(f, 0);
  }

  private async command(text: string, ms = 4000) {
    return dec.decode((await this.askFor(ms, [66, ...enc.encode(text)], 29)).subarray(1));
  }
  private async order(text: string, ms?: number) {
    const said = await this.command(text, ms);
    if (said !== "OK") throw new Error(`The radio said no: ${said.replace(/^Error: /, "")}.`);
  }
  private async pages(text: string) {
    const out: string[] = [];
    for (let at = "0"; ;) {
      const [next, ...lines] = (await this.command(`${text} ${at}`)).split("\n");
      out.push(...lines);
      if (!/^\d+\s*$/.test(next) || +next <= +at) return next.trim() === "-" ? out : null;
      at = String(+next);
    }
  }
  /** Everything this radio lets us change, or null when its firmware has no settings commands. */
  async settings(progress: (f: number) => void = () => {}): Promise<Setting[] | null> {
    let lines: string[] | null;
    try { lines = await this.pages("mm list"); }
    catch (e) { if (/does not know/.test(String(e))) return null; throw e; }
    if (!lines) return null;
    const out: Setting[] = [];
    for (const l of lines) {
      const [key, kind, value, min = "0", max = "1"] = l.split(" ");
      const names = kind === "c" ? (await this.pages(`mm opts ${key}`)) ?? [] : [];
      progress((out.length + 1) / lines.length);
      out.push({ key, kind: kind as Setting["kind"], value: +value, min: +min, max: kind === "c" ? names.length - 1 : +max, names });
    }
    return out;
  }
  /** Some of these redraw the whole screen before they answer. */
  setSetting(key: string, value: number) { return this.order(`mm set ${key} ${value}`, 15000); }
  async replies() {
    const out: string[] = [];
    for (let i = 0, n = 1; i < n; i++) {
      const said = await this.command(`mm reply get ${i}`), cut = said.indexOf(" ");
      n = +said.slice(0, cut);
      if (i < n) out.push(said.slice(cut + 1));
    }
    return out;
  }
  async setReplies(was: string[], want: string[]) {
    for (let i = 0; i < want.length; i++) if (want[i] !== was[i]) await this.order(`mm reply set ${i} ${want[i]}`);
    for (let i = was.length - 1; i >= want.length; i--) await this.order(`mm reply del ${i}`);
  }
  async wifi(): Promise<Wifi> {
    const [state, ssid = "", address = ""] = (await this.command("mm wifi state")).split("\n");
    return { state, ssid, address };
  }
  async networks(): Promise<Network[]> {
    await this.order("mm wifi scan");
    for (let i = 0; i < 20; i++) {
      await new Promise((r) => setTimeout(r, 500));
      const lines = await this.pages("mm wifi list");
      if (lines) return lines.map((l) => {
        const [, flags, signal, ssid] = /^(\d+) (-?\d+) (.*)$/.exec(l)!;
        return { ssid, signal: +signal, secure: !!(+flags & 1), saved: !!(+flags & 2), failed: !!(+flags & 4) };
      });
    }
    throw new Error("It looked around and never came back with a list.");
  }
  joinWifi(ssid: string, password: string | null) { return this.order(`mm wifi join ${ssid}${password === null ? "" : `\t${password}`}`); }
  forgetWifi(ssid: string) { return this.order(`mm wifi forget ${ssid}`); }
  /** RGB565, high byte first: 320x240 and 240x320. */
  async setPicture(landscape: Uint8Array, portrait: Uint8Array, progress: (f: number) => void) {
    const CHUNK = 120, total = landscape.length + portrait.length;
    let sent = 0;
    try {
      for (const [side, px] of [["l", landscape], ["p", portrait]] as const) {
        await this.order(`mm pic ${side}`, 8000);
        for (let i = 0; i < px.length; i += CHUNK) {
          const part = px.subarray(i, i + CHUNK);
          await this.order(`mm pic + ${btoa(String.fromCharCode(...part))}`);
          sent += part.length;
          progress(sent / total);
        }
        await this.order("mm pic .", 15000);
      }
    } catch (e) { await this.command("mm pic x").catch(() => {}); throw e; }
  }

  async advert() { await this.ask([7, 1], 0); }
  /** Never answers: the radio is already gone. */
  async reboot() { await this.queue; await this.link.send(Uint8Array.from([19, ...enc.encode("reboot")])); }
  close() { return this.link.close(); }
}

function le(v: number) { return [v & 255, (v >> 8) & 255, (v >> 16) & 255, (v >> 24) & 255]; }

/** Splits a byte stream of '>' len16 frames, skipping any log text between them. */
export function deframer(onFrame: (f: Uint8Array) => void) {
  let buf: number[] = [];
  return (chunk: Uint8Array) => {
    buf.push(...chunk);
    for (;;) {
      const at = buf.indexOf(0x3e);
      if (at < 0) { buf = []; return; }
      if (at) buf = buf.slice(at);
      if (buf.length < 3) return;
      const n = buf[1] | (buf[2] << 8);
      if (n === 0 || n > 176) { buf = buf.slice(1); continue; }
      if (buf.length < 3 + n) return;
      onFrame(Uint8Array.from(buf.slice(3, 3 + n)));
      buf = buf.slice(3 + n);
    }
  };
}

export async function serialLink(port: SerialPort): Promise<Link> {
  await port.open({ baudRate: 115200 });
  const writer = port.writable!.getWriter();
  const reader = port.readable!.getReader();
  let open = true;
  const link: Link = {
    onFrame: () => {}, onClose: () => {},
    async send(f) {
      const out = new Uint8Array(3 + f.length);
      out.set([0x3c, f.length & 255, f.length >> 8]);
      out.set(f, 3);
      await writer.write(out);
    },
    async close() {
      if (!open) return;
      open = false;
      await reader.cancel().catch(() => {});
      writer.releaseLock();
      await port.close().catch(() => {});
    },
  };
  const feed = deframer((f) => link.onFrame(f));
  (async () => {
    try {
      for (;;) {
        const { value, done } = await reader.read();
        if (done) break;
        feed(value);
      }
    } catch { /* unplugged */ }
    reader.releaseLock();
    if (open) { await link.close(); link.onClose(); }
  })();
  return link;
}

const NUS = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
const NUS_RX = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
const NUS_TX = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";

export async function bluetoothLink(): Promise<Link> {
  const device = await navigator.bluetooth.requestDevice({ filters: [{ services: [NUS] }, { namePrefix: "MeshCore" }], optionalServices: [NUS] });
  const gatt = await device.gatt!.connect();
  const service = await gatt.getPrimaryService(NUS);
  const rx = await service.getCharacteristic(NUS_RX);
  const tx = await service.getCharacteristic(NUS_TX);
  const link: Link = {
    onFrame: () => {}, onClose: () => {},
    async send(f) { await rx.writeValueWithResponse(f as BufferSource); },
    async close() { link.onClose = () => {}; gatt.disconnect(); },
  };
  tx.addEventListener("characteristicvaluechanged", () => {
    const v = tx.value!;
    link.onFrame(new Uint8Array(v.buffer.slice(v.byteOffset, v.byteOffset + v.byteLength)));
  });
  device.addEventListener("gattserverdisconnected", () => link.onClose());
  await tx.startNotifications();
  return link;
}

/** The simulated radio behind a pretend link (sim.ts). */
export interface Puppet {
  command(text: string): string;
  name: string;
  /** kHz, Hz, spreading factor, coding rate, dBm, repeating. */
  radio: number[];
}

/** Later, but not on a timer: a tab in the background runs those once a second. */
const soon = (fn: () => void) => {
  const c = new MessageChannel();
  c.port1.onmessage = () => { c.port1.close(); fn(); };
  c.port2.postMessage(0);
};

/** Speaks for a simulated radio, so the page can be tried without a real one. */
export function pretendLink(puppet: Puppet): Link {
  const d = { lat: 0, lon: 0, pin: 123456, other: [0, 0, 0, 0], ch: Array.from({ length: 8 }, () => new Uint8Array(48)) };
  d.ch[0].set(enc.encode("Public")); d.ch[0].set(unhex(PUBLIC_KEY), 32);
  const pad = (s: string, n: number) => { const b = new Uint8Array(n); b.set(enc.encode(s)); return b; };
  const answer = (f: Uint8Array): ArrayLike<number> | null => {
    const v = new DataView(f.buffer, f.byteOffset), r = puppet.radio;
    switch (f[0]) {
      case 22: return [13, 14, 50, 8, ...le(d.pin), ...pad("today", 12), ...pad("Pretend radio", 40), ...pad("make-believe", 20), r[5], 0];
      case 1: return [5, 1, r[4] & 255, 22, ...Array.from({ length: 32 }, (_, i) => (i * 37 + 11) & 255),
        ...le(d.lat), ...le(d.lon), d.other[3], d.other[2], d.other[1], d.other[0],
        ...le(r[0]), ...le(r[1]), r[2], r[3], ...enc.encode(puppet.name)];
      case 8: puppet.name = dec.decode(f.subarray(1)); return [0];
      case 12: if (v.getInt8(1) > 22 || v.getInt8(1) < -9) return [1, 6]; puppet.radio = [...r.slice(0, 4), v.getInt8(1), r[5]]; return [0];
      case 6: case 7: return [0];
      case 11: puppet.radio = [v.getUint32(1, true), v.getUint32(5, true), f[9], f[10], r[4], f[11] ?? 0]; return [0];
      case 14: d.lat = v.getInt32(1, true); d.lon = v.getInt32(5, true); return [0];
      case 37: d.pin = v.getUint32(1, true); return [0];
      case 38: d.other = [...f.subarray(1, 5)]; return [0];
      case 31: return f[1] < d.ch.length ? [18, f[1], ...d.ch[f[1]]] : [1, 2];
      case 32: if (f[1] >= d.ch.length) return [1, 2]; d.ch[f[1]] = f.slice(2, 50); return [0];
      case 66: return [29, ...enc.encode(puppet.command(dec.decode(f.subarray(1))) || "Unknown command")];
      case 19: return null;
      default: return [1, 1];
    }
  };
  const link: Link = {
    onFrame: () => {}, onClose: () => {},
    async send(f) {
      if (f.length > 172) throw new Error("frame too long");
      const a = answer(f);
      if (a) soon(() => link.onFrame(Uint8Array.from(a))); else setTimeout(() => link.onClose(), 200);
    },
    async close() {},
  };
  return link;
}
