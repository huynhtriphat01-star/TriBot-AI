# Contributing

Problems and ideas are welcome as GitHub issues, in Vietnamese or English. Problems that also occur on other boards usually belong to [XiaoZhi](https://github.com/78/xiaozhi-esp32).

Before a pull request:

1. Run `sh scripts/tests/run_tribot_tests.sh` and build the firmware.
2. Format the C++ files you touched with the repository's `.clang-format` (clang-format 23). GitHub checks TriBot's own files.
3. Say what you tested on a real board and what you did not.

Rules of this project:

- Keep the pins in `config.h`. Different hardware needs its own board folder.
- Do not add songs, pictures or data without the right to share them, and do not add sources that bypass DRM or terms of use.
- Report measured numbers only, with the method.
- Changes to `care*.cc` must follow [the safety notes](docs/tricare/SAFETY.md).
- Never commit Wi-Fi passwords, tokens, recordings or firmware backups.
