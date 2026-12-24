# TriBot AI

**A Vietnamese voice companion on a bare ESP32-S3: talks, plays music, remembers, and has a face.**

English | [Tiếng Việt](README_vi.md)

TriBot runs on one ESP32-S3 with a microphone, a small amplifier and a 1.8" display. No PC, phone or paid API has to run beside it. It is built on [XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32) v2.6.0, which provides the voice pipeline and the connection to the assistant server. [What is inherited and what is new](docs/tribot/ARCHITECTURE.md#inherited-and-new) is listed file by file.

![The original mascot, drawn by the engine that runs on the chip](docs/images/mascot.gif)

*Frames drawn by the firmware's own mascot engine, run on a computer.*

## What it does

- **Wakes on "Jarvis"**, recognised on the chip, including while music plays. The speaker's echo is removed with a reference read back from the I2S DMA buffers, so no extra hardware is needed.
- **Plays music from a spoken request**: a title, an artist, "the one I liked", "yesterday's song", or music for studying. Sources sit behind one `MusicProvider` interface. If no source may play a song, it says so instead of playing something else.
- **Learns your taste on the device** from what you finish, skip, praise or reject.
- **Remembers what you tell it**, with a confidence and an expiry date. You can view, correct or erase it by voice.
- **Has an animated mascot**: 122 clips made from layers and motion curves, lip movement, and dancing to an estimated beat. Characters are replaceable packs.
- **Helps with the day**: reminders, alarms, focus sessions, weather, breathing and grounding exercises.

## Hardware

| Part | Pins |
|---|---|
| ESP32-S3 **N16R8** (16 MB flash, 8 MB octal PSRAM) | |
| INMP441 microphone | WS 4, SCK 5, SD 6, L/R to GND |
| MAX98357A amplifier and a speaker | DIN 7, BCLK 15, LRC 16 |
| ST7735 160x128 display | RST 8, DC 9, CS 10, MOSI 11, SCK 12 |

![Wiring diagram](docs/images/wiring.svg)

## Build and flash

You need [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/release-v6.1/esp32s3/get-started/) 6.0.1 or later (developed on 6.1.1). **Flashing replaces everything on the board**, so back it up first if you need what is there.

```sh
# Linux, macOS: in a shell where ESP-IDF is active
python3 scripts/build.py tribot-ai --name tribot-ai --language vi-VN --wake-word wn9_jarvis_tts
idf.py -p /dev/ttyACM0 flash monitor
```

```bat
rem Windows: set IDF_PATH first, or put it in idf.local.cmd
idf.cmd build
idf.cmd -p COM5 flash monitor
```

Then:

1. Join the Wi-Fi network `TriBot-XXXX` from a phone and choose your home network.
2. The robot reads out a code. Add the device with it at [xiaozhi.me](https://xiaozhi.me).
3. Paste [`persona.txt`](main/boards/tribot-ai/persona.txt) into the role description there and choose Vietnamese.
4. Say "Jarvis".

Your own songs, pictures and wake word: see the [board guide](main/boards/tribot-ai/README.md) and the [mascot guide](mascots/README.md) (both in Vietnamese).

## Measured results

Measured on the board on 24 December 2026. The voices were synthetic and mixed into the microphone signal, so results with people in a room will differ. Methods and all numbers: [hardware baseline](docs/research/HARDWARE_BASELINE.md).

| Test | Result |
|---|---|
| Wake word in a quiet room | 8 of 8 |
| Wake word while music plays, volumes 60 and 90 | 25 of 40; the first custom phrase got 11 of 40 |
| False wakes | none in 60 s of music |
| Interrupting the robot while it speaks | 5 of 19 calls, **not reliable yet** |
| Music commands on sentences it had not seen | 43.6% and 55.1%, before the misses were used to fix the rules |
| Mascot | 11 to 18 frames per second, about 10 while music plays; the goal of 20 is not met |
| Processor while music plays | 68% and 45% of the two cores |

## Limits

- Conversation needs the internet. After the wake word, **your voice is sent to the xiaozhi.me server**. Music control, reminders and exercises run on the chip but still depend on that server to recognise speech.
- Many popular Vietnamese songs have no free source that permits full playback. You can store MP3 files you have the rights to.
- TriBot is **not a medical or mental-health device**. It does not diagnose or treat anything, and its on-chip check for dangerous phrases misses many of them. Read [safety and privacy](docs/tricare/SAFETY.md).
- Memories are stored on the chip without encryption.
- Long runs of several days have not been tested.

## Tests

```sh
sh scripts/tests/run_tribot_tests.sh   # no board needed; uses g++, or set CXX; Python needs Pillow
```

GitHub Actions runs the same tests and builds the firmware.

## Documentation

- [Architecture](docs/tribot/ARCHITECTURE.md)
- [Roadmap](docs/ROADMAP.md), [changelog](CHANGELOG.md), [contributing](CONTRIBUTING.md)
- [Third-party software, services and assets](docs/tribot/THIRD_PARTY.md)
- [Comparison with 45 related projects](docs/research/COMPETITOR_AUDIT.md) (Vietnamese)
- [The original XiaoZhi README](README_xiaozhi.md)

## License

[MIT](LICENSE), the same as XiaoZhi ESP32, whose copyright notice is kept. Some components have their own terms: ESP-SR, for example, may only be used on Espressif chips. See [third-party notices](docs/tribot/THIRD_PARTY.md).
