# 拓竹在线模型与 MakerLab · 2026-12-30

首页登录拓竹后，点头像或昵称，右侧默认打开在线模型。用上方按钮切到 MakerLab，点「最近」回本地项目。账号右侧箭头保留退出菜单。未登录时仍进入登录流程。

## 维护和验收

- `js/accounts/bambu.js` 区分账号点击和菜单；`WebViewDialog.cpp` 在本地首页校验登录及隐私模式；`Cloud/Providers/Bambu/UI/MakerPane.hpp` 独立加载官方网页，不挂首页命令桥。国内站和国际站按区域选择。
- Release 构建与运行文件比对通过。运行 `python3 tests/home_accounts_check.py`、`GDK_BACKEND=x11 xvfb-run -a /usr/bin/python3 tests/home_accounts_webkit.py .`、`python3 multicloud/verify_home.py .` 检查入口、四账号退出路由与其他云导航。
- 独立 WebKitGTK 首访遇到站点验证，切换后模型列表加载。若遇验证按官网提示处理，必要时点「浏览器打开」。网页可能要求另行登录，不承诺账号自动互通。
- 桌面验收：头像→在线模型→MakerLab→在线模型→最近；再点小箭头查看退出菜单。自动化未替代真实窗口验收，也未验证下载后直接切片。
- 回滚：正常退出软件后，同步恢复上一版可执行文件和整套首页资源，再启动。
