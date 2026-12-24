# Third-party software, services and assets

A technical list, not legal advice. Checked on 24 December 2026.

| Item | Terms | Use |
|---|---|---|
| [XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32) v2.6.0 | MIT | Base of this project; its notice stays in `LICENSE` |
| [ESP-SR](https://github.com/espressif/esp-sr) and its models | Espressif MIT License, **only for Espressif products** | Echo cancellation, "Jarvis" wake word |
| Noto Sans | SIL Open Font License 1.1 | `font_tribot_vi_14.c` |
| Mascot "Ú" in `mascots/banh_u` | MIT, original work of this project | Default character |
| Advice cards in `care_knowledge.cc` | From NHS pages, Open Government Licence v3.0 | See [sources](../tricare/SAFETY.md) |
| Other ESP-IDF components | Listed in `main/idf_component.yml`, each with its own licence | Downloaded when building |

Every prebuilt firmware comes with `LICENSES.txt`, the full licence texts of the libraries inside it.

Services contacted by the device:

| Service | Receives | Note |
|---|---|---|
| xiaozhi.me | voice, conversation, tool results | Needed for conversation |
| Audius | search words | Full songs; verified accounts or artists matched with MusicBrainz only |
| Openverse / Jamendo | search words | Creative Commons music; many tracks forbid commercial use |
| Wikidata, MusicBrainz | song title | Finds who sings a song |
| VOV3 | listens to the public stream | No written permission for third-party apps was found. Ask VOV before distributing a product |
| Open-Meteo | city | The free tier is for non-commercial use |

Not in this repository: songs, voice recordings, firmware backups, and pictures of the "Hazen" character, whose author and licence could not be found.
