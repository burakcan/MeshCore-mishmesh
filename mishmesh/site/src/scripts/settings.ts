import type { Setting } from "./companion";

/** Where each on-device setting lives in the configurator. Keys are SettingsCommand.cpp's. */
export interface Item { key: string; label: string; help?: string }
export interface Group { id: string; title: string; items: Item[] }

const item = (key: string, label: string, help?: string): Item => ({ key, label, help });
export const GROUPS: Group[] = [
  { id: "screen", title: "Screen", items: [
    item("dark", "Dark mode"),
    item("size", "Interface size"),
    item("turn", "Orientation"),
    item("controls", "Joystick direction", "Only if the arrows point the wrong way after you turn the screen."),
    item("bright", "Brightness"), item("light", "Brightness"),
    item("sleep", "Turn off after"),
    item("wakehome", "Wake up at home after", "Asleep for longer than this, it opens on the home screen instead of where you were."),
    item("lock", "Lock when it sleeps", "Slide to unlock."),
    item("face", "While asleep, show"), item("faceturn", "Which way up"),
  ] },
  { id: "wallpaper", title: "Wallpaper", items: [item("wall", "Wallpaper")] },
  { id: "home", title: "Home screen", items: [
    item("left", "Left shortcut"), item("right", "Right shortcut"),
    item("home1", "First in the dock"), item("home2", "Second in the dock"), item("home3", "Third in the dock"),
    item("batt", "Show the battery as"),
  ] },
  { id: "sound", title: "Sound", items: [
    item("vol", "Volume"), item("volume", "Volume"),
    item("tonedm", "Direct messages"), item("tonech", "Channel messages"),
    item("alarm", "Alarm sound"), item("alarmvol", "Alarm volume"),
    item("timer", "Timer sound"), item("timervol", "Timer volume"),
  ] },
  { id: "messages", title: "Messages", items: [
    item("wakemsg", "Wake the screen for a message"),
    item("unread", "Open chats at the first unread message"),
    item("nag", "Remind me about unread messages every"), item("nagstop", "Stop reminding after"),
    item("retry", "Send again when nothing comes back", "Direct messages only."),
    item("resetpath", "Then try finding a new route"),
    item("acks", "Confirmations to send", "Two make it likelier that the sender hears you got it, for a little more airtime."),
  ] },
  { id: "contacts", title: "Contacts", items: [
    item("addall", "Add everyone it hears"),
    item("addusers", "Add people"), item("addreps", "Add repeaters"), item("addrooms", "Add rooms"), item("addsens", "Add sensors"),
    item("hops", "Only from within"),
    item("overwrite", "When full, replace the oldest"),
    item("full", "Tell me when the list is full"),
  ] },
  { id: "time", title: "Time", items: [
    item("tz", "Time zone"), item("tzoff", "Offset from UTC"),
    item("h12", "12-hour clock"), item("date", "Date looks like"),
    item("autotime", "Set the clock automatically", "From GPS, Wi-Fi or the phone app, whichever it has."),
  ] },
  { id: "links", title: "Connections", items: [
    item("ble", "Bluetooth"), item("gps", "GPS"), item("wifi", "Wi-Fi"),
  ] },
  { id: "advanced", title: "Advanced", items: [
    item("repeat", "Repeat messages for others", "Off-grid mode. The radio moves to this frequency, so everyone who should hear it has to be there too."),
    item("hash", "Path hash size", "1 byte is safest. 2 and 3 need repeaters on firmware 1.14 or newer."),
    item("battcal", "Battery calibration", "Raise it if the radio reads lower than a meter does."),
  ] },
];
/** Set through the companion protocol, which every MeshCore radio understands. */
const ELSEWHERE = ["shareloc"];

/** The groups this radio has something in. A key we have no words for still gets a row. */
export function layout(settings: Setting[]) {
  const have = new Map(settings.map((s) => [s.key, s]));
  const known = new Set([...ELSEWHERE, ...GROUPS.flatMap((g) => g.items.map((i) => i.key))]);
  return GROUPS.map((g) => {
    const items = g.items.filter((i) => have.has(i.key));
    if (g.id === "advanced") items.push(...settings.filter((s) => !known.has(s.key)).map((s) => item(s.key, s.key)));
    return { ...g, items };
  }).filter((g) => g.items.length);
}

/** Rows that mean nothing given what the others say. */
export function idle(key: string, v: Record<string, number>) {
  if (/^add(users|reps|rooms|sens)$/.test(key)) return v.addall === 1;
  if (key === "full") return v.overwrite === 1;
  if (key === "nagstop") return v.nag === 0;
  if (key === "resetpath") return v.retry === 0;
  if (key === "tzoff") return v.tz !== 0;
  if (key === "faceturn") return v.face === 0;
  return false;
}

const offset = (m: number) => `UTC${m < 0 ? "-" : "+"}${Math.trunc(Math.abs(m) / 60)}:${String(Math.abs(m) % 60).padStart(2, "0")}`;
/** A number that reads better as a list: pairs of value and name. */
export function steps(s: Setting): [number, string][] | null {
  if (s.key === "acks") return [[1, "One"], [2, "Two"]];
  if (s.key === "hops") return Array.from({ length: s.max + 1 }, (_, i) => [i, i === 0 ? "Any distance" : i === 1 ? "Heard directly" : `${i - 1} hop${i > 2 ? "s" : ""}`]);
  if (s.key === "tzoff") {
    const all: [number, string][] = [];
    for (let m = s.min; m <= s.max; m += 15) all.push([m, offset(m)]);
    return all;
  }
  return null;
}
export const reads = (s: Setting, v: number) => (s.key === "light" ? `${Math.round((v / s.max) * 100)}%` : `${v}%`);

/** What to send, in an order the radio can follow. A setting another one makes pointless stays put. */
export function edits(settings: Setting[], want: Record<string, number>) {
  const out = settings.filter((s) => !ELSEWHERE.includes(s.key) && want[s.key] !== s.value && !idle(s.key, want));
  // Switching Bluetooth off may cut us off, so everything else goes first.
  return out.sort((a, b) => +(a.key === "ble") - +(b.key === "ble"));
}

/** Not worth copying to another radio: one is about this battery, the others could cut it off. */
const OWN = ["battcal", "ble", "wifi", "shareloc"];
export function toCopy(settings: Setting[], want: Record<string, number>) {
  const out: Record<string, number | string> = {};
  for (const s of settings) if (!OWN.includes(s.key) && !(s.key === "tzoff" && want.tz)) out[s.key] = s.kind === "c" ? s.names[want[s.key]] : want[s.key];
  return out;
}
export function fromCopy(settings: Setting[], copy: Record<string, unknown>) {
  const out: Record<string, number> = {};
  for (const s of settings) {
    if (OWN.includes(s.key) || !(s.key in copy)) continue;
    const v = s.kind === "c" ? s.names.indexOf(String(copy[s.key])) : Number(copy[s.key]);
    if (Number.isInteger(v) && v >= s.min && v <= s.max) out[s.key] = v;
  }
  return out;
}
