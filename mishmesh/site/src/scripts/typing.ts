import { calm } from "./creatures";

const pad = [...document.querySelectorAll<HTMLElement>(".pad kbd")], qwerty = [...document.querySelectorAll<HTMLElement>(".qwerty kbd")];
const input = document.querySelector<HTMLInputElement>("#say-text")!;
const el = (id: string) => document.querySelector<HTMLElement>(id)!;
const plural = (n: number, one: string, many: string) => `${n} ${n === 1 ? one : many}`;
let run = 0;

const wait = (ms: number) => new Promise((r) => setTimeout(r, calm.matches ? 0 : ms));
function press(k: HTMLElement) {
  if (!calm.matches) k.animate([{ translate: "0 5px", filter: "brightness(1.5)" }, { translate: "0 0", filter: "none" }], { duration: 170, easing: "ease-out" });
}
const has = (keys: HTMLElement[], c: string) => keys.findIndex((k) => k.dataset.chars?.includes(c));

// One step towards a row or column. The keypad wraps, so three away is one the other way.
function nudge(from: number, to: number) {
  const d = (to - from + 4) % 4;
  return d === 0 ? 0 : d === 3 ? -1 : 1;
}

async function buttons(word: string, me: number) {
  // The firmware's keypad starts on abc.
  let at = 1, presses = 0, nudges = 0, said = "";
  const focus = (i: number) => pad.forEach((k, j) => k.classList.toggle("on", i === j));
  focus(at);
  for (const c of word) {
    const to = has(pad, c);
    while (at !== to) {
      const row = at >> 2, col = at & 3, down = nudge(row, to >> 2);
      at = down ? ((row + down + 4) % 4) * 4 + col : row * 4 + ((col + nudge(col, to & 3) + 4) % 4);
      nudges++; focus(at);
      await wait(110);
      if (me !== run) return;
    }
    const group = pad[at].dataset.chars!;
    for (let i = 0; i <= group.indexOf(c); i++) {
      presses++; press(pad[at]);
      el("#said-b").textContent = said + group[i];
      await wait(170);
      if (me !== run) return;
    }
    said += c;
  }
  el("#cost-b").textContent = `${plural(presses, "press", "presses")} and ${plural(nudges, "nudge", "nudges")} of the stick`;
}
async function fingers(word: string, me: number) {
  let said = "";
  for (const c of word) {
    press(qwerty[has(qwerty, c)]);
    el("#said-p").textContent = said += c;
    await wait(230);
    if (me !== run) return;
  }
  el("#cost-p").textContent = plural(word.length, "tap", "taps");
}
function type() {
  const word = [...input.value.toLowerCase()].filter((c) => has(pad, c) >= 0 && has(qwerty, c) >= 0).join("").trim();
  const me = ++run;
  for (const id of ["#said-b", "#said-p", "#cost-b", "#cost-p"]) el(id).textContent = "\u00a0";
  if (!word) { el("#said-b").textContent = "Just letters, please."; return; }
  buttons(word, me); fingers(word, me);
}
el("#say").addEventListener("submit", (e) => { e.preventDefault(); type(); });
const seen = new IntersectionObserver(([e]) => { if (e.isIntersecting) { seen.disconnect(); type(); } }, { threshold: 0.4 });
seen.observe(el(".typing"));
