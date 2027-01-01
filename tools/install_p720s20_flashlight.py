#!/usr/bin/env python3
"""Map the OrangeFox flashlight action onto the Unisoc UMP9620 torch.

The P720S20 has no LED-class torch node. The UMP9620 flash driver exposes a
misc sysfs attribute, /sys/devices/virtual/misc/sprd_flash/test, that takes a
hexadecimal command word; the stock camera HAL lights the torch with two
writes (0x1017 = cfg_value_torch, then 0x2 = open_torch) and turns it off with
0x3 (close_torch). OrangeFox's flashlightImpl() only knows LED-class
brightness files, so intercept it before the LED-class discovery and use the
sprd_flash attribute when it is present.
"""
import sys
from pathlib import Path

OLD = """    if (enable_flash == "1") {
\t\tstd::string path_one, path_two,
"""

NEW = """    if (enable_flash == "1") {
\t\t// P720S20: the Unisoc UMP9620 torch is not an LED-class device; it
\t\t// is driven by command words written to the sprd_flash test attribute.
\t\t// on: 0x1017 (cfg_value_torch) then 0x2 (open_torch); off: 0x3.
\t\tconst std::string sprd_flash = "/sys/devices/virtual/misc/sprd_flash/test";
\t\tif (TWFunc::Path_Exists(sprd_flash)) {
\t\t\tstd::string fl_used;
\t\t\tbool ok;
\t\t\tDataManager::GetValue("of_flash_on", fl_used);
\t\t\tif (fl_used == "1") {
\t\t\t\tok = TWFunc::write_to_file(sprd_flash, "0x3");
\t\t\t\tDataManager::SetValue("of_flash_on", "0");
\t\t\t} else {
\t\t\t\tok = TWFunc::write_to_file(sprd_flash, "0x1017");
\t\t\t\tok = TWFunc::write_to_file(sprd_flash, "0x2") && ok;
\t\t\t\tDataManager::SetValue("of_flash_on", "1");
\t\t\t}
\t\t\tif (!ok)
\t\t\t\tLOGERR("P720S20 flashlight: write to %s failed\\n", sprd_flash.c_str());
\t\t\treturn 0;
\t\t}
\t\tstd::string path_one, path_two,
"""

target = Path(sys.argv[1])
source = target.read_text()
if "P720S20 flashlight:" in source:
    print(f"P720S20 flashlight mapping already installed in {target}")
    raise SystemExit(0)

count = source.count(OLD)
if count != 1:
    raise SystemExit(
        f"unexpected OrangeFox flashlightImpl source state: {count} matches "
        f"(expected 1) in {target}"
    )
target.write_text(source.replace(OLD, NEW, 1))
print(f"Installed P720S20 sprd_flash torch mapping in {target}")
