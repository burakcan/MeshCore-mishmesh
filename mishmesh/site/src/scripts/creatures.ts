export const calm = matchMedia("(prefers-reduced-motion: reduce)");

// Every eye on the page looks at the pointer. Pupils glide to where they should be instead of
// jumping there, and the loop stops once they have arrived.
interface Look { x: number; y: number; tx: number; ty: number }
const looks = new Map<HTMLElement, Look>();
let px = 0, py = 0, moved = false, running = false, last = 0;

function aim() {
  document.querySelectorAll<HTMLElement>(".eye").forEach((eye) => {
    const r = eye.getBoundingClientRect();
    if (!r.width || r.bottom < 0 || r.top > innerHeight) return;
    const dx = px - (r.left + r.width / 2), dy = py - (r.top + r.height / 2);
    const k = 0.24 / Math.max(90, Math.hypot(dx, dy));
    const l = looks.get(eye) ?? { x: 0.1, y: 0.15, tx: 0, ty: 0 };
    l.tx = dx * k; l.ty = dy * k;
    looks.set(eye, l);
  });
}
function glide(now: number) {
  const k = calm.matches ? 1 : 1 - Math.exp(-Math.min(50, now - last) / 70);
  last = now;
  if (moved) { aim(); moved = false; }
  let busy = false;
  for (const [eye, l] of looks) {
    const dx = l.tx - l.x, dy = l.ty - l.y;
    if (Math.abs(dx) + Math.abs(dy) < 0.002) continue;
    busy = true;
    l.x += dx * k; l.y += dy * k;
    eye.style.setProperty("--lx", l.x.toFixed(3)); eye.style.setProperty("--ly", l.y.toFixed(3));
  }
  running = busy;
  if (busy) requestAnimationFrame(glide);
}
addEventListener("pointermove", (e) => {
  px = e.clientX; py = e.clientY; moved = true;
  if (!running) { running = true; last = performance.now(); requestAnimationFrame(glide); }
}, { passive: true });

// Only the inside of a letter hops. The letter itself is the hover target and has to stay put,
// or it jumps out from under the pointer and starts over.
const hops = new WeakMap<HTMLElement, Animation>();
function hop(letter: HTMLElement, delay = 0) {
  if (calm.matches || hops.get(letter)?.playState === "running") return;
  hops.set(letter, letter.querySelector(".bod")!.animate([
    { transform: "none", easing: "ease-out" },
    { transform: "translateY(-.05em)", offset: 0.45, easing: "ease-in-out" },
    { transform: "none" },
  ], { duration: 420, delay }));
}
document.querySelectorAll<HTMLElement>(".mark").forEach((mark) => {
  const letters = [...mark.querySelectorAll<HTMLElement>(".cr")];
  const wave = (from: number) => letters.forEach((l, i) => hop(l, Math.abs(i - from) * 80));
  letters.forEach((l, i) => {
    l.addEventListener("pointerenter", (e) => { if (e.pointerType === "mouse") hop(l); });
    if (!mark.closest("a")) l.addEventListener("click", () => wave(i));
  });
});
