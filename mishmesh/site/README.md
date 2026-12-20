# mishmesh site

The mishmesh website: both UIs running live, an online flasher and configurator, and the
manual. Built with [Astro](https://astro.build).

## Develop

    npm install
    npm run firmware   # fetch the latest release for the flasher (public/firmware/, not committed)
    npm run dev        # http://localhost:4321/MeshCore-mishmesh/
    npm run build      # static output -> dist/
    npm run check      # type check
    npm test           # flasher and companion protocol (Node 22.6 or newer)

## Structure

    src/pages/index.astro       front page
    src/pages/flash.astro       flash and configure
    src/pages/manual.astro      manual
    src/site.ts                 board list, repo URL
    src/scripts/sim.ts          runs one live radio
    src/scripts/village.ts      carries messages between the radios on the front page
    src/scripts/typing.ts       types a word on both keyboards
    src/scripts/nordic-dfu.ts   nRF52 serial DFU, the same bytes adafruit-nrfutil sends
    src/scripts/ports.ts        flashing over Web Serial (nRF52 and ESP32-S3)
    src/scripts/companion.ts    MeshCore companion protocol over USB, Bluetooth or a simulated radio
    src/scripts/flasher.ts      the flash half of the flash page
    src/scripts/configure.ts    the configure half
    src/scripts/settings.ts     names and groups for every on-device setting
    src/scripts/picture.ts      turns a picture into the two wallpaper files
    scripts/firmware.mjs        copies a GitHub release into public/firmware/
    sim/                        source of the live radios

## The live radios

`public/sim/` holds the firmware's own UI code compiled to WebAssembly: `button` is the
mono UI, `touch` the LVGL one. Only the services behind them are made up
(`sim/SimServices.h`). The output is committed, so the deploy needs no emscripten. After
changing either UI, rebuild it and the stills taken from it:

    sh mishmesh/site/sim/build.sh    # from the repo root, needs emcc
    node mishmesh/site/sim/shots.mjs

LVGL comes from PlatformIO's libdeps, so build a Wio Tracker L2 mishmesh env once first,
or point `LVGL_DIR` at a checkout. Never compile `mishmesh/text/emoji-local/` in: those
glyphs are licensed and must not be published.

## The configurator

Name, radio, channels and position use the stock companion protocol. Everything else goes
through text commands starting with `mm `, carried by `CMD_RUN_CLI_COMMAND` and answered by
`mishmesh/core/SettingsCommand.cpp`. The radio lists what it has, so the page never offers
a setting the board lacks. A new setting needs a row there and a label in `settings.ts`;
without the label it still shows up, under Advanced, by its key.

The pretend radios on the page are the simulators, answering the same commands with the
same code.

## Deploy

`.github/workflows/deploy-mishmesh-site.yml` publishes to GitHub Pages on a push that
touches the site and after every firmware release. The base path is the repo name; set
`SITE_BASE=/` to build for a domain root.

A board shows up in the flasher once the release has files for it. ESP32 boards need the
plain `.bin`.
