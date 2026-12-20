import { boot, setSound, BUTTON, TOUCH, type Sim, type Sent } from "./sim";
import { calm } from "./creatures";

const GOAT = 0xa4;
const stage = document.querySelector<HTMLElement>("#village")!;
const air = stage.querySelector<SVGSVGElement>(".air")!;
const NS = "http://www.w3.org/2000/svg";
const wait = (ms: number) => new Promise<void>((r) => setTimeout(r, ms));

const FOLK: Record<number, { node: string; name: string; lines: string[] }> = {
  0x90: { node: "nonna", name: "Nonna", lines: ["Speak up, dear. You are only one bar.", "Have you eaten?", "The soup says hello.", "I am not lost. I am exploring.", "Tell the goat to stand still."] },
  0x65: { node: "gus", name: "Gus", lines: ["copy that. what was it?", "is this thing on", "I climbed a tree for this message", "roger. or gus. whichever"] },
  0x7c: { node: "toast", name: "Cpt. Toast", lines: ["Aye.", "The sea is mostly fine.", "No.", "I have named the antenna Gerald."] },
};
const said: Record<number, number> = {};
const line = (id: number) => { const l = FOLK[id].lines; const i = (said[id] = (said[id] ?? -1) + 1); return l[i % l.length]; };

function spot(node: string) {
  const el = stage.querySelector<HTMLElement>(`[data-node="${node}"]`)!;
  const tip = (el.querySelector(".mast") ?? el).getBoundingClientRect(), box = stage.getBoundingClientRect();
  return { el, x: tip.left + tip.width / 2 - box.left, y: tip.top - box.top };
}

/** One radio hop: a blip on an arc, then the listener perks up. */
async function hop(a: string, b: string, ink = "var(--red)") {
  const from = spot(a), to = spot(b);
  if (!calm.matches) {
    const lift = Math.max(36, Math.abs(to.x - from.x) * 0.22);
    const cx = (from.x + to.x) / 2, cy = Math.min(from.y, to.y) - lift;
    const trail = document.createElementNS(NS, "path");
    trail.setAttribute("d", `M${from.x} ${from.y}Q${cx} ${cy} ${to.x} ${to.y}`);
    trail.setAttribute("pathLength", "1");
    trail.setAttribute("class", "trail");
    trail.style.stroke = ink;
    const dot = document.createElementNS(NS, "circle");
    dot.setAttribute("r", "11");
    dot.style.fill = ink;
    air.append(trail, dot);
    const len = trail.getTotalLength(), t0 = performance.now(), dur = 520;
    await new Promise<void>((done) => {
      const step = () => {
        const t = Math.min(1, (performance.now() - t0) / dur), e = t < 0.5 ? 2 * t * t : 1 - (2 - 2 * t) ** 2 / 2;
        const p = trail.getPointAtLength(len * e);
        dot.setAttribute("cx", `${p.x}`); dot.setAttribute("cy", `${p.y}`);
        trail.style.strokeDashoffset = `${1 - e}`;
        if (t < 1) requestAnimationFrame(step); else done();
      };
      // A hidden tab gets no frames; the message still has to arrive.
      setTimeout(done, dur + 400);
      step();
    });
    dot.remove();
    trail.classList.add("gone");
    setTimeout(() => trail.remove(), 600);
  } else await wait(300);
  to.el.classList.remove("heard");
  void to.el.offsetWidth;
  to.el.classList.add("heard");
}

const radios: Partial<Record<number, Sim>> = {};
const nodeOf = (id: number) => (id === BUTTON ? "button" : id === TOUCH ? "touch" : FOLK[id]?.node);
const other = (id: number) => (id === BUTTON ? TOUCH : BUTTON);

function speak(id: number, text: string) {
  const el = stage.querySelector<HTMLElement>(`[data-node="${FOLK[id].node}"] .bubble`);
  if (!el) return;
  el.textContent = text;
  el.classList.add("up");
  clearTimeout(+(el.dataset.t ?? 0));
  el.dataset.t = String(setTimeout(() => el.classList.remove("up"), 3800));
}

