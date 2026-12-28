import { $, canSerial, guard, oops } from "./bench";
import { bluetoothLink, clip, Companion, hashtagKey, hex, pretendLink, PUBLIC_KEY, serialLink, type Channel, type Info, type Link, type Radio, type Setting } from "./companion";
import { edits, fromCopy, idle, layout, reads, steps, toCopy, type Item } from "./settings";
import { cover, pixels } from "./picture";
import { boot, type Sim } from "./sim";

const shop = $(".shop"), form = $<HTMLFormElement>("#settings"), bed = $("#yours");
const presets: (Radio & { name: string })[] = JSON.parse(shop.dataset.presets!);
const field = (n: string) => form.elements.namedItem(n) as HTMLInputElement;
// With the form open, the bar at the bottom of the screen is the only place sure to be seen.
const tell = (t: string, bad = false) => {
  const here = $(form.hidden ? "#yours-says" : "#bar-says"), other = $(form.hidden ? "#bar-says" : "#yours-says");
  here.textContent = t; other.textContent = "";
  here.classList.toggle("bad", bad);
  $("#yours-status").hidden = !$("#yours-says").textContent;
};
const make = <K extends keyof HTMLElementTagNameMap>(tag: K, props: Record<string, unknown> = {}, ...kids: (Node | string)[]) => {
  const el = document.createElement(tag);
  Object.assign(el, props);
  el.append(...kids);
  return el;
};
const plain = (text: string, click: () => void) => {
  const b = make("button", { type: "button", className: "btn plain", textContent: text });
  b.addEventListener("click", click);
  return b;
};

/** One long job at a time: the buttons that would get in its way are off until it is done. */
let busy = false;
const hold = (on: boolean) => { busy = $<HTMLButtonElement>("#save").disabled = $<HTMLButtonElement>("#bye").disabled = on; };

let radio: Companion | null = null, via = "", info: Info;
let was: Channel[] = [], channels: Channel[] = [];
let settings: Setting[] | null = null, want: Record<string, number> = {};
let repliesWere: string[] = [], replies: string[] = [];
// A picture chosen here goes to the radio on Save; its thumbnail stays for as long as we are connected.
let picture: { wide: Uint8Array; tall: Uint8Array } | null = null, thumb = "";
let clean = "";
guard(() => busy || (!!radio && now() !== clean));

const inForm = (): Radio => ({ freq: +field("freq").value, bw: +field("bw").value, sf: +field("sf").value, cr: +field("cr").value });
const same = (a: Radio, b: Radio) => Math.abs(a.freq - b.freq) < 0.0006 && Math.abs(a.bw - b.bw) < 0.06 && a.sf === b.sf && a.cr === b.cr;
const telemetry = () => +field("askbase").value | (+field("askloc").value << 2) | (+field("askenv").value << 4);
const wantReplies = () => replies.map((r) => r.trim()).filter(Boolean);
const ownWall = () => settings?.find((s) => s.key === "wall")?.names.indexOf("Custom") ?? -1;
const now = () => JSON.stringify([field("name").value, inForm(), field("tx").value, field("lat").value, field("lon").value, field("share").checked, telemetry(), field("pin").value, channels, want, wantReplies(), !!picture && want.wall === ownWall()]);
const mark = () => {
  const kept = now() === clean;
  $("#unsaved").textContent = kept ? "" : "Not saved yet";
  form.classList.toggle("dirty", !kept);
  if (!kept && $("#bar-says").textContent!.startsWith("Saved")) tell("");
};

function putRadio(r: Radio) {
  field("freq").value = String(+r.freq.toFixed(3));
  const bw = form.elements.namedItem("bw") as unknown as HTMLSelectElement;
  const known = [...bw.options].find((o) => Math.abs(+o.value - r.bw) < 0.06);
  if (known) bw.value = known.value; else { bw.add(new Option(String(r.bw))); bw.value = String(r.bw); }
  field("sf").value = String(r.sf); field("cr").value = String(r.cr);
  field("preset").value = String(presets.findIndex((p) => same(p, r))).replace("-1", "");
}

/* on-device settings */
const rows = new Map<string, HTMLElement>();
function set(key: string, value: number) { want[key] = value; shade(); mark(); }
function shade() { for (const [key, el] of rows) el.hidden = idle(key, want); }

