import type { Board } from "../site";
import type { Say } from "./ports";
import { $, canSerial, guard, oops } from "./bench";

const shop = $(".shop");
const boards: Board[] = JSON.parse(shop.dataset.boards!);

let busy = false;
guard(() => busy);

type Files = Partial<Record<"zip" | "uf2" | "merged", string>>;
let manifest: { version: string; base: string; boards: Record<string, Record<string, Files>> } | null = null;

// ?board= comes from the line-up on the front page.
const asked = new URLSearchParams(location.search).get("board");
const askedInput = [...document.querySelectorAll<HTMLInputElement>("[name=board]")].find((i) => i.value === asked);
if (askedInput) askedInput.checked = true;

const picked = (name: string) => document.querySelector<HTMLInputElement>(`[name=${name}]:checked`)?.value;
// Only asked for once both are picked; the steps that use them stay hidden until then.
const board = () => boards.find((b) => b.id === picked("board"))!;
const link = () => picked("link")!;
const files = (): Files => manifest?.boards[board().file]?.[link()] ?? {};
const flashBtn = $<HTMLButtonElement>("#do-flash");
const march = $("#march"), again = $<HTMLButtonElement>("#again");

function refresh() {
  document.querySelectorAll<HTMLFieldSetElement>(".flow fieldset").forEach((f) => { f.disabled = busy; });
  $("#how").hidden = !picked("board");
  const ready = !!picked("board") && !!picked("link");
  $("#flash").hidden = $("#by-hand").hidden = !ready;
  if (!ready) return;
  const b = board(), f = files(), nrf = b.chip === "nrf52";
  const has = nrf ? f.zip : f.merged;
  flashBtn.disabled = busy || !canSerial || !has;
  $("#which").textContent = has ? `mishmesh ${manifest!.version}, on MeshCore ${manifest!.base}`
    : !manifest ? "Could not find the firmware files. Try the releases page."
    : `The ${b.name} is not in a release yet. If you have built it yourself, use your own file below.`;
  $("[data-uf2]").hidden = !b.bootDrive;
  $<HTMLAnchorElement>("#uf2").href = f.uf2 ? shop.dataset.firmware + f.uf2 : shop.dataset.releases!;
  $("[data-merged]").hidden = nrf || !f.merged;
  if (f.merged) $<HTMLAnchorElement>("#merged").href = shop.dataset.firmware + f.merged;
  $("#own-hint").textContent = nrf ? "Pick the .zip that PlatformIO or build.sh leaves next to the .uf2."
    : "Pick the -merged.bin that build.sh leaves in out/. It works for updates and new radios. A plain firmware.bin only updates a radio that already runs mishmesh.";
  $<HTMLInputElement>("#own-file").accept = nrf ? ".zip" : ".bin";
  $<HTMLButtonElement>("#own").disabled = busy || !canSerial;
}
document.querySelectorAll("[name=board], [name=link]").forEach((i) => i.addEventListener("change", () => {
  const next = ["#how", "#flash"].map((s) => $(s)).find((s) => s.hidden);
  march.hidden = true;   // what it says is about the previous choice
  refresh();
  if (next && !next.hidden) next.scrollIntoView({ block: "nearest", behavior: matchMedia("(prefers-reduced-motion: reduce)").matches ? "instant" : "smooth" });
}));
$("#no-serial").hidden = canSerial;
fetch(`${shop.dataset.firmware}manifest.json`).then((r) => (r.ok ? r.json() : null)).catch(() => null).then((m) => { manifest = m; refresh(); });

const say: Say = {
  status(t) { $("#flash-says").textContent = t; },
  progress(f) { march.style.setProperty("--p", f.toFixed(4)); },
  click(text, label) {
    say.status(text);
    again.textContent = label;
    again.hidden = false;
    again.focus();
    return new Promise((r) => { again.onclick = () => { again.hidden = true; r(); }; });
  },
};

async function flash(load: () => Promise<Uint8Array>) {
  if (busy) return;
  busy = true; refresh();
  march.hidden = false;
  $("#thanks").hidden = true;
  march.className = "march";
  say.progress(0);
  say.status("Pick your radio from the list.");
  const b = board();
  try {
    const bytes = await load();
    const { flashEsp, flashNrf } = await ports();
    if (b.chip === "nrf52") await flashNrf(bytes, say);
    else await flashEsp(bytes, say);
    march.classList.add("done");
    say.status("Done. It is restarting. On a brand new radio a short setup asks for a name, region and time." + (b.bootDrive ? "" : " If the screen stays dark, unplug it and plug it back in."));
    $("#thanks").hidden = false;
  } catch (e) {
    console.error(e);
    march.classList.add("sad");
    say.status(oops(e) + (b.bootDrive && (e as Error).name !== "NotFoundError" ? " If it stays quiet, press reset twice and copy the .uf2 over by hand. That always works." : "")
      + (!b.bootDrive && (e as Error).name !== "NotFoundError" ? " If it does not answer, unplug it, hold its button while you plug it back in, and try again." : ""));
    if (b.bootDrive) $<HTMLDetailsElement>("#by-hand").open = true;
  }
  again.hidden = true;
  busy = false; refresh();
}

// The port picker needs a recent click, so the file is fetched ahead of it.
const cache = new Map<string, Promise<Uint8Array>>();
function fetchFile(name: string) {
  let p = cache.get(name);
  if (!p) {
    p = fetch(shop.dataset.firmware + name).then(async (r) => { if (!r.ok) throw new Error("Could not download the firmware."); return new Uint8Array(await r.arrayBuffer()); });
    p.catch(() => cache.delete(name));
    cache.set(name, p);
  }
  return p;
}
const ports = () => import("./ports");
const wanted = () => (board().chip === "nrf52" ? files().zip : files().merged);
for (const t of ["pointerenter", "focus"]) flashBtn.addEventListener(t, () => { const n = wanted(); if (n) fetchFile(n).catch(() => {}); ports().catch(() => {}); });
flashBtn.addEventListener("click", () => { const name = wanted()!; flash(() => fetchFile(name)); });

const own = $<HTMLInputElement>("#own-file");
$("#own").addEventListener("click", () => own.click());
own.addEventListener("change", async () => {
  const f = own.files?.[0];
  own.value = "";
  if (!f) return;
  march.hidden = false;
  await say.click(`${f.name} it is.`, "Flash this file");
  flash(async () => new Uint8Array(await f.arrayBuffer()));
});
