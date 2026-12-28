# Changelog

Notable changes to the mishmesh on-device UI. Versions are the mishmesh (mm)
version; each firmware also reports the meshcore (mc) base it was built on.

The release workflow reads the section matching the tag (`mishmesh-v<version>`)
into the GitHub Release notes, so keep the newest version at the top and start
its heading with `## v<version>`.

## v2.0.0

**Touchscreen support, and now built on meshcore v1.19.0** (was v1.18.0)

<p>
  <img src="https://raw.githubusercontent.com/burakcan/MeshCore-mishmesh/mishmesh-v2.0.0/mishmesh/site/public/shots/touch-home.png" width="320" alt="Touch home screen">
  <img src="https://raw.githubusercontent.com/burakcan/MeshCore-mishmesh/mishmesh-v2.0.0/mishmesh/site/public/shots/touch-messages.png" width="320" alt="Touch messages list">
</p>

New: the Wio Tracker L2, with a full color touch UI

- Everything the button UI does, made for fingers: messages, contacts, channels, room servers, repeater management, clock, airtime, 2048, settings and first-boot setup.
- Swipe down for quick settings, swipe up for all apps. The apps docked on the home screen can be changed.
- On-screen keyboards for every supported language, and color emoji.
- Landscape and portrait, light and dark mode.
- Four wallpapers, or your own picture on an SD card, sent from a phone or computer on the same Wi-Fi.
- Lock screen with slide to unlock.
- Wi-Fi, which also sets the clock.
- Sounds through the built-in speaker, with their own volume.

New: external keyboards on the button radios

- Bluetooth keyboards on the Wio Tracker L1 and L1 e-ink, next to the phone connection. Pair one in Settings, Keyboard. US English layout. Thanks to Alex Evans (@evranch).
- Phone-style keypads on a TCA8418 I2C board, on every button radio. Thanks to Tomas Kuchta.

New: a [website](https://burakcan.github.io/MeshCore-mishmesh/) for your radio

- Try both UIs in the browser.
- Flash a radio over USB with nothing to install, from Chrome, Edge or Opera on a computer. Updating mishmesh keeps your contacts, messages and keys.
- Configure it over USB or Bluetooth: settings, channels, quick replies and wallpaper.
- Save a radio's settings to a file, and load them into another one.

For every radio

- A new mishmesh logo at start-up, in first-boot setup and in About.
- Mark every chat as read at once, from the Messages settings.
- Dates can be shown as YYYY-MM-DD. Thanks to @sajb.
- Fix: the timer and alarm editors drew "Select to save" over the digits. Thanks to @faroit.
- Fix: 2048 was garbled on the GAT562 30S.
- Fix: long channel messages lost their ending. The keyboard now stops at what fits next to your name.
- Fix: radios with a clock chip no longer lose the right time at start-up.
- meshcore v1.19.0 brings its own fixes, see the [release notes](https://blog.meshcore.io/2026/12/03/release-1-19-0).

## v1.7.0

**Now built on meshcore v1.18.0** (was v1.17.1)

- GAT562 30S Mesh Kit: Transmit power now shows the real output behind the amplifier, and the chip setting stops at 15, where the output already reaches 30 dBm (#37).
- Fix: the GAT562 30S could sit at the boot screen for minutes when many direct messages were never acknowledged (#38).
- Fix: on boards without the extra flash chip (GAT562 30S), message history could fill the storage and contacts could be lost. History now leaves room for them.
- Fix: the quick replies picker looked frozen when no quick replies were saved.

## v1.6.1

- Fix: GPS is no longer missing on the GAT562 30S Mesh Kit (#36).

## v1.6.0

- GAT562 30S Mesh Kit support (128x64 OLED, joystick, buzzer). Thanks to @anieto.
- Hex keypad for private channel keys: only 0-9 and A-F, on a 4x5 grid (#34).
- Curly quotes, dashes, the ellipsis and bullets sent from phones now render instead of showing as blocks (#32).
- Russian keyboard: Ё moved to the end of the ДЕЖЗ key, so three taps give Ж as the label suggests (#21).
- Fix: message signing from the phone (MeshMapper, web portal) failing with ERR 4 after the radio had been up a while (#28). Thanks to @jram0421.
- Fix: typing at a field's length limit could push the cursor past the end of the text.

## v1.5.0

- E-ink support - the Wio Tracker L1 E-Ink is now a build target.
- Portrait orientation and a Large interface size on the e-ink panel.
- New Display settings group; screen sleep and brightness moved there from Home.
- A single Back at the home screen sleeps the display; three in quick succession still lock it.
- Sleep screen on e-ink: leave a clock or the logo on the panel while it sleeps.
- Return to home when the screen has been asleep a while, configurable.
- Fix: onboarding not triggering on a new device.

## v1.4.1

- Fix: messages could go missing from a chat in some cases.
- Affected devices repair themselves on the next boot after update.

## v1.4.0

- Cyrillic rendering and keyboard support for Ukrainian, Russian, Belarussian, Bulgarian, Serbian and Macedonian languages. Thanks to @nxstd for the base of this work.
- Option to open chats from the oldest unread message

## v1.3.0

**Now built on meshcore v1.17.1** (was v1.16.0)

- Active repeater/sensor discovery, from the Discover tab in Contacts.
- Repeat alert: a chat's notification tone replays while a message is unread.
- System Info now shows the MCU temperature, on boards that report it.
- Fix: contact rows could show the wrong node, or drop the last few contacts.
- Fix: a bug causing failed retries to never drop and retry indefinitely

## v1.2.0

- Pomodoro timer added to the Clock app.
- "Wake screen on message" configuration (global + per-chat override).
- Battery settings panel with battery display style (gauge, percentage, voltage) and ADC calibration.
- Screen brightness control (thanks @Bjorkan).

## v1.1.0

- Configurable path hash size, in Experimental settings.
- System Info now shows the node's public key.
- Piezo buzzer tone tuning.
- Release firmware filenames now encode both versions:
  `<env>_mm-<mm>_mc-<mc>-<hash>`.
- Fix: empty preference file no longer causes a load error.
- Fix: multibyte path hashes are now stored and displayed correctly.

## v1.0.0

- Initial release
