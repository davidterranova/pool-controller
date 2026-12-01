"""Tests of shoot.py's check (make panel-preview-check), on made-up logs: python3 -I tools/panel-preview/test_shoot.py."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import shoot  # noqa: E402

OK = """\x1b[0;32m[I][preview:063]: label: Haute · encore 1 h 12 min · Auto à 15:26\x1b[0m
[14:20:00][I][preview:063]: label: Changer
[14:20:00][I][preview:063]: label: —
[14:20:00][I][preview:070]: ready
"""


class CheckTest(unittest.TestCase):
    def test_a_clean_run_passes(self):
        self.assertEqual(shoot.problems_in(OK), [])

    def test_a_key_drawn_instead_of_its_text(self):
        found = shoot.problems_in("[I][preview:063]: label: panel.home.change\n[I][preview:063]: label: Off · common.speed.Low\n")
        self.assertEqual(len(found), 2)
        self.assertIn("« panel.home.change »", found[0])
        self.assertIn("« common.speed.Low »", found[1])

    def test_not_a_number(self):
        self.assertEqual(len(shoot.problems_in("[I][preview:063]: label: nan °C\n[I][preview:063]: label: -inf\n")), 2)
        # words that merely contain the letters are fine
        self.assertEqual(shoot.problems_in("[I][preview:063]: label: Information · financement\n"), [])

    def test_a_missing_text_and_an_error(self):
        found = shoot.problems_in("[W][panel:041]: no text for common.speed.Turbo\n[E][lvgl:100]: something broke\n")
        self.assertEqual(len(found), 2)

    def test_flows_tap_what_the_panel_draws(self):
        kinds = {"tap", "type", "send", "expect", "absent", "quiet", "label", "no_label", "wait"}
        for title, scenario, env, steps in shoot.FLOWS:
            self.assertIn(scenario, shoot.scenarios(), title)
            for kind, arg in steps:
                self.assertIn(kind, kinds, title)
                if kind == "tap":
                    x, y = shoot.AT[arg]
                    self.assertTrue(0 <= x < shoot.WIDTH and 0 <= y < shoot.HEIGHT, f"{title}: {arg}")
                if kind == "type":
                    for digit in arg:
                        self.assertIn(f"k{digit}", shoot.AT, title)
                if kind == "send":
                    self.assertIn(arg.split(" ")[0], {"dump", "auto", "lang", "theme", "pin", "pinset", "reset", "brightness"}, title)

    def test_the_pads_keys_sit_on_the_grid_local_panel_draws(self):
        # 3 across from x 228 (74 wide, 8 apart), 4 down from y 46 (58 high, 6 apart): the centres
        for digit in range(1, 10):
            row, col = divmod(digit - 1, 3)
            self.assertEqual(shoot.AT[f"k{digit}"], (228 + col * 82 + 37, 46 + row * 64 + 29))
        self.assertEqual(shoot.AT["k0"], (228 + 82 + 37, 46 + 3 * 64 + 29))
        self.assertEqual(shoot.AT["delete"], (228 + 2 * 82 + 37, 46 + 3 * 64 + 29))

    def test_the_pads_screens_are_not_the_others(self):
        self.assertFalse(set(shoot.PAD_SCREENS) & set(shoot.SCREENS))
        self.assertIn(shoot.PAD_SCENARIO, shoot.scenarios())

    def test_scenarios_come_from_preview_h(self):
        names = shoot.scenarios()
        self.assertIn("auto", names)
        self.assertEqual(len(names), len(set(names)))


if __name__ == "__main__":
    unittest.main()
