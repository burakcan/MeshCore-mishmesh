import { at } from "../site";
import type { Puppet } from "./companion";

export interface Sent { channel: boolean; to: number; text: string; ack: number }
export interface Sim extends Puppet {
  kind: "button" | "touch";
  receive(from: number, channel: number, text: string, hop: number): void;
  ack(ack: number, tripMs: number): void;
  home(): void;
  app(label: string, touchApp: number): void;
  chat(withId: number): void;
  onSend: (m: Sent) => void;
  onAdvert: (flood: boolean) => void;
}

export const BUTTON = 0xb1, TOUCH = 0xf1;
const sims: Promise<Sim>[] = [];

let audio: AudioContext | null = null, osc: OscillatorNode, gain: GainNode;
let playing: unknown = null;
export function setSound(on: boolean) {
  if (on && !audio) {
    audio = new AudioContext();
    osc = audio.createOscillator();
    osc.type = "square";
    gain = audio.createGain();
    gain.gain.value = 0;
    osc.connect(gain).connect(audio.destination);
    osc.start();
  }
  if (on) audio?.resume(); else audio?.suspend();
}
function tone(who: unknown, hz: number) {
  if (!audio || audio.state !== "running") return;
  // Both radios beep at once for a channel message; the first one keeps the speaker.
  if (hz > 0) { if (playing && playing !== who) return; playing = who; osc.frequency.value = hz; gain.gain.value = 0.035; }
  else if (playing === who) { playing = null; gain.gain.value = 0; }
}

/** Boots the firmware behind one .radio element and keeps it running while visible. */
export function boot(el: HTMLElement): Promise<Sim> {
  const p = start(el);
  sims.push(p);
  return p;
}

