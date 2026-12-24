# Architecture

```mermaid
flowchart LR
    mic[INMP441] --> codec[TriBotAudioCodec]
    ref[Speaker DMA buffers] --> codec
    codec --> afe[ESP-SR: AEC, wake word]
    afe --> app[Application]
    app <--> server[xiaozhi.me: speech, language model, voice]
    app -->|recognised text| intent[ParseIntent]
    server -->|MCP tool calls| tools[Music, companion and care tools]
    intent --> tools
    tools --> player[MusicPlayer]
    player --> providers[Songs in flash, Audius, own catalogue, Openverse, radio]
    player --> amp[MAX98357A]
    app --> amp
    app --> face[Mascot engine]
    player -->|spectrum and beat| face
    face --> lcd[ST7735]
```

When a request is certain, `ParseIntent` acts on the recognised sentence on the chip at once, without waiting for the assistant. Everything else is left to the assistant, which calls the same functions as MCP tools.

## Inherited and new

Compared with XiaoZhi ESP32 v2.6.0 (commit `4de00aed`).

| Part | Origin |
|---|---|
| Wi-Fi setup, server protocols, Opus audio, state machine, MCP server, OTA, LVGL base, other boards | XiaoZhi, unchanged apart from the hooks below |
| Echo cancellation and wake word models | ESP-SR by Espressif |
| `main/music/` | New: intent parsing, matching, taste, providers, player |
| `main/boards/tribot-ai/` | New: board, audio codec with echo reference, mascot engine, display, memory, reminders, care tools |
| `mascots/`, `scripts/*mascot*`, `scripts/cut_stickers.py`, `scripts/pack_songs.py` | New |
| `benchmarks/`, `docs/tribot/`, `docs/tricare/`, `docs/research/` | New |

Small hooks were added to XiaoZhi's own code:

| File | Change |
|---|---|
| `main/application.*` | passes recognised speech to the board; `EndConversation()` |
| `main/audio/audio_service.*` | `PushPcm()` queues decoded music |
| `main/audio/engines/afe_audio_engine.*` | optional noise suppression for the voice sent to the server |
| `main/ota.*` | declines an update over Wi-Fi when there is no second firmware slot |
| `main/boards/common/board.h` | `OnUserSpeech()`, empty by default |
| `main/boards/common/wifi_board.cc` | name of the setup network |
| `main/Kconfig.projbuild`, `main/CMakeLists.txt` | registers the board, its sources and the mascot pack |

## Echo reference

The amplifier has no signal going back to the chip. `EchoReference` copies each speaker buffer when the I2S driver reports it as sent, resamples 24 kHz to 16 kHz, and lines it up with the microphone blocks. Both run from the same clock, so they are aligned by time once and then counted in samples. The microphone gain drops while the speaker plays, because a clipped echo cannot be removed.

## Mascot engine

A pack holds run-length coded RGB565 pictures and a list of expressions. A clip is a set of motion curves for the whole figure and its parts. The engine draws only the rectangle that changed, and `MascotDirector` chooses clips that fit the moment. After a sad or worrying sentence it uses gentle clips only for ten minutes.

## Where data lives

| Partition | Content |
|---|---|
| `nvs` | Wi-Fi and device settings |
| `assets` | wake word model, mascot pack |
| `songs` | the owner's songs, Opus or MP3 |
| `user` | taste, memories, reminders, mood journal if switched on |
