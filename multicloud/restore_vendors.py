#!/usr/bin/env python3
"""把 resources/profiles 里所有厂商重新登记进 Orca 的 AppConfig models。

为什么需要它
------------
Orca 的 PresetUpdater::priv::check_installed_vendor_profiles() 用
AppConfig::vendors()（= conf 里的 models 列表，仅在选中过某机型时才写入）
判断一个 vendor "是否在使用"。没被登记的 vendor 会被判为未使用，其 system
缓存会被 remove_installed_vendor() 删掉。

于是换过 BBL / Snapmaker vendor 后重启一次，其余 68 家厂商（Anker、Creality、
Prusa、Elegoo…）的 opc 就从 ~/.config/<datadir>/system 里消失，机型选择器里
只剩拓竹和快造。

本脚本为每个厂商补一条 models 记录（model 名取该厂商第一张封面，nozzle 用
0.4），让它们保持"已启用"，下次启动 Orca 会自己把 opc 装回 system/。

幂等：已登记的 (vendor, model) 不会重复写入。改 conf 前自动备份。

用法
----
    python3 multicloud/restore_vendors.py            # 默认读 ~/.local/opt/orca-multicloud
    python3 multicloud/restore_vendors.py --dry-run
"""
from __future__ import annotations

import argparse
import glob
import json
import os
import re
import shutil
import sys
import time

KEEP = {"BBL", "Snapmaker", "Custom", "OrcaFilamentLibrary"}


def vendor_list(resources: str) -> list[str]:
    names = {os.path.splitext(os.path.basename(p))[0] for p in glob.glob(os.path.join(resources, "*.opc"))}
    return sorted(names - KEEP)


def model_for(resources: str, vendor: str) -> str:
    d = os.path.join(resources, vendor)
    covers = sorted(f for f in (os.listdir(d) if os.path.isdir(d) else []) if f.endswith("_cover.png"))
    return re.sub(r"_cover\.png$", "", covers[0]) if covers else vendor


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--resources", default=os.path.expanduser("~/.local/opt/orca-multicloud/resources/profiles"))
    ap.add_argument("--conf", default=os.path.expanduser("~/.config/OrcaSlicer-MultiCloud/OrcaSlicer.conf"))
    ap.add_argument("--dry-run", action="store_true")
    a = ap.parse_args()

    if not os.path.isfile(a.conf):
        print(f"conf 不存在：{a.conf}", file=sys.stderr)
        return 2

    with open(a.conf, encoding="utf-8") as fh:
        conf = json.load(fh)
    models = conf.setdefault("models", [])
    have = {(m.get("vendor"), m.get("model")) for m in models}

    added = []
    for v in vendor_list(a.resources):
        m = model_for(a.resources, v)
        if (v, m) in have:
            continue
        models.append({"model": m, "nozzle_diameter": "0.4", "vendor": v})
        have.add((v, m))
        added.append((v, m))

    print(f"现有 {len(models)} 条 / {len({m.get('vendor') for m in models})} 个厂商；本次新增 {len(added)}")
    for v, m in added:
        print(f"  + {v:<18} {m}")

    if a.dry_run:
        return 0
    if not added:
        print("无需改动")
        return 0

    bak = f"{a.conf}.bak.{time.strftime('%H%M%S')}"
    shutil.copy2(a.conf, bak)
    with open(a.conf, "w", encoding="utf-8") as fh:
        json.dump(conf, fh, ensure_ascii=False, indent=4)
        fh.write("\n")
    print(f"已写入 {a.conf}（备份 {bak}）")
    print("重启 Orca，它会按 models 把各厂商 opc 装回 system/")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
