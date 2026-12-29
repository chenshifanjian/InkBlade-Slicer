# Cloud Modules（云厂商模块）

目标：把拓竹云、快造云、闪铸云拆成可单独维护的 provider 模块。GUI 只依赖接口，不再为每个厂商写 `if (provider == ...)`。

> 术语按“高内聚、低耦合”理解；原文里的“高耦合低内聚”是反的，不采用。

## 当前结构

```
src/slic3r/Cloud/
├── Core/
│   ├── CloudModule.hpp          # IProviderModule / Device
│   ├── AgentBackedModule.hpp    # NetworkAgent::get_user_print_info 的通用 JSON 解析
│   ├── CloudModuleRegistry.hpp  # modules() / find()
│   └── CloudModuleRegistry.cpp  # 唯一注册点
└── Providers/
    ├── Bambu/BambuCloudModule.hpp
    ├── Flashforge/
    │   ├── FlashforgeCloudModule.hpp
    │   └── UI/FlashPane.hpp
    └── Snapmaker/
        ├── SnapmakerCloudModule.hpp
        └── UI/SnapPane.hpp
```

依赖方向：

```
GUI/SelectMachinePop.cpp
        ↓
Cloud/Core/CloudModuleRegistry
        ↓
IProviderModule ← Provider 实现
        ↓
NetworkAgent / 厂商 worker
```

`Core` 不依赖 wxWidgets；Provider 只依赖 `NetworkAgent` 和自身配置；GUI 不解析厂商 JSON。

## 模块契约

`IProviderModule` 负责：

| 方法 | 用途 |
|---|---|
| `id()` | 稳定键，如 `bbl` / `snapmaker` / `flashforge` |
| `display_name()` | 设备来源，如“快造云” |
| `order()` | 模块顺序 |
| `is_bambu_group()` | 拓竹设备由 `MachineObject` 提供，不通过 JSON 列表 |
| `list_devices(NetworkAgent&)` | 返回统一 `Device` 列表 |
| `open_url(Device)` | 非空则嵌入右侧页；空则提示稍后重试 |
| `login_command()` / `logout_command()` | 登录/退出命令 |
| `plugin_label()` | 悬停显示插件说明 |

## 新增一个厂商

1. 在 `Providers/<Vendor>/` 新建 `*CloudModule.hpp`，继承 `IProviderModule` 或 `AgentBackedModule`。
2. 在 `Core/CloudModuleRegistry.cpp` 的 `modules()` 注册。
3. 在 `src/slic3r/CMakeLists.txt` 加源文件（仅当模块有 `.cpp`）。
4. 不需要改 `SelectMachinePopup`：设备行按注册表平铺，共用 drawDeviceRow。
5. 厂商 worker 脚本下一阶段迁入 `Providers/<Vendor>/worker/`；迁移前仍在 `multicloud/`。

## 当前边界（未完成的迁移）

- 仍是单个 `libslic3r_gui` 静态库，尚未拆成 `orca_cloud_core` + 各 provider 静态库。
- 登录面板已迁入各 provider 的 `UI/`，但 `GUI_App` / `WebViewDialog` 仍直接 new 具体面板，尚未通过 UI 工厂完全解耦。
- `multicloud/cloud_panel.py`、`probe.py`、`snap_pages.py` 还在共享目录，尚未按厂商分目录。
- Bambu 设备仍来自 `MachineObject`，模块提供来源名称；设备控制仍走原生 `NetworkAgent`。
- 闪铸使用 flash_control.py 内嵌控制页；`getWanDevList` 受 2001 影响。
- 快造 U1 已嵌入右侧页，官方页自带 U1 下拉。

## 构建

```bash
cd /home/xiake/.cache/inkblade/native-p1/build
ninja -j8 -f build-Release.ninja src/Release/orca-slicer
```

新增模块后 CMake 会自动重跑；如果构建树是独立副本，先把 `src/slic3r/Cloud` 和 `CMakeLists.txt` 同步过去。

## 下一步（按优先级）

1. 把 `multicloud/` 按 provider 拆分，`cloud_panel.py` 只保留路由和进程管理。
2. 给每个 provider 加独立 `README` 和最小测试（设备 JSON 解析、URL 拼接、退出命令）。
3. 把 `Cloud` 拆成独立静态库目标，GUI 只链接 `orca_cloud_core` + provider 库。
4. 闪铸控制页：先接设备状态/暂停/继续，再接摄像头。