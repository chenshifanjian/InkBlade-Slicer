# 拓竹在线模型与 MakerLab · 2026-12-30

首页登录拓竹后，点头像或昵称，右侧默认打开在线模型。用上方按钮切到 MakerLab，点「最近」回本地项目。账号右侧箭头保留退出菜单。未登录时仍进入登录流程。

## 维护和验收

- `js/accounts/bambu.js` 区分账号点击和菜单；`WebViewDialog.cpp` 在本地首页校验登录及隐私模式；`Cloud/Providers/Bambu/UI/MakerPane.hpp` 独立加载官方网页，不挂首页命令桥。国内站和国际站按区域选择。
- Release 构建与运行文件比对通过。运行 `python3 tests/home_accounts_check.py`、`GDK_BACKEND=x11 xvfb-run -a /usr/bin/python3 tests/home_accounts_webkit.py .`、`python3 multicloud/verify_home.py .` 检查入口、四账号退出路由与其他云导航。
- 独立 WebKitGTK 首访遇到站点验证，切换后模型列表加载。若遇验证按官网提示处理，必要时点「浏览器打开」。网页可能要求另行登录，不承诺账号自动互通。
- 修复：在每次创建本地首页视图时直接绑定消息，校验当前视图及首页路径，保留登录和隐私检查。参考 [Bambu Studio 02.09.01.70](https://github.com/bambulab/BambuStudio/blob/v02.09.01.70/src/slic3r/GUI/WebViewDialog.cpp#L2344)，改用 `/zh/studio/webview`，不传来源参数。静态回归：`python3 tests/maker_route_check.py`。
- 本机安装版实测：昵称→深色模型卡和搜索框→MakerLab 工具→模型库→最近（RecentTitle 恢复）→账号行再次打开网格。头像与箭头分流由首页测试覆盖。未验证单点登录、收藏及下载直入切片。
## 网页账号与下载（Linux）

- 网页登录和我的收藏从官网进入；未登录时跳转官方登录页（安装版已确认）。网页与打印机账号独立，切换账号时请先在官网退出。已登录时尝试识别官网导航里的收藏链接，未识别请从网页头像进入。尚未核对实际私人收藏。
- 仅接收当前视图触发的标准 3MF 下载。下载至系统下载目录下 MakerWorld，限制 512 MiB、解压总量 2 GiB、10000 项。下载完成后校验包结构与 CRC，用户确认才走原有打开流程。离开面板可能中断下载。外部浏览器下载可点「导入 3MF」手选。未接管厂商专用协议。
- `python3 tests/maker_download_check.py <编译源码根目录>` 通过自带 OrcaBadge、错误类型、损坏及截断测试。此为归档校验，不是登录后下载至准备页的端到端验证。
- 回滚：退出后恢复升级前主程序，此次首页静态资源未改。

## 下载并打开 · BBL-Slicer UA 门控（2026-12-30 修复）

- 现象：详情弹窗点绿色按钮后无下载、无报错，注入脚本只上报 `timeout`，界面提示"网页未返回下载链接"。
- 真因：站点宿主桥按 User-Agent 门控 —— `i = () => /BBL-Slicer/i.test(navigator.userAgent)`，不匹配就 `Promise.reject(Error("not a studio or app environment"))`，`window.wx.postMessage` 根本不会被调用。Bambu Studio 的 WebView UA 是 `… (KHTML, like Gecko) BBL-Slicer/v02.09.01.70 (dark) BBL-Language/zh`；`.3mf` 的 GET 由客户端自己发出（UA `BambuStudio/…` + `X-BBL-Client-*` 头），页面只交签名 URL。Orca 的 Maker 面板用 `wxWebView::New(configuration)` 自建视图，绕过 `WebView::CreateWebView`，UA 是 WebKitGTK 原生串，缺该标签。
- 改动：`GUI/Widgets/WebView.cpp|.hpp` 把 `linux_user_agent()` 提升为公开的 `WebView::UserAgent()`；`MakerPane.hpp` 建完视图后 `view->SetUserAgent(WebView::UserAgent())`。
- 验收（安装版，单次点击）：`ORCA_MAKER_DIAGNOSTICS=1` 的 stderr 依次出现 `begin → wx → open → accepted → file → profile → destination → finished → verified-profile`；两例下载落到 `~/Downloads/MakerWorld`（45 MB、17 MB），校验后直接载入，载入常规会问"是否同步打印机预设"（选否即保留），随后进「准备」页。站点此时自行显示「下载并打开」，无需再改名。
- 测试：`bash tests/maker_pane_wx.sh <编译源码根目录>` 79 PASS / 0 FAIL（新增断言：catalog 视图 UA 含 `BBL-Slicer`；harness 需 `-Isrc` 并提供 `WebView::UserAgent()` 桩）。`python3 tests/maker_action.py`、`maker_route_check.py`、`maker_download_check.py <编译源码根目录>` 通过。
- 构建注意：ninja 构建树 `~/.cache/inkblade/native-p1` 编译的是**它自己的 `src` 副本**，改 `~/Documents` 下的源必须先 `rsync -acR <改动文件> $bt/` 再 `cmp` 校验，否则 ninja 报"无改动"给出旧二进制。
- 未验证：`我的收藏` 页内下载、`Source::WebDownload`（无配置的普通 3MF 下载）仍会弹二次确认。

## 工具栏：去掉「我的收藏」（2026-12-30）

- 站点自己的模型页头部就有收藏入口，面板再摆一个按钮等于两条路径、两套登录假设，已删除。
- 工具栏现在是 `在线模型 / 网页登录 / 导入 3MF`；`account(bool)` 随之收敛为无参 `account()`，只负责打开官网 `/zh` 并点一次可见的「登录」，`accountReady()` 里那段"找收藏链接并 location.assign"的注入脚本整体移除（少一处跨路由猜测，也少一处登录后误跳转）。
- 提交 `f25b730f`；`tests/maker_pane_wx.sh` 仍 79 PASS（harness 断言的是 UA 标签，不依赖这个按钮）。

## 首次进入与 Cloudflare（2026-12-30 实测）

用全新空 profile（`WebKit2.WebContext.new_ephemeral()`，零 cookie、零缓存）配 Maker 面板同款 UA 打开 `https://makerworld.com.cn/zh/studio/webview`：

- **12 s 内直接渲染出模型网格**，`document.title` 为「MakerWorld：免费下载 3D 模型」，30 s/50 s 复查一致，`#cf-challenge-running` 不存在、无 challenge iframe。
- 对照组：去掉 `BBL-Slicer/…` 后缀、只留裸 WebKitGTK UA，同样 12 s 内直接进入。**结论：现阶段 Cloudflare 不挑战这个入口，"首次进入卡验证"与 UA 无关**；此前那次验证页是站点瞬时的风控（IP/时段/冷却），不是结构性问题。`BBL-Slicer` 标签解决的是下载桥接（页面对 `wx` 桥按 UA 门控），与 CF 无关，两者不要混为一谈。
- 复现脚本：`/home/xiake/.hermes/cache/scratch/cf_probe.py`（`xvfb-run -a python3 cf_probe.py <url> 12,30 [UA后缀]`），证据日志 `cf1.log`（带 UA）与 `cf_bare.log`（裸 UA）。
- 兜底：真遇到验证时，先点页面内验证按钮、再点面板「刷新」即可；暂无自动检测（没复现前不加代码）。需要的话等真实复现后再补。
- 「未登录账号的首次下载」不再单测 —— 本机有拓竹云登录态，这条路径不在产品覆盖范围内。

## BBL vendor 整体换成 BambuStudio 02.09（2026-12-30）

**为什么不能"粘配置"**

Orca 2.x 的内置 vendor 不再以可读 json 交付，而是打包成 `resources/profiles/BBL.opc` —— 由本项目 `src/libslic3r/PresetCacheFormat.cpp` 生成的 **cereal 二进制**（magic `ZCRO`），里面是键表 + 枚举表 + 压缩后的 config，外部改不了，也没有对等的打包工具。所以"把 Bambu 的 json 覆盖进去"这条路不存在。

**能走的路：目录式 vendor**

`load_system_presets_from_json()` 仍然从 `<profiles>/<Vendor>.json` + `<Vendor>/{machine,filament,process}` 读取系统预设，加载时把结果写成 `~/.config/OrcaSlicer-MultiCloud/system/<Vendor>.opc` 缓存。因此把 BambuStudio 的 BBL vendor 放成目录形式、并让旧的 `.opc` 失效，就能让 Orca 用 Bambu 的参数重建 vendor。

**操作（已执行，可回退）**

```bash
O=~/.local/opt/orca-multicloud; B=~/.config/BambuStudio/system; S=~/.config/OrcaSlicer-MultiCloud
BK="$O/backup-bblvendor.$(date +%H%M%S)"; mkdir -p "$BK"
cp -a "$O/resources/profiles/BBL.opc" "$O/resources/profiles/BBL" "$S/system/BBL.opc" "$BK/"
cp -a "$B/BBL.json" "$O/resources/profiles/BBL.json"
rsync -a --delete "$B/BBL/" "$O/resources/profiles/BBL/"     # 182 个 machine，含 P3C
rm -f "$S/system/BBL.opc"                                     # 强制重建缓存
```

**源必须取 datadir，不是安装包**：`/opt/bambustudio-bin/resources/profiles` 是 AppImage 内置的那一份（02.09.00.74，**没有 P3C**）；BambuStudio 联网更新过的 vendor 在 `~/.config/BambuStudio/system/`（实测 **02.09.00.93**，182 个 machine 文件、**含 P3C 10 个 json**、2231 个 filament、310 个 process、16 张封面）。第一次迁移错取了安装包，机型停在 15 个、没有 P3C；换成 datadir 后 P3C 才进来。

**验证（实测，第二轮 = datadir 02.09.00.93）**

- `system/BBL.opc` 由 2.44 MB（Orca 内置）→ 2.64 MB（02.09.00.74）→ **2.74 MB（02.09.00.93）**。
- `strings` 统计引用：`P3C` 旧缓存 **0** → **660**；`H3C` 0 → 677；P2S / X2D / H2S 两边都有，参数已是 02.09。
- 「选择打印机」对话框：机型数 15 → **16**（新增 P3C），实测可见 A2L、P3C（P3C 带绿色勾选）；与 BambuStudio datadir 的 `BBL/machine` 基名一一对应。
- 启动日志无 error / crash，单实例。

**回退**

```bash
O=~/.local/opt/orca-multicloud; S=~/.config/OrcaSlicer-MultiCloud
BK="$O/backup-bblvendor.173818"        # 回到 Orca 自带的 BBL（原始）
# BK="$O/backup-bblvendor2.174613"     # 或只回到第一轮 02.09.00.74（无 P3C）
rm -rf "$O/resources/profiles/BBL"; cp -a "$BK/BBL-resources" "$O/resources/profiles/BBL"
cp -a "$BK/BBL.opc" "$O/resources/profiles/BBL.opc"; rm -f "$O/resources/profiles/BBL.json"
rm -f "$S/system/BBL.opc"
```

**注意 / 未验证**

- 一起换掉的不只是机型：`filament`（2231 个文件）与 `process`（310 个）也变成 Bambu 02.09 的官方库，耗材/工艺列表会比原来更长。只想保留机型的话，`rsync` 时只同步 `machine/` 并自己拼 `BBL.json` 的索引。
- Bambu 02.09 带有 Orca 2.x 不认识的新键，加载时按兼容性规则丢弃（不报错）；因此**切片结果与 BambuStudio 未必逐位一致**，换机第一次打件建议先打小件核对。
- vendor 自动更新仍会联网比对 `BBL.json` 里的 `url`/`version`；当前 version 为 `02.09.00.93`，不会被降级覆盖，但 Bambu 推新版时可能被覆盖回去 —— 机型消失时重跑上面的替换即可。
- 未验证：AMS 识别、P3C/H3C 实机匹配、各机型首件切片。
- 澄清（**第一版结论错了，已更正**）：`/opt/bambustudio-bin` 内置包（02.09.00.74）的机型目录里确实没有 P3C，但 BambuStudio **联网更新后的 datadir**（`~/.config/BambuStudio/system/BBL`，02.09.00.93）里有 **P3C**（10 个 json）。所以 P3C 是真实存在的机型，正确来源是 datadir。

## Snapmaker（快造）vendor 迁移（2026-12-30 17:54）

方法与 BBL 完全一致（目录式 vendor + 重建缓存），换的是快造自己那份 Orca 的 vendor。

**源的选择**：`Snapmaker_Orca` 是 AppImage，运行中挂在 `/tmp/.mount_snapman*/resources/profiles/Snapmaker`（vendor `02.03.11.00`，119 个 machine、396 个 filament、112 个 process、**19 张封面**）。它的数据目录 `~/.config/Snapmaker_Orca/system/` 版本相同但**没有封面**，所以取挂载点那份。挂载点在 AppImage 退出后就没了，要先确认 Orca 没占用再 rsync。

**多云版原状**：`resources/profiles/` 下只有 `Snapmaker.opc`（Orca 内置缓存，含 U1/A350/A250/J1/Artisan）+ 一批封面素材，**没有 `Snapmaker.json`**。所以这次不是"覆盖"，而是新建目录式 vendor 并让旧缓存退役。

```bash
M=/tmp/.mount_snapmanXXXX/resources/profiles; O=~/.local/opt/orca-multicloud/resources/profiles
BK=~/.local/opt/orca-multicloud/backup-snapmaker.$(date +%H%M%S); mkdir -p "$BK"
cp -a "$O/Snapmaker" "$O/Snapmaker.opc" "$BK/"
rsync -a --delete "$M/Snapmaker/" "$O/Snapmaker/"
cp -a "$M/Snapmaker.json" "$O/Snapmaker.json"
mv "$O/Snapmaker.opc" "$BK/Snapmaker.opc.retired"
rm -f ~/.config/OrcaSlicer-MultiCloud/system/Snapmaker.opc
```

**验证**

- Orca 启动后把 vendor 完整镜像到 `~/.config/OrcaSlicer-MultiCloud/system/`：`Snapmaker.json`（与 resources 中 `cmp` 一致）+ `Snapmaker/{machine:119, filament:396, process:112}`，目录时间戳就是本次启动时间 —— 说明解析与安装都通过。
- 机型 19 个：A250/A250 BKit/Dual（含 QS+B Kit、QSKit）、A350 同系列、J1、Artisan、**U1**；封面 19 张齐全，`Snapmaker U1_cover.png` 在位。
- 启动日志无 error / 无 vendor 加载失败提示。
- `Snapmaker.opc` 不再生成（目录式 vendor 直接读目录，与 BBL 那种"从 .opc 重建"不同）—— 不是故障。

**注意**

- `fdm_a400` / `fdm_common` / `fdm_klipper` / `fdm_linear2` / `fdm_toolchanger` 是机型族定义，不是可选机型；可选机型以带喷嘴变体的 `Snapmaker X (0.4 nozzle)` 为准。
- 迁移前 `Snapmaker.opc` 里那段历史耗材名会被新 vendor 的 396 个 filament 取代；快造云模块只按机型名匹配设备（`Snapmaker U1` 等），名称未变，不受影响。
- 回退：把 `backup-snapmaker.175426/` 里的 `Snapmaker/`、`Snapmaker.opc` 拷回，删 `Snapmaker.json` 与 `system/Snapmaker*` 后重启。

## 修复：换完 vendor 后"只剩拓竹和快造"（2026-12-30 18:04）

**症状**：两次 vendor 迁移后重启，机型选择器里除拓竹、快造外全部消失，用户报告"别的打印机用不了了"。

**根因**（源码，不是猜）：

`PresetUpdater::priv::check_installed_vendor_profiles()`（`src/slic3r/Utils/PresetUpdater.cpp:1075`）对 `resources/profiles` 里每个 vendor 判断：

```cpp
const auto enabled_vendors = app_config->vendors();            // = conf 的 models 列表
const auto is_vendor_enabled = is_vendor_wanted(enabled_vendors, {}, vendor_name);
if (is_vendor_installed(vendor_name)) {
    if (is_vendor_enabled) { /* 版本新则重装 */ }
    else { remove_installed_vendor(vendor_name); }             // ← 删掉 system 里的缓存
}
```

而 `AppConfig::vendors()` 来自 conf 的 `models` 数组 —— **只有选中过机型才会写进去**（`AppConfig.cpp:917` 解析 `MODELS_STR`）。实测当时 `models` 只有 7 条（BBL 6 + Snapmaker 1），于是其余 68 家被判定"未使用"，`system/` 里它们的 opc 被清空，只剩 5 个。

**修复**：`multicloud/restore_vendors.py` 为每个厂商补一条 models 记录（`model` 取该厂商第一张封面名，`nozzle_diameter` 填 `0.4`），让它们保持"已启用"。Orca 下次启动会自己把 opc 装回 `system/`。

```bash
python3 multicloud/restore_vendors.py            # 幂等，改前自动备份 conf
```

**修复结果**

- `models` 由 7 条 / 2 家 → **76 条 / 71 家**。
- 重启后 Orca 主动安装：`system/` 里 **68 个 opc 的时间戳是 18:04**（本次启动），总数 **72 个**（含 BBL、Snapmaker、Custom、Flashforge、OrcaFilamentLibrary）。
- 本次换过的新配置未受影响：`system/BBL.opc` 仍是 17:46 那份（`P3C` 引用 660），`system/Snapmaker.json` + `Snapmaker/{machine:119}` 仍是 17:54 那份。
- 日志无 error（仅 MESA 的 dri2 警告）。

**注意**

- `model` 用封面名推断，可能与官方 model 名在大小写/空格上有差异。这只影响"恢复上次选中的机型"，不影响机型列表本身（选择器按已安装 vendor 的 preset 列出全部机型，不按 models 过滤 —— BBL 只有 6 条 models 却显示 16 个机型即为证）；用户真正选中某机型后 Orca 会写入准确记录。
- 以后重装、清 presets、或再换 vendor，只要出现"厂商变少"，先跑这个脚本再重启。
