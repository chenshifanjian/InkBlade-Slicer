#!/usr/bin/env python3
"""Structural guard for the Cloud provider modules.

Run: python3 tests/cloud_modules_check.py
Fails when a provider directory, registry entry, or GUI coupling regresses.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
CLOUD = ROOT / "src/slic3r/Cloud"
REQUIRED = {
    "BambuCloudModule": "Providers/Bambu/BambuCloudModule.hpp",
    "SnapmakerCloudModule": "Providers/Snapmaker/SnapmakerCloudModule.hpp",
    "FlashforgeCloudModule": "Providers/Flashforge/FlashforgeCloudModule.hpp",
}


def fail(msg: str) -> None:
    print(f"FAIL: {msg}")
    sys.exit(1)


for key, rel in REQUIRED.items():
    path = CLOUD / rel
    if not path.is_file():
        fail(f"missing provider module {path.relative_to(ROOT)}")

registry = (CLOUD / "Core/CloudModuleRegistry.cpp").read_text(encoding="utf-8")
for key in REQUIRED:
    if key not in registry:
        fail(f"provider {key!r} not registered in CloudModuleRegistry.cpp")

ui = (ROOT / "src/slic3r/GUI/SelectMachinePop.cpp").read_text(encoding="utf-8")
for vendor in ("flashforge", "snapmaker"):
    if f'"{vendor}"' in ui:
        fail(f"SelectMachinePopup still hardcodes provider {vendor!r}")

for symbol in ("m_sizer_cloud_devices", "m_sizer_flash_devices", "m_bambu_arrow"):
    if symbol in ui:
        fail(f"SelectMachinePopup still uses fixed group member {symbol}")

print("OK: cloud modules registered, provider directories present, GUI has no hardcoded provider branches")