function row(s: Setting, it: Item) {
  const id = `set-${s.key}`, help = it.help ? [make("small", { textContent: it.help })] : [];
  // Turning off the link we are talking over would strand the page.
  const cutoff = s.key === "ble" && via === "ble";
  if (cutoff) help.push(make("small", { textContent: "You are connected through it, so not from here." }));
  if (s.kind === "b") {
    const box = make("input", { type: "checkbox", id, checked: !!want[s.key], disabled: cutoff });
    box.addEventListener("change", () => set(s.key, +box.checked));
    return make("label", { className: "set flip" }, make("span", {}, it.label, ...help), box);
  }
  const list = s.kind === "c" ? s.names.map((n, i): [number, string] => [i, n]) : steps(s);
  if (list) {
    const pick = make("select", { id });
    if (!list.some(([v]) => v === want[s.key])) list.push([want[s.key], String(want[s.key])]);
    for (const [v, n] of list) pick.add(new Option(n, String(v)));
    pick.value = String(want[s.key]);
    pick.addEventListener("change", () => set(s.key, +pick.value));
    return make("label", { className: "set" }, make("span", {}, it.label, ...help), pick);
  }
  const out = make("output", { textContent: reads(s, want[s.key]) });
  const slide = make("input", { type: "range", id, min: String(s.min), max: String(s.max), value: String(want[s.key]) });
  slide.addEventListener("input", () => { out.textContent = reads(s, +slide.value); set(s.key, +slide.value); });
  return make("label", { className: "set" }, make("span", {}, it.label, " ", out, ...help), slide);
}

/** Wallpapers are picked by their picture, and one of them can be the visitor's own. */
function wallpaper(s: Setting) {
  const own = ownWall();
  const file = make("input", { type: "file", accept: "image/*", hidden: true });
  const pick = make("div", { className: "walls" });
  const image = (src: string) => make("img", { src, alt: "", width: 320, height: 240 });
  s.names.forEach((n, i) => {
    const dot = make("input", { type: "radio", name: "wall", value: String(i), checked: want.wall === i });
    dot.addEventListener("change", () => { set("wall", i); if (i === own && !thumb) file.click(); });
    const shot = /^(Aurora|Dusk|Mesh|Waves)$/.test(n) ? image(`${shop.dataset.shots}wall-${n.toLowerCase()}.png`)
      : i === own && thumb ? image(thumb) : make("i", { className: i === own ? "blank own" : "blank" });
    pick.append(make("label", {}, dot, shot, i === own ? "Your own" : n));
  });
  if (own < 0) return [pick];
  const wide = make("canvas", { width: 320, height: 240 }), tall = make("canvas", { width: 240, height: 320 });
  const preview = make("div", { className: "crops", hidden: true }, wide, tall);
  file.addEventListener("change", async () => {
    const f = file.files?.[0];
    file.value = "";
    if (!f) return;
    try {
      const img = await createImageBitmap(f);
      cover(wide, img); cover(tall, img);
      picture = { wide: pixels(wide), tall: pixels(tall) };
      thumb = wide.toDataURL();
      preview.hidden = false;
      const dot = pick.querySelector<HTMLInputElement>(`[value="${own}"]`)!;
      dot.checked = true;
      dot.nextElementSibling!.replaceWith(image(thumb));
      set("wall", own);
      tell("");
    } catch (e) { console.error(e); tell("Your browser cannot open that picture. Try a JPEG or PNG.", true); }
  });
  return [pick, make("div", { className: "own-wall" },
    make("p", {}, "Your own picture needs an SD card in the radio. It is cropped for both ways you can hold it, and sent when you save. That takes a couple of minutes over Bluetooth."),
    plain("Choose a picture", () => file.click()), file, preview)];
}
async function sendPicture(r: Companion, p: { wide: Uint8Array; tall: Uint8Array }) {
  const bar = $<HTMLProgressElement>("#sending"), t0 = performance.now();
  let said = 0;
  bar.value = 0; bar.hidden = false;
  try {
    await r.setPicture(p.wide, p.tall, (f) => {
      bar.value = f;
      const t = performance.now(), left = ((t - t0) / f) * (1 - f) / 1000;
      if (t - said < 1000) return;
      said = t;
      tell(f < 0.02 ? "Sending the picture..." : `Sending the picture. About ${left > 90 ? `${Math.round(left / 60)} minutes` : left > 10 ? `${Math.ceil(left / 5) * 5} seconds` : "a few seconds"} to go.`);
    });
  } finally { bar.hidden = true; }
}
/** The saved state with one setting changed, for things that are sent the moment they are asked for. */
function rebase(state: string, key: string, value: number) {
  const all = JSON.parse(state);
  all[9][key] = value;
  return JSON.stringify(all);
}

