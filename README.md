# wled-h601f-sm18635e

A [WLED](https://github.com/wled/WLED) usermod for the **Govee H601F** ceiling
light. It replaces the stock firmware with WLED and drives both parts of the
lamp:

- **Outer ring:** 42 × WS2812 pixels, a normal WLED LED output.
- **Main light:** RGB + warm white + cool white, run by two **SM18635E**
  constant-current driver chips. WLED has no output type for this chip, so this
  usermod drives it.

Requires **WLED v16.0.x** on the lamp's ESP32-C3. Newer WLED versions
(the `main` branch) changed the APIs this usermod uses and are not supported yet.

> Drafted with an AI coding assistant. Tested on real H601F hardware: see
> [Status](#status) for what has and hasn't been verified.

### Hardware

| GPIO     | Function                                  | Handled by                      |
| -------- | ----------------------------------------- | ------------------------------- |
| 10       | Outer ring, 42 × WS2812, GRB              | WLED LED output (build default) |
| 1        | Data to U3 → U4 (SM18635E), no clock      | This usermod                    |
| 5        | LED power rail enable, active high        | WLED relay pin (build default)  |
| 20 / 21  | UART0 RX / TX                             | Serial console and flashing     |
| `A0` pad | Hold to GND at power-up for download mode | Flashing                        |

- **U3** (first in the chain) drives the RGB LEDs. Its W and Y outputs both
  drive the warm white LEDs.
  <img src="images/IMG_7260.jpg" alt="U3 SM18635E" width="800" />
- **U4** drives the cool white LEDs on its W and Y outputs. Its R/G/B outputs
  are unused.
  <img src="images/IMG_7262.jpg" alt="U4 SM18635E" width="800" />
- **Paired outputs:** each chip's W and Y outputs appear to be wired in
  parallel, so the usermod always drives them together.

**SM18635E frame**, as read from the stock firmware and the datasheet:
- **Start element:** 8T high, then low.
- **Per chip (96 bits):** check code `0x96`, R, G, B, W, Y as 16-bit values,
  then `0x00` control data.
- **Register block (48 bits, once per frame):** `0xE1`, five 6-bit current
  gains, then control bits.

Each data bit is sent as 4 SPI bits at about 3 MHz: `1000` for 0 and `1110`
for 1. The data line must idle **low** for at least 200 µs between frames. The
chips start in standby and ignore the first frame after waking.

## How it works

The main light is a **1-LED virtual output** of type *DDP RGBW* with IP address
**0.0.0.0**. WLED treats an address starting with 0 as a dummy and sends no
network traffic for it, but it still renders effects, palettes, sync, presets
and segment colour into that pixel. The usermod reads that pixel about every
8 ms and sends it to the chips.

- **Colour and brightness:** colour × brightness is combined at 16-bit
  precision, so low levels stay smooth.
- **White:** split into warm and cool using the segment's colour temperature
  and WLED's *CCT blending* setting.
- **Idle line:** on ESP-IDF 4.4, which WLED v16 uses, the C3's SPI data line
  idles high by default. The usermod forces it low, or the chips never latch.
- **Power rail:** turning WLED off cuts the rail through the relay. The usermod
  sends the first frame twice when the light comes back, to wake the chips.

**First boot:** on a freshly flashed lamp, the usermod sets up the outputs once:

| Output     | Type               | Start | Length | Pin / IP | Segment |
| ---------- | ------------------ | ----- | ------ | -------- | ------- |
| Main light | DDP RGBW (network) | 0     | 1      | 0.0.0.0  | 0       |
| Ring       | WS281x, GRB        | 1     | 42     | GPIO10   | 1       |

It only does this if the lamp still has the single default output, so it never
overwrites a layout you made yourself. It's remembered as `provisioned` in the
usermod settings.

**Wall-switch flick:** the board has a circuit on GPIO18 that tells a short
power cut (off for about 3 s or less) from a long one (about 10 s or more). The
usermod reads it at boot:

- Short cut while the main light was on: only the ring lights, amber (`FF9900`).
- Short cut while the main light was off: only the main light lights, warm white.
- Long cut, or any other reset: the last state comes back.

The state is saved to `/h601f.json` about 5 s after it changes. The Info page
line `H601F power-up` shows the GPIO18 level, reset reason and what was done.
Turn it off with the `flick` setting.

## Build

You need:
- **Python 3** with PlatformIO: `pip install platformio`
- **Node.js 20 or newer:** `node --version`. Older versions fail with
  `Cannot find module 'node:fs'`.

```
git clone -b v16.0.1 --depth 1 https://github.com/wled/WLED.git
cd WLED
cp /path/to/wled-h601f-sm18635e/platformio_override.ini.sample platformio_override.ini
npm ci
pio run -e h601f
```

Edit `custom_usermods` in `platformio_override.ini` to point at this repo,
either the Git URL with a release tag or a `symlink://` path to a local copy.

## First flash (serial, once per lamp)

**Opening the lamp:** two fragile connections run to the controller board.
Take the lamp apart slowly and don't pull on either one:
- **Ribbon cable:** easy to crease, tear or pull out of its connector. If it
  comes loose, reseat it fully before powering the board.
  <img src="images/IMG_7101.jpg" alt="Ribbon cable" width="800" />
- **Antenna wire:** a thin wire that breaks easily. Without it, Wi-Fi range is
  poor or missing. Route it back where it was when you reassemble the lamp. If you break the wire, there are off the shelf antennas you may be able to use.
  <img src="images/IMG_7093.jpg" alt="Antenna wire" width="800" />

**Safety:**
- **Power:** run the board from a **28.5 V - 30 V bench supply** on the `+30V` / `GND`
  pads or using a barrel plug, which is what I used. ***Do NOT use the lamp's mains driver.*** Start with a current limit of about 250 mA.
  <img src="images/IMG_7248.jpg" alt="30V pads" width="800" />
- **Adapter wiring:** use a **3.3 V** USB-serial adapter. You can search 'USB to TTL CH340'. Connect only
  `TX`→`RX`, `RX`→`TX` and `GND`→`GND`. Leave its 3V3/5V pin unconnected.
  <img src="images/ESP8685.jpg" alt="ESP8685" width="800" />
  I found 'Test Clip Module Boards' to be worth buying when flashing multiple boards. The spring pins allowed me to easily connect to the USB adapter without soldering wires to the pads.
  <img src="images/IMG_7443.jpg" alt="Test Clip Module Boards" width="800" />

**Back up each lamp first.** Each unit holds its own keys and certificates, so
one backup can't restore another, and the backups shouldn't be shared or
committed to a public repo.

Hold `A0` to `GND` while powering on. Power cycle between each command, keeping `A0`
grounded.

```
esptool.py --chip esp32c3 -p PORT --baud 460800 --before no_reset --after no_reset read_flash 0 0x400000 lamp-NN.bin
esptool.py --chip esp32c3 -p PORT --baud 460800 --before no_reset --after no_reset erase_flash
pio run -e h601f -t upload --upload-port PORT
```

If 460800 baud is unreliable, use 115200 and set `upload_speed = 115200`.

**If the backup keeps failing:** a long read can stop partway with
`Corrupt data, expected 0x1000 bytes but received …`, even at 115200 baud.
This usually comes from a loose clip or wire. After a failed read the chip may
stop answering: power cycle it with `A0` still grounded before trying again.

If it keeps happening, read the flash in 256 KB chunks, retrying each one,
then join them. Short reads get through much more reliably. On macOS or Linux:

```bash
PORT=/dev/cu.usbserial-10   # your adapter
mkdir -p chunks
for i in $(seq 0 15); do
  off=$((i * 0x40000)); f=chunks/$(printf %02d $i).bin
  for try in 1 2 3 4; do
    esptool.py --chip esp32c3 -p $PORT --baud 115200 --before no_reset --after no_reset \
      read_flash $off 0x40000 $f && break
    echo "chunk $i failed, retrying"
  done
done
cat chunks/*.bin > lamp-NN.bin
```

Then check the joined file against the chip before you erase anything. The
chip computes the checksum itself, so this works even over a flaky
connection:

```bash
esptool.py --chip esp32c3 -p $PORT --before no_reset --after no_reset verify_flash 0 lamp-NN.bin
```

Only continue to `erase_flash` once it says `verify OK (digest matched)`.

Then remove `A0` and power cycle:
1. Join the `WLED-AP` network (password `wled1234`) and enter your Wi-Fi
   details.
2. Check **Info**. The `H601F main light` line should read
   `LED 0, running, frames …`, and **Total LEDs** should be 43.

Later updates go over Wi-Fi: **Config → Security & Updates → Manual OTA
Update** with `.pio/build/h601f/firmware.bin`.

**Restoring the stock firmware:** with `A0` grounded, run
`esptool.py --chip esp32c3 -p PORT --before no_reset write_flash 0 lamp-NN.bin`.

## Several lamps

1. Set up one lamp completely, including segments, presets and sync.
2. Download its `cfg.json` and `presets.json` from **Config → Security &
   Updates → Backup & restore**.
3. Restore both on each newly flashed lamp, then give each lamp its own name
   (**WiFi Setup → mDNS address**, **User Interface → Server description**).

Lamps that should sync need the same output and segment layout, because sync
matches segments by number.

**Room sync:** in **Config → Sync Interfaces**, use one sync group per room.
Tick *Segment options* if you want segment colours and effects synced too.

## Warm/cool white and Home Assistant

WLED's documentation says Home Assistant's WLED integration doesn't support
devices with a CCT output or White Balance correction enabled. So by default
the main light **does not report CCT**:

- **WLED app:** no CCT slider for the main light. The white slider mixes warm
  and cool at the segment's colour temperature. The default is an even mix.
- **Setting the colour temperature anyway:** WLED accepts `cct` for any
  segment, 0–255 or a value in Kelvin, for example
  `{"seg":[{"id":0,"cct":2700}]}`. Use this in presets such as *Warm*,
  *Neutral* and *Cool*. Presets and sync carry it to the other lamps.
- **`cctSlider` setting:** shows the slider in WLED and reports CCT to Home
  Assistant. Tested with Home Assistant in December 2026: the integration
  accepted 12 lamps with it on, offered colour temperature and RGBW for the
  main light, and both worked. Older Home Assistant versions may still reject
  the lamp.

## Usermod settings (Config → Usermods → H601F)

| Setting               | Default | Meaning                                                        |
| --------------------- | ------- | -------------------------------------------------------------- |
| enabled               | on      | Turns the usermod on or off                                    |
| pin                   | 1       | Data pin for the driver chips                                  |
| swapWhites            | off     | Swaps warm and cool, for a board wired differently             |
| cctSlider             | off     | Shows the CCT slider in WLED (see above)                       |
| gainR / gainG / gainB | 21      | Current gain, 0–63. The stock value is about 128 mA per output |
| gainW / gainY         | 32      | Current gain, 0–63. The stock value is about 189 mA per output |
| provisioned           | —       | Set automatically after the first-boot layout                  |
| flick                 | on      | Short power cut toggles main light / ring (see above)          |
| flickMainK            | 3000    | Colour temperature of the main light after a short cut, in K   |
| flickRingCol | FF9900 | Ring colour after a short cut, as RGB hex |
| flickBri              | 255     | Overall brightness after a short cut                           |

Raising the gains increases current and heat. Leave them at the stock values
unless you've measured the board's thermals.

## Notes and limitations

- **ESP32-C3 only.** Other targets stop the build with an error.
- **SPI2 is used directly.** Don't configure WLED's global SPI pins on these
  lamps.
- **Power estimate:** WLED's brightness limiter (ABL) doesn't account for the
  main light's power.
- **Info line:** shows frames sent and the last colour values, for
  troubleshooting.

## Status

| Feature | Verified on hardware |
|---|---|
| Ring on GPIO10 (GRB, 42 pixels) | Yes |
| Main light RGB, warm and cool via the usermod | Yes |
| Relay / power rail on GPIO5 (off/on cycling) | Yes: 20 cycles at full and 1% brightness, white and RGB |
| Multi-lamp sync (UDP) | Yes: colour, brightness, CCT and on/off |
| Home Assistant (WLED integration) | Yes, with `cctSlider` on |
| First-boot layout (main light at LED 0) | Yes: on an erased lamp, and left alone on lamps already set up |
| Wall-switch flick (GPIO18) | Yes: short cut toggles ring / main, long cut restores the last state (6 lamps) |

## Licence

EUPL-1.2, the same licence as WLED. See [LICENSE](LICENSE).

## Credits

Pin mapping and the SM18635E frame format come from static analysis of the
stock H601F firmware (v1.00.15) and the SM18635E datasheet, and were confirmed
with a probe firmware on real hardware.