async function start(el: HTMLElement): Promise<Sim> {
  const kind = el.dataset.radio as "button" | "touch";
  const touch = kind === "touch";
  const url = new URL(at(`sim/${kind}.js`), location.href).href;
  const make = (await import(/* @vite-ignore */ url)).default;
  const m = await make();
  const canvas = el.querySelector("canvas")!;
  const g = canvas.getContext("2d")!;
  const t0 = performance.now() - 1000;
  const now = () => performance.now() - t0;
  if (!m._sim_begin(touch ? TOUCH : BUTTON, 0, -new Date().getTimezoneOffset(), now())) throw new Error("sim did not start");
  const w = m._sim_width(), h = m._sim_height();
  const img = g.createImageData(w, h);
  const px = new Uint32Array(img.data.buffer);
  px.fill(0xff000000);
  const wide = new Uint32Array(65536);
  if (touch) for (let v = 0; v < 65536; v++)
    wide[v] = 0xff000000 | (Math.round(((v & 31) * 255) / 31) << 16) | (Math.round((((v >> 5) & 63) * 255) / 63) << 8) | Math.round(((v >> 11) * 255) / 31);

  // Uploading a canvas costs far more than running the firmware, so an unchanged screen is left alone.
  let shown = new Uint8Array(0), wasOn = -1;
  function draw() {
    const p = m._sim_pixels(), on = m._sim_on();
    const raw: Uint8Array = m.HEAPU8.subarray(p, p + w * h * (touch ? 2 : 1));
    let same = on === wasOn && shown.length === raw.length;
    for (let i = 0; same && i < raw.length; i++) same = raw[i] === shown[i];
    if (same) return;
    wasOn = on;
    shown = raw.slice();
    if (!on) px.fill(0xff120c08);
    else if (touch) for (let i = 0; i < px.length; i++) px[i] = wide[(raw[i * 2] << 8) | raw[i * 2 + 1]];
    else for (let i = 0; i < px.length; i++) px[i] = raw[i] ? 0xffffeed2 : 0xff1b110b;
    g.putImageData(img, 0, 0);
  }

  const sim: Sim = {
    kind,
    receive: (from, ch, text, hop) => m.ccall("sim_receive", null, ["number", "number", "string", "number"], [from, ch, text, hop]),
    ack: (ack, ms) => m._sim_ack(ack, ms),
    home: () => m._sim_home(),
    app: (label, id) => m.ccall("sim_app", null, ["string", "number"], [label, id]),
    chat: (id) => m._sim_chat(id),
    command: (text) => m.ccall("sim_command", "string", ["string"], [text]),
    get name() { return m.ccall("sim_name", "string", [], []); },
    set name(n) { m.ccall("sim_set_name", null, ["string"], [n]); },
    get radio() { const p = m._sim_radio() >> 2; return [0, 1, 2, 3, 4, 5].map((i) => new Int32Array(m.HEAPU8.buffer)[p + i]); },
    set radio(r) { m._sim_set_radio(...r); },
    onSend: () => {}, onAdvert: () => {},
  };
  m.onSend = (s: Sent) => sim.onSend(s);
  m.onAdvert = (f: boolean) => sim.onAdvert(f);
  m.onTone = (hz: number) => tone(m, hz);

  if (touch) {
    let held = false;
    const pos = (e: PointerEvent, down: number) => {
      const r = canvas.getBoundingClientRect();
      const x = Math.max(0, Math.min(w - 1, ((e.clientX - r.left) / r.width) * w));
      const y = Math.max(0, Math.min(h - 1, ((e.clientY - r.top) / r.height) * h));
      m._sim_touch(down, x | 0, y | 0);
    };
    canvas.addEventListener("pointerdown", (e) => {
      if (e.button) return;
      e.preventDefault();
      if (!m._sim_on()) { m._sim_wake(); return; }
      held = true;
      canvas.setPointerCapture(e.pointerId);
      pos(e, 1);
    });
    canvas.addEventListener("pointermove", (e) => { if (held) pos(e, 1); });
    for (const t of ["pointerup", "pointercancel"] as const)
      canvas.addEventListener(t, (e) => { if (held) { held = false; pos(e, 0); } });
  } else {
    const down = new Map<number, number>();
    const pin = (n: number, on: boolean, b?: Element | null) => {
      b ??= el.querySelector(`[data-pin="${n}"]`);
      b?.classList.toggle("down", on);
      if (on) { down.set(n, now()); m._sim_pin(n, 1); return; }
      // The firmware polls and debounces, so a very quick click is held long enough to be seen.
      const since = down.get(n);
      if (since === undefined) return;
      down.delete(n);
      setTimeout(() => { if (!down.has(n)) m._sim_pin(n, 0); }, Math.max(0, 60 - (now() - since)));
    };
    el.querySelectorAll<HTMLButtonElement>("[data-pin]").forEach((b) => {
      const n = +b.dataset.pin!;
      b.addEventListener("pointerdown", (e) => { if (e.button) return; b.setPointerCapture(e.pointerId); pin(n, true, b); });
      for (const t of ["pointerup", "pointercancel"]) b.addEventListener(t, () => pin(n, false, b));
      b.addEventListener("contextmenu", (e) => e.preventDefault());
      b.addEventListener("keydown", (e) => { if ((e.key === "Enter" || e.key === " ") && !e.repeat) { e.preventDefault(); pin(n, true, b); } });
      b.addEventListener("keyup", (e) => { if (e.key === "Enter" || e.key === " ") pin(n, false, b); });
      b.addEventListener("blur", () => pin(n, false, b));
    });
    const keys: Record<string, number> = { ArrowUp: 0, ArrowDown: 1, ArrowLeft: 2, ArrowRight: 3, Enter: 4, " ": 4, Escape: 5, Backspace: 5 };
    canvas.addEventListener("keydown", (e) => { if (e.key in keys) { e.preventDefault(); if (!e.repeat) pin(keys[e.key], true); } });
    canvas.addEventListener("keyup", (e) => { if (e.key in keys) pin(keys[e.key], false); });
    canvas.addEventListener("blur", () => [...down.keys()].forEach((n) => pin(n, false)));
  }

  let visible = true;
  new IntersectionObserver((es) => { visible = es[es.length - 1].isIntersecting; }).observe(canvas);
  const frame = () => {
    if (visible) { m._sim_loop(now()); draw(); }
    requestAnimationFrame(frame);
  };
  requestAnimationFrame(frame);
  // Messages and timers keep moving while the radio is scrolled off screen.
  setInterval(() => { if (!visible) m._sim_loop(now()); }, 250);
  el.classList.add("alive");
  return sim;
}