function quickReplies() {
  const list = make("ul", { className: "list replies" });
  const add = plain("Add a reply", () => { replies.push(""); draw(); list.querySelector<HTMLInputElement>("li:last-child input")?.focus(); });
  const draw = () => {
    list.hidden = !replies.length;
    list.replaceChildren(...replies.map((r, i) => {
      const box = make("input", { type: "text", value: r, ariaLabel: `Quick reply ${i + 1}` });
      box.addEventListener("input", () => { box.value = replies[i] = clip(box.value, 64); mark(); });
      const x = make("button", { type: "button", textContent: "Remove", ariaLabel: `Remove quick reply ${i + 1}` });
      x.addEventListener("click", () => { replies.splice(i, 1); draw(); mark(); });
      return make("li", {}, box, x);
    }));
    add.hidden = replies.length >= 10;
  };
  draw();
  return make("div", { className: "sub" }, make("h3", { textContent: "Quick replies" }), list, add);
}

function wifi(s: Setting) {
  const state = make("p", {}), list = make("ul", { className: "list nets", hidden: true });
  const show = async () => {
    const w = await radio!.wifi();
    state.textContent = w.state === "connected" ? `Connected to ${w.ssid}, at ${w.address}.` : w.state === "connecting" ? `Connecting to ${w.ssid}...` : w.state === "off" ? "Wi-Fi is off." : "Not connected to anything.";
    return w.state;
  };
  // Joining takes a moment and can fail quietly, so watch it until it settles.
  const settle = async () => { for (let i = 0; i < 12 && radio; i++) { if (await show() !== "connecting" && i > 1) return; await new Promise((r) => setTimeout(r, 1000)); } };
  const act = (what: () => Promise<unknown>) => async () => {
    look.disabled = true;
    tell("");
    try { await what(); } catch (e) { console.error(e); tell(oops(e, via), true); }
    look.disabled = false;
  };
  const scan = async () => {
    if (!s.value) {
      await radio!.setSetting("wifi", 1);
      s.value = 1;
      $<HTMLInputElement>("#set-wifi").checked = true;
      clean = rebase(clean, "wifi", 1);
      set("wifi", 1);
    }
    state.textContent = "Looking around...";
    const nets = await radio!.networks();
    list.hidden = !nets.length;
    list.replaceChildren(...nets.map((n) => {
      const li = make("li", {}, make("b", { textContent: n.ssid }), make("small", { textContent: [n.saved ? "saved" : n.secure ? "needs a password" : "open", n.failed ? "wrong password last time" : ""].filter(Boolean).join(", ") }));
      const join = async (pass: string | null) => { await radio!.joinWifi(n.ssid, pass); await settle(); await scan(); };
      const b = make("button", { type: "button", textContent: "Join" });
      b.addEventListener("click", () => {
        if (n.saved && !n.failed) return act(() => join(null))();
        if (!n.secure) return act(() => join(""))();
        const pass = make("input", { type: "password", maxLength: 63, ariaLabel: `Password for ${n.ssid}`, placeholder: "Password", autocomplete: "off" });
        const go = act(() => join(pass.value));
        pass.addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); go(); } });
        b.replaceWith(pass, plain("Join", go));
        pass.focus();
      });
      li.append(b);
      if (n.saved) {
        const x = make("button", { type: "button", textContent: "Forget" });
        x.addEventListener("click", act(async () => { await radio!.forgetWifi(n.ssid); await scan(); }));
        li.append(x);
      }
      return li;
    }));
    await show();
  };
  const look = plain("Look for networks", act(scan));
  show().catch(() => {});
  return make("div", { className: "sub" }, make("h3", { textContent: "Wi-Fi networks" }), state, list, look,
    make("small", { textContent: "Joining and forgetting happen right away. Your password goes to the radio and nowhere else." }));
}

