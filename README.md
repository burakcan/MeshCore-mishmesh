<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="mishmesh/docs/img/logo-dark.svg">
    <img src="mishmesh/docs/img/logo.svg" alt="mishmesh" width="420">
  </picture>
</p>

<p align="center"><b>MeshCore firmware with a screen of its own.</b></p>

<p align="center">
  <a href="https://burakcan.github.io/MeshCore-mishmesh/">Try it in your browser</a> &nbsp;|&nbsp;
  <a href="https://burakcan.github.io/MeshCore-mishmesh/flash.html">Flash a radio</a> &nbsp;|&nbsp;
  <a href="https://burakcan.github.io/MeshCore-mishmesh/configure.html">Configure it</a> &nbsp;|&nbsp;
  <a href="https://burakcan.github.io/MeshCore-mishmesh/manual.html">Manual</a>
</p>

<p align="center">
  <a href='https://ko-fi.com/W3V222VPDT' target='_blank'><img height='36' style='border:0px;height:36px;' src='https://storage.ko-fi.com/cdn/kofi6.png?v=6' border='0' alt='Buy Me a Coffee at ko-fi.com' /></a>
</p>

This is a fork of [MeshCore](https://github.com/meshcore-dev/MeshCore) that adds
**mishmesh**, a standalone user interface. MeshCore's companion
firmware normally leans on a paired phone for most things; mishmesh
puts messaging, contacts, and configuration on the device, so the radio is
useful on its own and the phone is optional. It can currently do almost everything
without a phone.

It targets the Seeed Wio Tracker L1 / L1 Pro (128x64 OLED), the Wio Tracker
L1 E-Ink (2.13", 250x122), which also gets portrait orientation, a larger
interface size, and a face left on the glass while the panel sleeps, and the
GAT562 30S Mesh Kit (128x64 OLED, with the joystick and buzzer populated).
In theory we can support more devices with enough buttons.

The Seeed Wio Tracker L2 has a 320x240 color touchscreen and gets its own touch UI
with the same features.

The underlying MeshCore firmware is mostly unchanged; see [About MeshCore](#about-meshcore)
below.

### Screens

On the touchscreen:

<table>
  <tr>
    <td align="center"><img src="mishmesh/site/public/shots/touch-home.png" width="240"><br><sub>Home</sub></td>
    <td align="center"><img src="mishmesh/site/public/shots/touch-quick.png" width="240"><br><sub>Quick settings</sub></td>
    <td align="center"><img src="mishmesh/site/public/shots/touch-messages.png" width="240"><br><sub>Messages</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="mishmesh/site/public/shots/touch-chat.png" width="240"><br><sub>Conversation</sub></td>
    <td align="center"><img src="mishmesh/site/public/shots/touch-contacts.png" width="240"><br><sub>Contacts</sub></td>
    <td align="center"><img src="mishmesh/site/public/shots/touch-airtime.png" width="240"><br><sub>Airtime</sub></td>
  </tr>
</table>

With buttons:

<table>
  <tr>
    <td align="center"><img src="mishmesh/docs/img/home.png" width="240"><br><sub>Home</sub></td>
    <td align="center"><img src="mishmesh/docs/img/appmenu.png" width="240"><br><sub>App menu</sub></td>
    <td align="center"><img src="mishmesh/docs/img/contacts.png" width="240"><br><sub>Contacts</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="mishmesh/docs/img/contact_detail.png" width="240"><br><sub>Contact detail</sub></td>
    <td align="center"><img src="mishmesh/docs/img/chat.png" width="240"><br><sub>Conversation</sub></td>
    <td align="center"><img src="mishmesh/docs/img/quickreplies.png" width="240"><br><sub>Quick replies</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="mishmesh/docs/img/keypad.png" width="240"><br><sub>Keypad</sub></td>
    <td align="center"><img src="mishmesh/docs/img/repeater.png" width="240"><br><sub>Repeater status</sub></td>
    <td align="center"><img src="mishmesh/docs/img/settings.png" width="240"><br><sub>Settings</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="mishmesh/docs/img/clock_stopwatch.png" width="240"><br><sub>Stopwatch</sub></td>
    <td align="center"><img src="mishmesh/docs/img/clock_timer.png" width="240"><br><sub>Timer</sub></td>
    <td align="center"><img src="mishmesh/docs/img/clock_alarm.png" width="240"><br><sub>Alarm</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="mishmesh/docs/img/clock_world.png" width="240"><br><sub>World clock</sub></td>
    <td></td>
    <td></td>
  </tr>
</table>

### mishmesh features

- **Messaging** - direct messages, channels, and room servers, with delivery
  status, auto-retry, and path reset when a route goes stale.
- **Text entry** - Nokia-style multi-tap keypad with symbols and emoji, in 18
  keyboard layouts. Latin (English, German, French, Spanish, Italian,
  Portuguese, Swedish, Norwegian, Turkish, Polish, Czech, Hungarian) and
  Cyrillic (Russian, Ukrainian, Belarusian, Bulgarian, Serbian, Macedonian).
  Channel keys get a hex-only pad. The touchscreen has a full keyboard for each layout.
- **Contacts** - favourites and per-kind tabs (people, repeaters, rooms),
  rename, ping, telemetry requests, and path management.
- **Repeater management** - log in to a repeater and configure it from the
  device: settings, access list, neighbours, region.
- **Clock** - stopwatch, timer, alarm, and a world clock with DST-aware
  timezones.
- **Airtime** - live duty-cycle and airtime usage against the TX budget.
- **Adverts and sharing** - send adverts and share contacts/channels as QR.
- **Settings on-device** - radio config (frequency, bandwidth, spreading
  factor, TX power), screen sleep, sound, and timezone.
- **First-boot onboarding** - a short wizard for name, region, and time.
- **On the touchscreen** - wallpapers or your own picture from an SD card, a lock
  screen, light and dark mode, portrait and landscape, and Wi-Fi.

### Install

The easiest way is the [web flasher](https://burakcan.github.io/MeshCore-mishmesh/flash.html),
in Chrome, Edge or Opera on a computer. It works for every board, and it is the way to
install on the Wio Tracker L2, which has no USB drive to drop a file on.

To do it by hand on the other boards, grab the latest `.uf2` for your board from [Releases](../../releases) -
`WioTrackerL1_companion_radio_*_mishmesh_mm-*.uf2` for the OLED board,
`WioTrackerL1Eink_companion_radio_*_mishmesh_mm-*.uf2` for the e-ink one,
`GAT562_30S_Mesh_Kit_companion_radio_*_mishmesh_mm-*.uf2` for the GAT562 - then:

1. Plug the board into USB.
2. Double-tap reset. It mounts as a USB drive.
3. Drop the `.uf2` onto it. It reboots into mishmesh.

The `ble` build pairs with the phone/web app over Bluetooth; the `usb` build
talks over USB serial. Either way the device is fully usable on its own.

Or [build it yourself](#building-from-source).

### Building from source

A PlatformIO project. With the repo cloned:

```sh
export FIRMWARE_VERSION=mishmesh-dev
pio run -e WioTrackerL1_companion_radio_usb_mishmesh -t upload   # or _ble_mishmesh
```

On the e-ink board swap `WioTrackerL1_` for `WioTrackerL1Eink_` in the env name,
on the GAT562 for `GAT562_30S_Mesh_Kit_`, on the L2 for `Wio_Tracker_L2_`.

Package the `.uf2` / `.zip` (`.bin` for the L2) like a release does (lands in `out/`):

```sh
export FIRMWARE_VERSION=mishmesh-dev
sh build.sh build-firmware WioTrackerL1_companion_radio_usb_mishmesh
```

For custom e-ink sleep-image setup and conversion instructions, see
[`docs/custom_sleep_image.md`](./docs/custom_sleep_image.md).

### Emoji

Emoji use the [EmojiMania](https://idanro.itch.io/emojimania) glyph set - a
purchased license that doesn't allow redistributing the art, so the glyphs live
outside this repository. Official release builds compile them in. Building from
source, or any fork, is fully supported and looks identical, except emoji render
as a placeholder block instead of the glyph.

If you own EmojiMania, you can build with emoji yourself: drop your sheet in and
run the generator per
[`mishmesh/text/emoji-tools/README.md`](./mishmesh/text/emoji-tools/README.md).

The touch UI (Wio Tracker L2) uses color [Twemoji](https://github.com/jdecked/twemoji)
instead, (c) Twitter, Inc and other contributors, licensed
[CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/). They are committed and
built into every touch UI build; `mishmesh/touch/emoji/build_emoji.py` regenerates them.

### How mishmesh fits

The framework lives under [`mishmesh/`](./mishmesh); a thin adapter in
[`examples/companion_radio/ui-mishmesh/`](./examples/companion_radio/ui-mishmesh)
bridges it to the companion app without touching `main.cpp`. Screens are `Applet`
subclasses on a fixed stack managed by `AppletHost`; all drawing goes through
`Canvas`. The touch UI in [`mishmesh/touch/`](./mishmesh/touch) is built on
[LVGL](https://lvgl.io) and shares its logic with the button UI. On the button UI,
text and icons are bitmap fonts rendered with mcufont (Nokia Cellphone
FC, Tom Thumb, hand-edited Cyrillic, Pixelarticons); the logo wordmark is set in the
LastPriestess pixel
font by Christina Antoinette Neofotistou.

Font sources and reproducible generators live in
[`mishmesh/text/fonts`](./mishmesh/text/fonts). Run `build_cyrillic.py` to rebuild
the Cyrillic ranges and `preview_fonts.py` to render review sheets. Open
`font_editor.html` directly from disk to edit `Body.c`, `Subtitle.c`, or
`Caption.c`; the single-file editor does not require a web server.

### Thanks

To [@njbuch](https://github.com/njbuch) for the ideas in
[mishmesh-simulator](https://github.com/njbuch/mishmesh-simulator), which runs the
button UI in a desktop window on Linux and WSL. It is handy for trying a change
without a radio.

### AI disclosure

It's mixed. I use AI a lot at work. Side projects are a way for me to keep my
programming skills alive. This project contains a mix of manually written and AI
generated (but manually reviewed) code. I used it more heavily in brainstorming
ideas and discovering the original codebase. Don't use this if you're a purist.

---

## About MeshCore

mishmesh is a fork of **MeshCore**, a lightweight, portable C++ library for
multi-hop packet routing over LoRa and other packet radios. The mesh core, the
companion firmware, supported hardware and the flasher, the phone/web apps, and the
protocol documentation all come from that project. For anything about MeshCore
itself, see the upstream repository:

**https://github.com/meshcore-dev/MeshCore**

## License

MIT, the same as MeshCore.
