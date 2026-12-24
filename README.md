# ZMK Keyboard for Cornix

ZMK board definitions and shields for the Cornix split ergonomic keyboard.

[Documentation: English / 简体中文](http://gh.bhee.online/zmk-keyboard-cornix/) ·
[简体中文 README](./README_zh.md) ·
[日本語 README (AI-generated)](./README_jp.md)

**Current board release:** [`v3.0.0`](https://github.com/hitsmaxft/zmk-keyboard-cornix/releases/tag/v3.0.0)

**ZMK baseline:** `main` with Zephyr 4.1

![Cornix with dongle](images/cornix_with_dongle.png)

## What is included

- `cornix_left//zmk` — left half for a standard split build
- `cornix_right//zmk` — right peripheral half
- `cornix_ph_left//zmk` — left peripheral half for a dongle build
- `cornix_dongle_adapter` — central dongle matrix and Bluetooth role
- `cornix_dongle_eyelash` — optional display hardware overlay
- `cornix_indicator` — production-ready RGB battery and connection indicators
- `cornix_screen` + `cornix_panel_*` — a small wireless status screen that shows where the keyboard is connected
  (see [Status screen](#status-screen))

Cornix uses a compact 3×6 column-staggered layout with three thumb keys per
half. The hardware supports USB-C, Bluetooth, Kailh Choc V2 hot-swap sockets,
and 10°, 18°, or 25° tenting.

## Zephyr 4.1 requirements

Always use qualified ZMK board names such as `nice_nano//zmk`. The unqualified
`nice_nano` target may select `CONFIG_SETTINGS_NONE=y`, discard the Bluetooth
identity after reboot, and break existing split bonds.

For every nice!nano dongle or reset build, verify the final `.config` contains:

```text
CONFIG_NVS=y
CONFIG_SETTINGS_NVS=y
```

It must not contain `CONFIG_SETTINGS_NONE=y`.

## Build targets

Standard split:

```yaml
include:
  - board: cornix_left//zmk
    artifact-name: cornix_left

  - board: cornix_right//zmk
    artifact-name: cornix_right

  - board: cornix_right//zmk
    shield: settings_reset
    artifact-name: cornix_reset
```

Dongle integration:

```yaml
include:
  - board: nice_nano//zmk
    shield: cornix_dongle_adapter cornix_dongle_eyelash dongle_display
    snippet: studio-rpc-usb-uart
    artifact-name: cornix_dongle

  - board: cornix_ph_left//zmk
    artifact-name: cornix_left_for_dongle

  - board: cornix_right//zmk
    artifact-name: cornix_right

  - board: nice_nano//zmk
    shield: settings_reset
    artifact-name: dongle_reset
```

Use `cornix_dongle_eyelash` only when the dongle board does not already expose
`zephyr,display`. The `dongle_display` module supplies the display widgets.

## RGB indicators

Version 3.0.0 makes the optional `cornix_indicator` shield production-ready.
It uses `zmk-rgbled-widget` to show battery and split-connection state.

The shield sets `CONFIG_RGBLED_WIDGET_EXT_POWER_TIMEOUT_MS=1000`. When no
animation or static indicator remains active, the WS2812 power rail is turned
off after 1000 ms to reduce idle consumption. LEDs that remain illuminated
still consume power. RGB is opt-in and is not enabled in the default v3.0.0
release artifacts.

## Status screen

A separate XIAO nRF52840 with a small SPI display shows which host the keyboard sends to (name, OS, US/JIS), the layer
and both batteries, and a list of hosts while the knob is picking one. It listens to the keyboard's Prospector-style
advertisement (`prospector-zmk-module`, pinned in `config/west.yml`; the extra bytes the keyboard adds are in
`include/cornix/screen_link.h`). It is built in four parts so that a different panel changes one place:

| Part | Where | Knows about |
| --- | --- | --- |
| Panel (resolution, controller, init values, rotation, backlight polarity) | `boards/shields/cornix_panel_*` | the panel only |
| Wiring (signal to pin) | `boards/shields/cornix_screen/cornix_screen.overlay`, SoC pins in `.../boards/<board>.overlay` | the XIAO header |
| Picture | `boards/shields/cornix_screen/src/screen_view.c` | `lvgl.h` and `screen_state.h`; every size comes from the display's resolution |
| Receiving | `boards/shields/cornix_screen/src/screen_link.c` | ZMK and the scanner |

Names of the hosts and layers are in `config/cornix_screen.overlay` (edit this file when a host is renamed).

```yaml
  - board: xiao_ble//zmk
    shield: cornix_screen cornix_panel_st7789v_240x320
    artifact-name: cornix_screen
```

### Changing the panel

1. Copy `boards/shields/cornix_panel_st7789v_240x320/` to `cornix_panel_<controller>_<w>x<h>/` and rename the files and
   the `SHIELD_...` symbol inside (`Kconfig.shield`, `Kconfig.defconfig`, the overlay).
   `cornix_panel_st7796s_320x480/` is a second, ready-made example (provisional, never run on hardware).
2. In the overlay, rewrite the display node: `compatible` (a controller Zephyr has a driver for), `width`/`height`,
   init values, rotation (`mdac`/`madctl`), colour inversion, SPI speed, and the backlight polarity
   (`PWM_POLARITY_NORMAL`/`INVERTED`). In `Kconfig.defconfig` set the pixel format and `LV_Z_VDB_SIZE` (percent of the
   display kept as draw buffer; mind the 256 KB of RAM).
3. Build with the new name: `shield: cornix_screen cornix_panel_<...>` (in `build.yaml` or `-DSHIELD=`). Nothing in
   `cornix_screen/` or `src/` changes.
4. Check the picture at the new size on the host first: add the resolution to `sizes[]` in `tests/screen/main.c` and run
   `tests/screen/run.sh` (pictures in `tests/screen/out/`, not in git).
5. A different microcontroller: change the wiring in `cornix_screen.overlay` and add `boards/<board>.overlay` next to
   `xiao_ble_nrf52840_zmk.overlay` (it provides the labels `cornix_spi` and `cornix_pwm`).

Checks: `scripts/check-screen-map.sh` (names against `cornix.keymap`, glyphs against the fonts),
`scripts/gen-screen-fonts.sh` (rebuilds the Noto Sans CJK JP subset, SIL OFL, after a name gets a new character) and
`tests/screen/run.sh` (draws the picture on the host at five resolutions and fails when text overflows or parts
overlap). The first and the last run in the tests workflow.

## Flashing and recovery

1. Flash the matching settings-reset UF2 to every role whose bonds must be
   cleared.
2. Flash the left, right, and optional dongle UF2 files to their matching
   devices.
3. Reset both halves together and then reconnect the host.

Cornix has used the no-SoftDevice flash layout since v2.3. For older firmware,
stock RMK interoperability, or a board that no longer enters UF2 mode, follow
the [bootloader recovery guide](./bootloader/README.md). Do not mix firmware
roles or flash layouts without resetting the affected devices.

## Documentation and support

- [English installation guide](http://gh.bhee.online/zmk-keyboard-cornix/en/)
- [中文安装指南](http://gh.bhee.online/zmk-keyboard-cornix/zh/)
- [ZMK documentation](https://zmk.dev/docs/)
- [Issue tracker](https://github.com/hitsmaxft/zmk-keyboard-cornix/issues)
- [RMK firmware project](https://rmk.rs/)
