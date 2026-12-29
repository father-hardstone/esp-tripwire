# esp-tripwire

A wireless tripwire made from two ESP32s, with no sensors.

The **sender** broadcasts 50 small ESP-NOW packets a second. The **alarm** board
watches how strong they arrive. A person passing between the boards disturbs the
signal, which sets off a siren and a flashing LED. The alarm also goes off if
the sender goes silent for 1.5 seconds, for example because it was unplugged.

This is a hobby project, not a real security system. See
[Limitations](#limitations).

## Parts

- 2 classic ESP32 dev boards (ESP-WROOM-32)
- 2 USB cables: one to a charger, and one that carries data to a PC for flashing
- A small passive speaker, such as a PC motherboard speaker
- Resistors for the speaker, 100-250 ohms in total. Seven 1k resistors side by
  side make 143 ohms.

## Wiring

Only the alarm board needs wiring:

```
GPIO 25 ---[ resistors ]---(+ speaker -)--- GPIO 26
```

The speaker doesn't connect to GND. The two pins always do the opposite of each
other, which doubles the voltage swing and makes it louder. Don't leave out the
resistors, because they protect the pins.

The LED is the board's built-in one on GPIO 2.

## Setup

You need Python 3. On Windows, in this folder:

```powershell
python -m venv .venv
.venv\Scripts\pip install -r requirements.txt
```

The PlatformIO IDE extension for VS Code also works for building and flashing.

If your username has spaces or symbols in it, the ESP32 toolchain may fail to
build. Create `platformio.local.ini` to keep it somewhere else:

```ini
[platformio]
core_dir = C:/platformio
```

## Flash

Plug in **one board at a time**:

```powershell
.venv\Scripts\pio run -e sender -t upload
.venv\Scripts\pio run -e alarm -t upload
```

If it sticks on `Connecting...`, hold the board's BOOT button. If no port shows
up, install the driver for the board's USB chip (CP210x, CH340 or CH910x).

## Use

1. Put the boards on opposite sides of a doorway, upright, facing each other, at
   about waist height. Keep the antenna ends away from metal.
2. Power the sender, then the alarm. It beeps once.
3. Stay clear while it waits 10 seconds and then learns the room for about 3.
4. Walk through. The siren sounds for at least 3 seconds, and the alarm re-arms
   once the signal is back to normal.

If the signal stays different for 15 seconds, for example because a board was
moved, it learns the room again. Press EN/RST to do that at any time.

## Live view

`live.bat` opens a window with the live signal and the detector's score. It
finds the alarm board by its CH910x/CH340 USB chip. If yours has another chip,
pass the port: `.\live.bat --port COM4`.

- Click, or press **M**, to mark a moment such as a walk-through
- **R** restarts the board, **P** pauses

Sessions are saved in `recordings/`. Replay one with
`.\live.bat --replay recordings\<file>`. Close the window before flashing,
because only one program can use the port.

## Tuning

Settings are in [`include/config.h`](include/config.h). The alarm trips when the
score reaches `TRIP_EVIDENCE`: raise it for false alarms, lower it for misses.

The detector in [`include/detector.h`](include/detector.h) is a CUSUM. Each
packet is scored by how unusual it is for the room. Unusual packets add
evidence and normal ones drain it, so a real change trips within a few packets
while a single glitch doesn't.

## Limitations

- It senses a fuzzy zone, not an exact line. Large movements near the boards can
  trip it too.
- A hand or another small object may not trip it.
- The packets aren't encrypted or signed, so someone could fake the sender.
- Placement matters a lot. Aim for a signal of -65 dBm or better.

## Layout

| Path | What it is |
|---|---|
| `src/sender/` | Sender firmware |
| `src/alarm/` | Alarm firmware |
| `include/` | Settings, detector and speaker driver |
| `tools/live.py` | Live view and recorder |
