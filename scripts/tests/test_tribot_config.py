import json
import re
import unittest
from pathlib import Path

# build.py takes these as --language and --wake-word.
ARGUMENTS = re.compile(r"CONFIG_(LANGUAGE_|SR_WN_|SR_MN_|USE_AFE_WAKE_WORD|WAKE_WORD_DISABLED)")
BOARD = Path(__file__).resolve().parents[2] / "main" / "boards" / "tribot-ai"


class TriBotConfigTest(unittest.TestCase):
    def test_both_ways_of_building_use_the_same_settings(self):
        lines = (BOARD / "sdkconfig.tribot").read_text(encoding="utf-8").splitlines()
        settings = [line.strip() for line in lines
                    if line.startswith("CONFIG_") and not ARGUMENTS.match(line)]
        builds = json.loads((BOARD / "config.json").read_text(encoding="utf-8"))["builds"]
        self.assertEqual(builds[0]["sdkconfig_append"], settings)


if __name__ == "__main__":
    unittest.main()
