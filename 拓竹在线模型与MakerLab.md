# 拓竹在线模型与 MakerLab · 2026-12-30

首页登录拓竹后，点头像或昵称，右侧默认打开在线模型。用上方按钮切到 MakerLab，点「最近」回本地项目。账号右侧箭头保留退出菜单。未登录时仍进入登录流程。

## 维护和验收

- `js/accounts/bambu.js` 区分账号点击和菜单；`WebViewDialog.cpp` 在本地首页校验登录及隐私模式；`Cloud/Providers/Bambu/UI/MakerPane.hpp` 独立加载官方网页，不挂首页命令桥。国内站和国际站按区域选择。
- Release 构建与运行文件比对通过。运行 `python3 tests/home_accounts_check.py`、`GDK_BACKEND=x11 xvfb-run -a /usr/bin/python3 tests/home_accounts_webkit.py .`、`python3 multicloud/verify_home.py .` 检查入口、四账号退出路由与其他云导航。
- 独立 WebKitGTK 首访遇到站点验证，切换后模型列表加载。若遇验证按官网提示处理，必要时点「浏览器打开」。网页可能要求另行登录，不承诺账号自动互通。
- 修复：在每次创建本地首页视图时直接绑定消息，校验当前视图及首页路径，保留登录和隐私检查。参考 [Bambu Studio 02.09.01.70](https://github.com/bambulab/BambuStudio/blob/v02.09.01.70/src/slic3r/GUI/WebViewDialog.cpp#L2344)，改用 `/zh/studio/webview`，不传来源参数。静态回归：`python3 tests/maker_route_check.py`。
- 本机安装版实测：昵称→深色模型卡和搜索框→MakerLab 工具→模型库→最近（RecentTitle 恢复）→账号行再次打开网格。头像与箭头分流由首页测试覆盖。未验证单点登录、收藏及下载直入切片。
- 回滚：正常退出软件后，同步恢复上一版可执行文件和整套首页资源，再启动。
