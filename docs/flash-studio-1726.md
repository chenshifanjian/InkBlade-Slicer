# Flash Studio Desktop 1.7.26 机器参数迁移

取 Windows 安装目录 resources/profiles（02.04.00.10，11 款 42 变体），不用同版本但 Creator 5 抬升参数过时的 Roaming 副本。目标取仓库 02.04.00.17（旧安装缓存 2.4.0.16），非直接解包旧缓存。按机型和喷嘴匹配，保留目标的喷嘴映射、材质、限位、G-code、耗材和工艺。仅回抽、擦拭、抬升、装卸料时间等兼容差异生效，数组须匹配喷嘴。未加入清单外的复合喷嘴文件。

```sh
set -e
work=$(mktemp -d "$TMPDIR/ff.XXXXXX")
python3 -B scripts/stage_flash_machines.py resources/profiles "$FLASH_PROFILES" "$work/out"
python3 -B tests/flash_machine_check.py resources/profiles "$work/out"
```

只用于上述版本。关闭多云版后备份并移走安装目录 resources/profiles 和数据目录 system 下的 Flashforge 目录、同名 JSON 和 OPC，以及 cache/wizard_profile_data.json；仅在安装目录放入输出目录中的 Flashforge.json 和 Flashforge/。回退时退出应用、移走新包和对应缓存，按原位置恢复备份，不覆盖个人选择。

本机回归：相对仓库基线，8 款 28 个变体 87 项差异。AD5X 0.4 回抽 0.8 mm、30 mm/s；Creator 5 和 Pro 抬升 0.6 mm。重开向导核对 72 分类、478 个型号，闪铸 13 款 47 变体；系统下拉 7 款，取消后选择一致。未进行实体打印或验证所有机型切片。