/** One group of settings at a time, picked from the list beside it. */
let at = "radio";
function turn(to: string) {
  const panes = [...document.querySelectorAll<HTMLElement>(".pane")];
  at = panes.some((p) => p.dataset.id === to) ? to : "radio";
  for (const p of panes) p.hidden = p.dataset.id !== at;
  for (const b of document.querySelectorAll<HTMLButtonElement>("#index button")) {
    const here = b.dataset.to === at;
    b.ariaCurrent = here ? "true" : null;
    // On a phone the list is a strip that scrolls sideways.
    if (here) b.parentElement!.scrollTo({ left: b.offsetLeft - 24, behavior: "smooth" });
  }
}
function groups() {
  const more = $("#more");
  more.replaceChildren();
  rows.clear();
  for (const g of settings ? layout(settings) : []) {
    const pane = make("section", { className: "pane" }), sheet = make("div", { className: "sets" });
    for (const it of g.items) {
      const s = settings!.find((o) => o.key === it.key)!;
      if (s.key === "wall") { pane.append(...wallpaper(s)); continue; }
      const el = row(s, it);
      rows.set(s.key, el);
      sheet.append(el);
    }
    if (sheet.children.length) pane.append(sheet);
    if (g.id === "messages") pane.append(quickReplies());
    if (g.id === "links" && settings!.some((s) => s.key === "wifi")) pane.append(wifi(settings!.find((s) => s.key === "wifi")!));
    pane.dataset.id = g.id;
    pane.dataset.title = g.title;
    more.append(pane);
  }
  $("#index").replaceChildren(...[...document.querySelectorAll<HTMLElement>(".pane")].map((p) => {
    p.ariaLabel = p.dataset.title!;
    const b = make("button", { type: "button", textContent: p.dataset.title! });
    b.dataset.to = p.dataset.id!;
    b.addEventListener("click", () => {
      turn(p.dataset.id!);
      // A long group may have been scrolled well past the start of the next one.
      if (form.getBoundingClientRect().top < 0) form.scrollIntoView({ behavior: "instant" });
    });
    return b;
  }));
  turn(at);
  shade();
  $("#old").hidden = !!settings;
}

function paint() {
  $("#tx-says").textContent = `${field("tx").value} dBm`;
  $("#ch-list").replaceChildren(...channels.map((c) => {
    const x = make("button", { type: "button", textContent: "Remove", ariaLabel: `Remove ${c.name}` });
    x.addEventListener("click", () => { channels = channels.filter((o) => o !== c); paint(); });
    return make("li", {}, make("b", { textContent: c.name }), x);
  }));
  $("#ch-list").hidden = !channels.length;
  mark();
}
function fill() {
  const placed = info.lat || info.lon;
  field("name").value = info.name;
  field("tx").max = String(info.maxTxPower);
  field("tx").value = String(info.txPower);
  field("lat").value = placed ? String(info.lat) : "";
  field("lon").value = placed ? String(info.lon) : "";
  field("share").checked = info.shareLocation > 0;
  ["askbase", "askloc", "askenv"].forEach((n, i) => { field(n).value = String((info.telemetry >> (i * 2)) & 3); });
  field("pin").value = info.pin ? String(info.pin) : "";
  putRadio(info.radio);
  const pretend = PRETEND[via];
  $("#who").textContent = pretend ?? (info.model || "Your radio");
  $("#what").textContent = pretend ? "A pretend one. Have a play, nothing here is real." : `Firmware ${info.version}`;
  want = Object.fromEntries((settings ?? []).map((s) => [s.key, s.value]));
  replies = [...repliesWere];
  groups();
  clean = now();
  paint();
}
async function read(progress?: (f: number) => void) {
  info = await radio!.hello();
  was = await radio!.channels(info.maxChannels);
  channels = was.map((c) => ({ ...c }));
  settings = await radio!.settings(progress);
  repliesWere = settings ? await radio!.replies() : [];
  fill();
}

function gone() {
  radio = null;
  picture = null; thumb = "";
  form.hidden = true;
  $("#greet").hidden = false;
  bed.classList.remove("beside");
}
async function bye() { if (radio) { const r = radio; gone(); await r.close(); tell(""); } }
const PRETEND: Record<string, string> = { button: "Wio Tracker L1", touch: "Wio Tracker L2" };
const puppets = new Map<string, Promise<Sim>>();
async function puppet(kind: string): Promise<Link> {
  const el = $(`#puppets [data-radio="${kind}"]`);
  document.querySelectorAll<HTMLElement>("#puppets .radio").forEach((r) => { r.hidden = r !== el; });
  bed.classList.add("beside");
  if (!puppets.has(kind)) puppets.set(kind, boot(el).then((s) => { s.name = PRETEND[kind]; return s; }));
  try { return pretendLink(await puppets.get(kind)!); }
  catch (e) { puppets.delete(kind); throw e; }
}

