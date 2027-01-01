#!/usr/bin/env python3
"""Default the OrangeFox screen-off timeout to five minutes.

OrangeFox's data.cpp defaults tw_screen_timeout_secs to 60; the P720S20 uses a
300 second default so the panel is not blanked while a decryption prompt or a
long log read is on screen.
"""
import sys
from pathlib import Path


def one(source: str, old: str, new: str, name: str) -> str:
    count = source.count(old)
    if count != 1:
        raise SystemExit(f"unexpected OrangeFox {name} source state: {count} matches")
    return source.replace(old, new, 1)


target = Path(sys.argv[1])
source = target.read_text()
if 'mPersist.SetValue("tw_screen_timeout_secs", "300");' in source:
    print(f"P720S20 screen timeout default already installed in {target}")
    raise SystemExit(0)

source = one(
    source,
    'mPersist.SetValue("tw_screen_timeout_secs", "60");',
    'mPersist.SetValue("tw_screen_timeout_secs", "300");',
    "screen timeout default",
)

target.write_text(source)
print(f"Installed P720S20 five-minute screen timeout default in {target}")
