<p align="center"><img src="docs/images/banner.svg" alt="TriBot AI, a Vietnamese voice companion on a single ESP32-S3" width="100%"></p>

<p align="center">
  <a href="https://github.com/huynhtriphat01-star/TriBot-AI/actions/workflows/tribot.yml"><img alt="Build" src="https://github.com/huynhtriphat01-star/TriBot-AI/actions/workflows/tribot.yml/badge.svg"></a>
  <a href="https://github.com/huynhtriphat01-star/TriBot-AI/releases"><img alt="Release" src="https://img.shields.io/github/v/release/huynhtriphat01-star/TriBot-AI?color=0891b2"></a>
  <a href="LICENSE"><img alt="MIT license" src="https://img.shields.io/badge/license-MIT-22c55e"></a>
  <img alt="ESP32-S3 N16R8" src="https://img.shields.io/badge/chip-ESP32--S3%20N16R8-e7352c?logo=espressif&logoColor=white">
  <img alt="ESP-IDF 6.0.1+" src="https://img.shields.io/badge/ESP--IDF-6.0.1%2B-3b82f6">
  <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599c?logo=cplusplus&logoColor=white">
  <a href="https://github.com/78/xiaozhi-esp32"><img alt="XiaoZhi v2.6.0" src="https://img.shields.io/badge/based%20on-XiaoZhi%20v2.6.0-64748b"></a>
</p>

<p align="center"><b>English</b> · <a href="README_vi.md">Tiếng Việt</a></p>

<p align="center">
  <a href="#features">Features</a> ·
  <a href="#talk-to-it">Talk to it</a> ·
  <a href="#hardware">Hardware</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="#how-it-works">How it works</a> ·
  <a href="#the-hard-parts">The hard parts</a> ·
  <a href="#measured-results">Results</a> ·
  <a href="#troubleshooting">Troubleshooting</a>
</p>

TriBot is a small robot that chats in Vietnamese, finds and plays music, remembers what you tell it, and shows how it feels on a 1.8" screen. It runs on one ESP32-S3 with a microphone, an amplifier and a display. No computer, phone or paid API has to run beside it.