document.querySelectorAll<HTMLButtonElement>("[data-via]").forEach((b) => {
  const how = b.dataset.via!;
  if ((how === "usb" && !canSerial) || (how === "ble" && !("bluetooth" in navigator))) { b.disabled = true; b.title = "This browser cannot do that"; }
  b.addEventListener("click", async () => {
    if (busy) return;
    busy = true;
    const doors = [...document.querySelectorAll<HTMLButtonElement>("#greet [data-via]")].filter((d) => !d.disabled), bar = $<HTMLProgressElement>("#reading");
    doors.forEach((d) => { d.disabled = true; });
    tell(how === "ble" ? "Pick your radio from the list. If your computer then asks for a PIN, the radio shows it in the quick settings on its home screen." : how === "usb" ? "Pick your radio from the list." : "Waking it up...");
    try {
      const l = how === "ble" ? await bluetoothLink() : how === "usb" ? await serialLink(await navigator.serial.requestPort()) : await puppet(how);
      via = how;
      radio = new Companion(l);
      radio.onClose = () => { gone(); tell("The radio disconnected.", true); };
      if (how !== "ble") tell("Reading its settings...");
      bar.removeAttribute("value"); bar.hidden = false;
      try { await read((f) => { bar.value = f; if (how === "ble") tell("Reading its settings..."); }); } catch (e) {
        const r = radio; gone(); await r?.close();
        throw how === "usb" && /did not answer/.test(String(e)) ? new Error("It did not answer. A radio with the Bluetooth build only talks over Bluetooth, so try that.") : e;
      }
      $("#greet").hidden = true;
      form.hidden = false;
      turn("radio");
      tell("");
      scrollTo({ top: 0, behavior: "instant" });
      $("#who").focus();
    } catch (e) { console.error(e); if (!radio) gone(); tell(oops(e, how), true); }
    bar.hidden = true;
    busy = false;
    doors.forEach((d) => { d.disabled = false; });
  });
});
$("#bye").addEventListener("click", bye);

form.addEventListener("input", (e) => {
  const n = (e.target as HTMLInputElement).name;
  if (n === "name") field("name").value = clip(field("name").value, 31);
  if (n === "preset" && field("preset").value) putRadio(presets[+field("preset").value]);
  if (["freq", "bw", "sf", "cr"].includes(n)) putRadio(inForm());
  if (n === "name" || n === "tx") paint();
  mark();
});
$("#locate").addEventListener("click", () => navigator.geolocation.getCurrentPosition(
  (p) => { field("lat").value = p.coords.latitude.toFixed(5); field("lon").value = p.coords.longitude.toFixed(5); mark(); },
  () => tell("Your browser would not say where you are.", true)));
$("#clock").addEventListener("click", async () => {
  // The radio refuses to go back in time, which only means its own clock is ahead.
  try { await radio!.setTime(Math.floor(Date.now() / 1000)); tell("Its clock is set."); }
  catch (e) { tell(/did not answer/.test(String(e)) ? oops(e) : "Its clock is ahead of this computer's, so it kept its own.", true); }
});

const chName = $<HTMLInputElement>("#ch-name"), chKey = $<HTMLInputElement>("#ch-key");
async function addChannel() {
  const name = clip(chName.value.trim(), 31), given = chKey.value.trim().toLowerCase();
  if (!name) { chName.focus(); return; }
  if (given && !/^[0-9a-f]{32}$/.test(given)) { tell("A key is exactly 32 characters, 0 to 9 and a to f.", true); chKey.focus(); return; }
  if (channels.some((c) => c.name === name)) { tell(`It already has ${name}.`, true); return; }
  if (channels.length >= info.maxChannels) { tell("It has no room for more channels.", true); return; }
  const key = given || (name.startsWith("#") ? await hashtagKey(name) : name === "Public" ? PUBLIC_KEY : hex(crypto.getRandomValues(new Uint8Array(16))));
  let index = 0;
  while (channels.some((c) => c.index === index)) index++;
  channels.push({ index, name, key });
  channels.sort((a, b) => a.index - b.index);
  chName.value = chKey.value = "";
  tell("");
  paint();
}
$("#ch-add").addEventListener("click", addChannel);
for (const i of [chName, chKey]) i.addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); addChannel(); } });

