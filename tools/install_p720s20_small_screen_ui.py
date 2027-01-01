#!/usr/bin/env python3
"""Small-screen fixes for OrangeFox on the 480x854 P720S20.

OrangeFox ships one portrait_hdpi theme designed for 1080x1920 and scales it
uniformly to the framebuffer (0.444x here). Two spots assume unscaled
coordinates and break at this size:

* Gesture navigation: GUIGesture::NotifyTouch() compares the raw touch y
  coordinate with center_y (OF_SCREEN_H / 2 = 960 on the 1080x1920 theme).
  On an 854 px high screen `y > center` is never true, so the swipe-up home
  gesture can never fire. Scale center_y like every other theme coordinate.
* The gesture hit area starts at row_nav_y and is only 48 units tall (a 21 px
  strip, 43 px above the bottom edge after scaling). Extend it down to the
  screen bottom so a swipe from the bottom edge is recognised.
* The additions listbox in advanced.xml is taller than the space above the
  floating navigation panel: it starts at row5_1_y (1020 + cutout) and with
  adv_additions_h = screen_w - 200 = 880 ends at 1900, while the panel starts
  at screen_h - 360 = 1560. With five visible entries the content (5*144) is
  shorter than the box so the list cannot scroll, and the last row stays
  hidden behind the panel. Size it to end 24 units above the panel
  (height = screen_h - cutout - 1404 = screen_min_cut - 1404) so it scrolls.
"""
import sys
from pathlib import Path


def patch(path_str: str, old: str, new: str, marker: str, expected: int, name: str) -> None:
    path = Path(path_str)
    source = path.read_text()
    if marker in source:
        print(f"P720S20 {name} already installed in {path}")
        return
    count = source.count(old)
    if count != expected:
        raise SystemExit(
            f"unexpected OrangeFox {name} source state: {count} matches "
            f"(expected {expected}) in {path}"
        )
    path.write_text(source.replace(old, new))
    print(f"Installed P720S20 {name} in {path}")


if len(sys.argv) != 4:
    raise SystemExit(f"usage: {sys.argv[0]} <gesture.cpp> <navbar.xml> <vars.xml>")

patch(
    sys.argv[1],
    'int center = DataManager::GetIntValue("center_y");',
    'int center = scale_theme_y(DataManager::GetIntValue("center_y"));',
    'int center = scale_theme_y(DataManager::GetIntValue("center_y"));',
    1,
    "gesture center scaling fix",
)

patch(
    sys.argv[2],
    '<placement x="0" y="%row_nav_y%" w="%screen_w%" h="48"/>',
    '<placement x="0" y="%row_nav_y%" w="%screen_w%" h="144"/>',
    '<placement x="0" y="%row_nav_y%" w="%screen_w%" h="144"/>',
    2,
    "bottom gesture hit zone",
)

patch(
    sys.argv[3],
    '<variable name="adv_additions_h" value="%screen_w%-200"/>',
    '<variable name="adv_additions_h" value="%screen_min_cut%-1404"/>',
    '<variable name="adv_additions_h" value="%screen_min_cut%-1404"/>',
    1,
    "additions listbox height",
)