It is built on the open-source [XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32) firmware, which provides the voice pipeline and the connection to the assistant server. The music system, echo reference, mascot engine, memory and self-care tools are [new in this project](docs/tribot/ARCHITECTURE.md#inherited-and-new).

## See it work

https://github.com/user-attachments/assets/60765189-e333-47f0-9248-6fd3cfb09317

One continuous take on the real robot, in Vietnamese: it asks which city, reads out the weather, then finds music for studying. The music itself is muted here because its licence does not allow use in a video.

## Features

| | |
|---|---|
| 🎙️ **Echo cancellation while music plays** | "Jarvis" is recognised on the chip. The speaker's echo is removed using a reference read back from the I2S DMA buffers, with no extra hardware. |
| 🎵 **Plays music by request** | Ask for a title, an artist, "the songs I like" or music for studying. If no source may play a song, it says so instead of playing something else. |
| 💡 **Learns your taste on the device** | From what you finish, skip, praise or reject. The history stays on the robot. |
| 🧠 **Remembers** | Each memory has a confidence and an expiry date. View, correct or erase it by voice. |
| 🍙 **Has a face** | 122 animation clips built from layers and motion curves, lip movement, dancing to an estimated beat. Characters are replaceable packs. |
| ⏰ **Helps with the day** | Reminders, alarms, focus sessions and weather. |
| 🌿 **Slows down with you** | Breathing and grounding exercises, and an optional mood journal that is off until you agree. |

![Six clips of the original mascot](docs/images/mascot.gif)

*Greeting, happy, dancing, having an idea, in love, asleep. Drawn by the firmware's own engine, run on a computer.*

## Talk to it

Say **"Jarvis"**, wait for the robot to answer, then speak Vietnamese.

| Say | What happens |
|---|---|
| "Mở bài Sóng Gió của Jack" | Looks for that song by that artist |
| "Mở những bài tôi thích" | Plays your favourites |
| "Tôi muốn nghe nhạc" | Shows a numbered list; answer with "số 6", a title, an artist or "trang sau" (next page). Or press BOOT to move down the list and hold it to play |
| "Mix Jack với Sơn Tùng" | Alternates songs by two artists stored on the robot |
| "Mở nhạc để học bài" | Plays calm music for studying |
| "Mở nhạc Việt" | Tunes in to the VOV3 radio station |
| "Chuyển bài", "To lên", "Dừng nhạc" | Next song, louder, stop |
| "10 phút nữa nhắc tôi uống nước" | Sets a reminder |
| "Hôm nay trời có mưa không?" | Reads the weather forecast |
| "Hãy nhớ là tôi thích cà phê sữa" | Remembers it for later |

The first seven rows are understood on the chip once the sentence is recognised. The others go through the assistant. While music plays, say "Jarvis" before each command.

## Hardware

![The real circuit: ESP32-S3, screen, microphone, amplifier and speaker](docs/images/photo.jpg)

| Part | Pins on the ESP32-S3 |
|---|---|
| ESP32-S3 **N16R8** board | 16 MB flash and 8 MB octal PSRAM are required |
| INMP441 microphone | WS 4, SCK 5, SD 6, L/R to GND |
| MAX98357A amplifier with a 4 or 8 ohm speaker | DIN 7, BCLK 15, LRC 16 |
| ST7735 display, 160x128 | RST 8, DC 9, CS 10, MOSI 11, SCK 12 |

![Wiring diagram](docs/images/wiring.svg)

## Quick start

> [!WARNING]
> Flashing replaces everything on the board. Back it up first if you need what is there.

**The easy way:** open the **[installer](https://huynhtriphat01-star.github.io/TriBot-AI/)** in Chrome or Edge on a computer, plug the board in and press the button. Then go to step 3. To use esptool instead, take the `.bin` file from the [releases](../../releases):

```sh
esptool --chip esp32s3 write-flash 0x0 tribot-ai-0.1.0.bin
```

The single file also resets the Wi-Fi settings. The installer keeps them when you do not choose to erase.

**To change the code,** build it yourself:

**1. Get the code.** You need [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/release-v6.1/esp32s3/get-started/) 6.0.1 or later. TriBot is developed on 6.1.1.

```sh
git clone https://github.com/huynhtriphat01-star/TriBot-AI.git
cd TriBot-AI
```

**2. Build and flash.**

<details open>
<summary><b>Windows</b></summary>

```bat
rem Your own ESP-IDF folder and serial port
set IDF_PATH=C:\esp\esp-idf
idf.cmd build
idf.cmd -p COM5 flash monitor
```

</details>

<details>
<summary><b>Linux and macOS</b></summary>

In a shell where ESP-IDF is active:

```sh
python3 scripts/build.py tribot-ai --name tribot-ai --language vi-VN --wake-word wn9_jarvis_tts
idf.py -p /dev/ttyACM0 flash monitor
```

</details>

**3. Connect it.**

1. From a phone, join the Wi-Fi network `TriBot-XXXX` and choose your home network (2.4 GHz).
2. The robot reads out a code. Add the device with it at [xiaozhi.me](https://xiaozhi.me).
3. There, choose Vietnamese and paste [`persona.txt`](main/boards/tribot-ai/persona.txt) into the role description.
4. Say "Jarvis".

**Make it yours:** [add your songs or change the wake word](main/boards/tribot-ai/README.md), or [draw your own character](mascots/README.md) (guides in Vietnamese).

## How it works

```mermaid
flowchart TB
    you(("You")) -->|"Jarvis"| chip["ESP32-S3<br/>echo cancellation<br/>wake word"]
    chip <-->|"voice, over Wi-Fi"| cloud["xiaozhi.me<br/>speech recognition<br/>language model, voice"]
    chip --> act{"What was asked?"}
    act --> music["🎵 Music player"]
    act --> mem["🧠 Memory and tools"]
    act --> face["🍙 Mascot engine"]
    music -->|"spectrum, beat"| face
    music -.->|"echo reference"| chip
```

When a request is certain, the chip acts on the recognised sentence at once. Everything else is left to the assistant, which calls the same functions as [MCP](https://modelcontextprotocol.io) tools. More in [Architecture](docs/tribot/ARCHITECTURE.md).

<details>
<summary><b>Where things are in the repository</b></summary>

| Path | Content |
|---|---|
| `main/boards/tribot-ai/` | Board, audio codec with echo reference, mascot engine, memory, reminders, self-care |
| `main/music/` | Understanding requests, taste, music sources, player |
| `mascots/` | The original character "Ú" and how to make a pack |
| `benchmarks/` | Voice command sets used for the scores below |
| `scripts/tests/` | Tests that run on a computer |
| `docs/tribot/`, `docs/research/`, `docs/tricare/` | Architecture, measurements, safety |
| Everything else | XiaoZhi ESP32, with a few small hooks |

</details>

## The hard parts

About 9,000 lines of C++ are new in this project. These problems took the most work:

| Problem | Solution | Effect, measured on the board |
|---|---|---|
| The amplifier sends nothing back to the chip, so the robot's own music drowned the wake word | [Copy each speaker buffer](main/boards/tribot-ai/echo_reference.cc) as the I2S driver sends it, resample it and line it up with the microphone | About 46 dB of the music removed; 25 of 40 calls heard, the best of three wake words tried |
| Asking the server about every music command is slow | [Rules for Vietnamese speech](main/music/music_intent.cc) act at once, but only when they are certain | A stored song starts within 0.1 s; no wrong action in 127 on the command sets, most of which also served to tune the rules |
| 512 KB of internal RAM is shared by Wi-Fi, TLS, audio and graphics | Large buffers and task stacks in PSRAM, one reused connection, only the changed part of the screen redrawn | Never less than 33 KB free in our tests, the low point being start-up |
| Short answers were lost in the microphone's noise | Mild noise suppression and make-up gain on [the uploaded voice only](main/audio/engines/afe_audio_engine.cc) | 5 of 6 understood instead of 4 of 8, a small sample |

What did not work is written down too: [the measurements](docs/research/HARDWARE_BASELINE.md) (Vietnamese) list the failed attempts.

## Measured results

Measured on the board on 24 December 2026. The voices were synthetic and mixed into the microphone signal, so results with people in a room will differ. [All numbers and methods](docs/research/HARDWARE_BASELINE.md) (Vietnamese).

| Test | Result |
|---|---|
| Wake word in a quiet room | **8 of 8** |
| Wake word while music plays, volumes 60 and 90 | **25 of 40**; the first custom phrase got 11 |
| False wakes | none in 60 s of music |
| Interrupting the robot while it speaks | 5 of 19 calls, not reliable yet |
| Short spoken answers understood, close to the microphone | 5 of 6 with noise suppression, 4 of 8 without; none of 5 at a quiet level |
| Music commands it had not seen before | 43.6% and 55.1%, before the misses were used to fix the rules |
| Mascot | 11 to 18 frames per second, about 10 with music; the goal of 20 is not met |
| Processor while music plays | 68% and 45% of the two cores |

## Limits and privacy

> [!IMPORTANT]
> After the wake word, **your voice is sent to the xiaozhi.me server**, which recognises the speech and writes the answers. Without internet there is no conversation.

- Taste, memories and the journal stay on the chip but are **not encrypted**. What the assistant looks up to answer you passes through its server.
- Many popular Vietnamese songs have no free source that permits full playback. You can store about 25 Opus songs you have the rights to.
- That space comes from the second firmware slot, so firmware is updated over USB only, not over Wi-Fi.
- The wake word figures were measured with synthetic voices. The owner's real voice is recognised far less often, above all over music: 0 of 8 at volume 90. Press the BOOT button instead.
- TriBot is **not a medical or mental-health device**. It diagnoses and treats nothing, and its on-chip check for dangerous phrases misses many of them. Read [safety and privacy](docs/tricare/SAFETY.md).
- Speak loudly and close to the microphone. In our tests the server often misheard or ignored very short answers such as "số hai", so the song list also works with the BOOT button.
- Runs of several days have not been tested.

## Troubleshooting

<details>
<summary><b>The robot does not hear "Jarvis"</b></summary>

Check that the microphone's L/R pin goes to GND and that WS, SCK and SD are not swapped. With music playing, lower the volume to about 60 and call loudly from nearby.
</details>

<details>
<summary><b>It shows the song list but does not react to my answer</b></summary>

Speak only while the heading says "Đang nghe bạn" (listening). Keep fans, including a laptop's, away from the microphone. Or press BOOT to move down the list and hold it for a second to play.
</details>

<details>
<summary><b>The display is white, or its colours or direction are wrong</b></summary>

White usually means a loose RST, DC or CS wire. ST7735 modules differ: for wrong colours or direction, change the `DISPLAY_*` values in `main/boards/tribot-ai/config.h` and build again.
</details>

<details>
<summary><b>No sound</b></summary>

Check DIN, BCLK and LRC, and that the amplifier's VIN gets 5 V. Then ask the robot to turn the volume up.
</details>

<details>
<summary><b>I need to choose another Wi-Fi network</b></summary>

Restart the robot and press BOOT while it is starting. Do not hold BOOT during the reset itself, or the chip enters download mode.
</details>

<details>
<summary><b>The robot answers under another name</b></summary>

Its character comes from the role description on xiaozhi.me. Paste `persona.txt` there, save, and restart the robot.
</details>

<details>
<summary><b>I changed sdkconfig.tribot and nothing happened</b></summary>

Delete `sdkconfig` and build again. After changing the wake word, flash everything, because the model is in the `assets` partition.
</details>

Still stuck? [Open an issue](../../issues/new/choose).

## Development

```sh
sh scripts/tests/run_tribot_tests.sh   # no board needed; uses g++ or CXX; Python needs Pillow
```

Every code change on GitHub runs these tests with memory and undefined-behaviour checks, 1,275 Vietnamese commands with a minimum score, a format check and a full firmware build.

- [Contributing](CONTRIBUTING.md) · [Security](.github/SECURITY.md) · [Roadmap](docs/ROADMAP.md) (Vietnamese) · [Changelog](CHANGELOG.md)
- [Comparison with 45 related projects](docs/research/COMPETITOR_AUDIT.md) (Vietnamese)
- [XiaoZhi's original README](README_xiaozhi.md)

## Credits and license

Thanks to the [XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32) project and its contributors, and to Espressif for ESP-IDF and ESP-SR.

[MIT](LICENSE), the same as XiaoZhi, whose copyright notice is kept. Some components have their own terms; ESP-SR, for example, may only be used on Espressif chips. See [third-party notices](docs/tribot/THIRD_PARTY.md).