// A field in a group that is not on show cannot show the browser's complaint.
form.addEventListener("invalid", (e) => { if (form.querySelector(":invalid:not(fieldset)") === e.target) turn((e.target as HTMLElement).closest<HTMLElement>(".pane")!.dataset.id!); }, true);
form.addEventListener("submit", async (e) => {
  e.preventDefault();
  if (!radio || busy) return;
  hold(true);
  tell("Saving...");
  try {
    const r = radio, name = field("name").value.trim(), to = inForm();
    if (name !== info.name) await r.setName(name);
    if (+field("tx").value !== info.txPower) await r.setTxPower(+field("tx").value);
    const lat = +field("lat").value, lon = +field("lon").value;
    if (lat !== info.lat || lon !== info.lon) await r.setPosition(lat, lon);
    // This one also carries the old acks and auto-add values, so it goes before the settings that change them.
    if (field("share").checked !== info.shareLocation > 0 || telemetry() !== (info.telemetry & 63)) await r.setSharing(info, field("share").checked, telemetry());
    const pin = +field("pin").value, newPin = pin !== info.pin;
    if (newPin) await r.setPin(pin);
    for (const c of was) if (!channels.some((o) => o.index === c.index)) await r.setChannel(c.index, "", "00".repeat(16));
    for (const c of channels) if (!was.some((o) => o.index === c.index && o.name === c.name && o.key === c.key)) await r.setChannel(c.index, c.name, c.key);
    if (!same(to, info.radio)) await r.setRadio(to, info.repeat);
    if (settings) {
      await r.setReplies(repliesWere, wantReplies());
      // A picture can still fail after this, and the next Save must not remove them twice.
      repliesWere = wantReplies();
      const sending = want.wall === ownWall() ? picture : null;
      // The radio switches to a new picture by itself. Bluetooth going off has to stay last.
      for (const s of edits(settings, want)) {
        if (s.key === "ble" && sending && picture) { await sendPicture(r, sending); picture = null; }
        if (s.key !== "wall" || !sending) await r.setSetting(s.key, want[s.key]);
      }
      if (sending && picture) { await sendPicture(r, sending); picture = null; }
    }
    await read();
    tell(`Saved.${newPin ? " The new PIN counts from the next restart." : ""}`);
  } catch (err) { console.error(err); tell(oops(err, via), true); }
  hold(false);
});

$("#to-file").addEventListener("click", () => {
  const copy = { mishmesh: 1, name: field("name").value, radio: inForm(), txPower: +field("tx").value,
    lat: +field("lat").value, lon: +field("lon").value, share: field("share").checked, telemetry: telemetry(), channels,
    ...(settings ? { settings: toCopy(settings, want), replies: wantReplies() } : {}) };
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([JSON.stringify(copy, null, 2)], { type: "application/json" }));
  a.download = `${copy.name.replace(/[^\w-]+/g, "-") || "radio"}.mishmesh.json`;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
});
const copyFile = $<HTMLInputElement>("#copy-file");
$("#from-file").addEventListener("click", () => copyFile.click());
copyFile.addEventListener("change", async () => {
  const f = copyFile.files?.[0];
  copyFile.value = "";
  if (!f) return;
  try {
    const c = JSON.parse(await f.text());
    const ok = c.mishmesh === 1 && typeof c.name === "string" && [c.radio?.freq, c.radio?.bw, c.radio?.sf, c.radio?.cr, c.txPower, c.lat, c.lon].every(Number.isFinite)
      && Array.isArray(c.channels) && c.channels.every((h: Channel) => Number.isInteger(h.index) && h.index >= 0 && typeof h.name === "string" && /^[0-9a-f]{32}$/.test(h.key));
    if (!ok) throw 0;
    field("name").value = clip(c.name, 31);
    field("tx").value = String(c.txPower);
    field("lat").value = c.lat || c.lon ? String(c.lat) : ""; field("lon").value = c.lat || c.lon ? String(c.lon) : "";
    field("share").checked = !!c.share;
    if (Number.isInteger(c.telemetry)) ["askbase", "askloc", "askenv"].forEach((n, i) => { field(n).value = String(Math.min(2, (c.telemetry >> (i * 2)) & 3)); });
    putRadio(c.radio);
    channels = c.channels.filter((h: Channel) => h.index < info.maxChannels).map(({ index, name, key }: Channel) => ({ index, name, key }));
    if (settings && c.settings && typeof c.settings === "object") Object.assign(want, fromCopy(settings, c.settings));
    if (settings && Array.isArray(c.replies)) replies = c.replies.filter((r: unknown) => typeof r === "string").slice(0, 10).map((r: string) => clip(r, 64));
    groups();
    paint();
    tell("Loaded. Have a look, then save it to the radio.");
  } catch { tell("That file is not a mishmesh copy.", true); }
});
