import { boot, BUTTON, TOUCH, type Sim } from "./sim";

const dock = document.querySelector<HTMLElement>("#dock")!;
let radios: Promise<Sim[]> | null = null;

function start() {
  radios ??= Promise.all([...dock.querySelectorAll<HTMLElement>(".radio")].map(boot)).then((sims) => {
    const touch = sims.find((s) => s.kind === "touch")!, button = sims.find((s) => s.kind === "button")!;
    for (const [me, id, them, theirs] of [[button, BUTTON, touch, TOUCH], [touch, TOUCH, button, BUTTON]] as const)
      me.onSend = (m) => setTimeout(() => {
        if (m.channel) them.receive(id, m.to, `${id === BUTTON ? "Biscuit" : "Pickle"}: ${m.text}`, 0xa4);
        else { if (m.to === theirs) them.receive(id, -1, m.text, 0xa4); me.ack(m.ack, 900); }
      }, 900);
    return sims;
  });
  return radios;
}

const narrow = matchMedia("(max-width: 1180px)");
if (!narrow.matches) start();
narrow.addEventListener("change", () => { if (!narrow.matches) start(); });

let opener: HTMLElement | null = null;
document.querySelectorAll<HTMLButtonElement>(".show").forEach((b) => b.addEventListener("click", async () => {
  opener = b;
  dock.classList.add("open");
  for (const s of await start()) {
    if (b.dataset.chat) s.chat(s.kind === "touch" ? BUTTON : TOUCH);
    else if (b.dataset.app) s.app(b.dataset.app, +b.dataset.touch!);
    else s.home();
  }
  if (narrow.matches) dock.querySelector<HTMLElement>(".dock-close")!.focus();
}));
const shut = () => { dock.classList.remove("open"); opener?.focus(); };
dock.querySelector(".dock-close")!.addEventListener("click", shut);
addEventListener("keydown", (e) => { if (e.key === "Escape" && dock.classList.contains("open") && !(e.target instanceof HTMLCanvasElement)) shut(); });

const links = [...document.querySelectorAll<HTMLAnchorElement>(".toc a")];
const spy = new IntersectionObserver((es) => es.forEach((e) => {
  if (e.isIntersecting) links.forEach((a) => a.classList.toggle("on", a.hash === `#${e.target.id}`));
}), { rootMargin: "-25% 0px -70%" });
document.querySelectorAll(".pages section").forEach((s) => spy.observe(s));
