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
- 未验证：Cloudflare 强验证、未登录首次下载、`我的收藏` 页下载；`Source::WebDownload`（无打印配置的普通下载）仍会弹二次确认。