async function gossip(from: number, name: string, text: string, channel = 1) {
  if (FOLK[from]) speak(from, text);
  await hop(nodeOf(from), "goat");
  await Promise.all([BUTTON, TOUCH].filter((r) => r !== from).map(async (r) => {
    await hop("goat", nodeOf(r));
    radios[r]?.receive(from, channel, `${name}: ${text}`, GOAT);
  }));
}

let chatty = 0;
async function sent(from: number, m: Sent) {
  const t0 = performance.now();
  if (m.channel) {
    await gossip(from, from === BUTTON ? "Biscuit" : "Pickle", m.text, m.to);
    if (performance.now() < chatty) return;
    chatty = performance.now() + 9000;
    const who = [0x90, 0x65, 0x7c][Math.floor(Math.random() * 3)];
    await wait(1600);
    await gossip(who, FOLK[who].name, line(who), m.to);
    return;
  }
  const to = nodeOf(m.to);
  if (!to) return;
  await hop(nodeOf(from), "goat");
  await hop("goat", to);
  if (m.to === other(from)) radios[m.to]?.receive(from, -1, m.text, GOAT);
  await hop(to, "goat", "var(--blue)");
  await hop("goat", nodeOf(from), "var(--blue)");
  radios[from]?.ack(m.ack, Math.round(performance.now() - t0));
  if (!FOLK[m.to]) return;
  await wait(1200);
  const reply = line(m.to);
  speak(m.to, reply);
  await hop(to, "goat");
  await hop("goat", nodeOf(from));
  radios[from]?.receive(m.to, -1, reply, GOAT);
}

async function wake(sel: string, id: number) {
  const el = stage.querySelector<HTMLElement>(sel)!;
  try {
    const sim = await boot(el);
    radios[id] = sim;
    sim.onSend = (m) => { sent(id, m); };
    sim.onAdvert = async (flood) => { await hop(nodeOf(id), "goat", "var(--yellow)"); if (flood) await hop("goat", nodeOf(other(id)), "var(--yellow)"); };
  } catch (e) {
    console.error(e);
    el.classList.add("still");
  }
}

const ready = Promise.all([wake(".by-button", BUTTON), wake(".by-touch", TOUCH)]);

let touched = false;
stage.addEventListener("pointerdown", () => { touched = true; }, { once: true });
ready.then(async () => {
  await wait(2600);
  if (!touched) await gossip(0x90, "Nonna", "who put the goat on the hill");
  await wait(3800);
  if (!touched) await gossip(0x65, "Gus", "it was there when I got here");
});

document.querySelectorAll<HTMLElement>("[data-app]").forEach((b) => b.addEventListener("click", () => {
  touched = true;
  document.querySelectorAll("[data-app]").forEach((o) => o.setAttribute("aria-pressed", String(o === b)));
  for (const s of Object.values(radios)) b.dataset.app ? s!.app(b.dataset.app, +b.dataset.touch!) : s!.home();
}));

const shout = document.querySelector<HTMLFormElement>("#shout")!;
shout.addEventListener("submit", (e) => {
  e.preventDefault();
  touched = true;
  const box = shout.elements.namedItem("text") as HTMLInputElement;
  const text = box.value.trim();
  if (!text) { box.focus(); return; }
  box.value = "";
  const cut = [...text].slice(0, 100).join("");
  gossip(0x65, "Gus", cut).then(async () => {
    if (performance.now() < chatty) return;
    chatty = performance.now() + 9000;
    await wait(1500);
    await gossip(0x90, "Nonna", line(0x90));
  });
});

const sound = document.querySelector<HTMLButtonElement>("#sound")!;
sound.addEventListener("click", () => {
  const on = sound.getAttribute("aria-pressed") !== "true";
  sound.setAttribute("aria-pressed", String(on));
  sound.textContent = on ? "Beeps on" : "Beeps off";
  setSound(on);
});
