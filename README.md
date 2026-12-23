# FM1: pocket 6-operator FM synthesizer

An M-VAVE FM1-class instrument: one fab-assembled mainboard, a printed enclosure and a firmware starter.

![FM1](docs/renders/enclosure_hero.png)

## Status

| | Result |
|---|---|
| Schematic | ERC 0 errors, 0 warnings; no global labels |
| Board | DRC 0, unconnected 0, schematic parity 0 |
| Gerbers | match the netlist: 0 shorts, 0 opens, 174 of 174 nets |
| Enclosure | 0 unintended overlaps between 26 enclosure parts and stand-ins and the 431-body board model |
| Parts | all 53 in stock on 2026-12-22; the scarcest is the encoder, 2133 |
| Firmware | builds (1.0 MB flash, 76 kB static RAM); PC tests pass; **not run on hardware** |

Nothing has been ordered or built, so sound, RF range, battery life and key feel are untested.

## Architecture

| Block | Parts |
|---|---|
| Compute, USB, BLE | ESP32-S3-WROOM-1-N16R8 (2 x 240 MHz, 16 MB flash, 8 MB PSRAM) |
| Audio | CJC4344H 24-bit I2S DAC to PAM8908 headphone amplifier; MAX98357A class-D for the speaker |
| Plug detection | the jack's switch mutes the speaker amplifier in hardware and is readable by the firmware |
| MIDI in | 3.5 mm TRS Type A, H11L1 opto-isolator |
| USB-C | 5.1 k CC pull-downs, USBLC6 and SMF5.0A protection, current sensing for fast charging |
| Power | BQ24074 charger with power path, 1 A; TLV75733 digital and LP5907 analog 3.3 V rails |
| Battery protection | reverse-polarity cut-off, PTC fuse, NTC next to the cell |
| Controls | 27 keys, 10 buttons, 4 push encoders with one diode each (all 41 can be held at once); volume pot |
| Display | 1.3" 240 x 240 IPS, ST7789, PWM backlight |
| Debug | J201: 3V3, EN, TX, RX, BOOT, GND; BOOT button behind a pinhole |

The board is 156.5 x 91.5 mm, 4 layers, 1.6 mm, ENIG, with every part on the top side.

## Cost per unit

| Item | US$ |
|---|---|
| Mainboard parts, 52 lines, 215 placed, quantity-1 prices | 24.19 |
| Speaker 3520BOXCF-2P1.25 | 1.04 |
| Display ER-TFT013-1 | about 4 (similar panels; price not confirmed) |
| Battery, screws, bare board, assembly, printed parts | not quoted |

27 part types carry the fab's loading fee, and the ESP32 module needs its standard assembly service.

## Files

| Path | Contents |
|---|---|
| `boards/fm1_main/` | KiCad 10 project |
| `mfg/fm1_main/` | Gerbers, drills, BOM, placement file, STEP, schematic PDF, reports |
| `mech/` | SolidCraft sources, STEP and STL of each part, `*.fab.json`, `fit_report.json` |
| `firmware/` | firmware starter and tests |
| `tools/` | `export_fab.py` checks and exports the board; `render_product.py` makes the renders |
| `docs/renders/` | board and enclosure renders |

## Printed and cut parts

| Part | Qty | Process |
|---|---|---|
| Top shell, bottom shell, display carrier, black key and button mat | 1 each | MJF PA12, black |
| White key mat | 1 | MJF PA12 glass-filled, white |
| Encoder knob | 4 | FDM PLA, red |
| Volume knob, slider cap | 1 each | MJF PA12, gray |
| Light pin | 3 | SLA clear resin |
| Window, 29 x 29 x 1 mm | 1 | clear PMMA |

## Assembly

1. Buy the display as **ER-TFT013-1**. The -2 looks the same but has a solder tail that does not fit J601.
2. Check the battery plug before connecting it: **J102 pin 1, marked +, is plus**. Makers wire JST-PH differently.
3. Lay the cell (up to 5 x 50 x 60 mm, with protection circuit) in the bay, leads towards the slot, and bring them up through the board to J102.
4. Put the board on the bottom shell's bosses and the slider cap on the switch.
5. Seat the display in its carrier, fold the cable under it and lock it in J601.
6. Lay in the white key mat, then the black one.
7. Glue the window, speaker (over the grille) and light pins into the top shell. Plug the speaker into J302.
8. Close the shells and fit eight M2x8 thread-forming screws from below. Press on the knobs.

If a key feels pre-pressed, sand its plunger: the design gap is 0.1 mm and prints vary by more than that.

## Differences from the original

- **Height:** 31.1 mm over the knobs instead of 28.6 mm, because of the encoder shafts. The body is 18.2 mm.
- **Keys:** printed flexure mats on tact switches instead of silicone, which would need a mould.
- **Knobs:** five instead of eight, as specified for this design (four encoders and volume).

## Known limits

- A cell whose protection has tripped to 0 V may not recharge in the instrument.
- Two silkscreen checks are switched off for this board: outlines crossing the edge at USB-C and the antenna, and J601's pin-1 dot. Library outlines of 0.12 mm are allowed.
- The project copy of the MAX98357A symbol has its exposed pad set to passive, because the pad is tied to ground.
- The fab recommends 1.0 mm text; KiCad's own board minimum is still 0.8 mm. The fab's rule is active and passes.
