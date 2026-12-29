# esp-tripwire

A wireless tripwire made from two ESP32s. One sends a constant signal, the other
sounds an alarm when someone walks between them or the sender is unplugged.

A hobby project, not a real security system.

## Wiring

The **sender** only needs USB power. The **alarm** board gets a small speaker:

![Alarm board wiring](docs/wiring.svg)

Don't skip the resistor, it protects the pins. Seven 1k resistors side by side
work well (143 Ω). The speaker does not connect to GND. Pin positions differ
between boards, so go by the printed labels.

## Setup

Needs Python 3. In this folder:

```powershell
python -m venv .venv
.venv\Scripts\pip install -r requirements.txt
```

Plug in one board at a time and flash it:

```powershell
.venv\Scripts\pio run -e sender -t upload
.venv\Scripts\pio run -e alarm -t upload
```

## Use

1. Put the boards on opposite sides of a doorway, upright and facing each other.
2. Power both and stay clear for 15 seconds while it learns the room.
3. Walk through.

Press EN/RST on the alarm board to make it learn the room again.

## Tuning

Run `live.bat` to watch the signal live (close it before flashing). If you get
false alarms, raise `TRIP_EVIDENCE` in `include/config.h`. If it misses people,
lower it.

If the build fails because your Windows username has spaces or symbols, create
`platformio.local.ini`:

```ini
[platformio]
core_dir = C:/platformio
```
