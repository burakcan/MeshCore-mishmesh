// Copies the latest mishmesh release into public/firmware/ and writes its manifest, so
// the flasher can fetch it from our own origin: GitHub's release downloads send no CORS
// headers. The deploy workflow runs this before the build.
//   node scripts/firmware.mjs [tag]
import { mkdirSync, rmSync, writeFileSync } from "node:fs";

const repo = process.env.GITHUB_REPOSITORY ?? "burakcan/MeshCore-mishmesh";
const out = new URL("../public/firmware/", import.meta.url);
const headers = { "User-Agent": "mishmesh-site", ...(process.env.GITHUB_TOKEN && { Authorization: `Bearer ${process.env.GITHUB_TOKEN}` }) };
const get = async (url) => {
  const r = await fetch(url, { headers });
  if (!r.ok) throw new Error(`${r.status} ${url}`);
  return r;
};

let release;
if (process.argv[2]) release = await (await get(`https://api.github.com/repos/${repo}/releases/tags/${process.argv[2]}`)).json();
else {
  const all = await (await get(`https://api.github.com/repos/${repo}/releases?per_page=50`)).json();
  release = all.find((r) => !r.draft && !r.prerelease && r.tag_name.startsWith("mishmesh-v"));
}
if (!release) throw new Error("no mishmesh release found");

rmSync(out, { recursive: true, force: true });
mkdirSync(out, { recursive: true });

// <board>_companion_radio_<ble|usb>_mishmesh_mm-<v>_mc-<v>-<hash>[-merged].<ext>
// The ESP32 app on its own (.bin without -merged) is left out: the flasher cuts it from the merged one.
const NAME = /^(.+)_companion_radio_(ble|usb)_mishmesh_mm-(v[\d.]+)_mc-(v[\d.]+)-\w+?(?:-(merged)\.bin|\.(zip|uf2))$/;
const manifest = { version: release.tag_name.replace("mishmesh-", ""), base: "", date: release.published_at.slice(0, 10), boards: {} };
for (const a of release.assets) {
  const m = NAME.exec(a.name);
  if (!m) continue;
  const [, board, link, , base, merged, ext] = m;
  manifest.base = base;
  ((manifest.boards[board] ??= {})[link] ??= {})[merged ?? ext] = a.name;
  writeFileSync(new URL(a.name, out), Buffer.from(await (await get(a.browser_download_url)).arrayBuffer()));
}
if (!Object.keys(manifest.boards).length) throw new Error(`nothing flashable in ${release.tag_name}`);
writeFileSync(new URL("manifest.json", out), JSON.stringify(manifest, null, 2));
console.log(`${manifest.version}: ${Object.keys(manifest.boards).join(", ")}`);
