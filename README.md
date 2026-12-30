# InkBlade Slicer · 墨刃切片

<p align="center">
  <img src="resources/images/splash_logo.svg" width="260" alt="InkBlade Slicer" />
</p>

<p align="center">
  <a href="LICENSE.txt"><img alt="License" src="https://img.shields.io/badge/license-AGPL--3.0-blue.svg" /></a>
  <a href="https://github.com/OrcaSlicer/OrcaSlicer"><img alt="Upstream" src="https://img.shields.io/badge/upstream-OrcaSlicer-2b6cb0.svg" /></a>
  <img alt="Status" src="https://img.shields.io/badge/status-developing-orange.svg" />
</p>

> 一个切片器，三朵厂商云。**InkBlade Slicer** 是基于 [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) 的多云端 3D 打印切片器：
> 在同一套界面里分别登录 **拓竹云 / 闪铸云 / 快造云**，三家设备统一展示、统一选择、按品牌分别控制。
> 不必为了不同品牌的打印机装三个切片器。

---

## 目录

- [功能](#功能)
- [支持矩阵](#支持矩阵)
- [快速开始](#快速开始)
- [多云端架构](#多云端架构)
- [目录结构](#目录结构)
- [从上游同步](#从上游同步)
- [已知限制](#已知限制)
- [许可证与致谢](#许可证与致谢)

---

## 功能

### 1. 三家厂商云，三个独立账号模块

| 能力 | 说明 |
|---|---|
| 独立登录 / 退出 | 拓竹云、闪铸云、快造云各自登录、各自退出，互不影响（对齐官方 App 的退出体验） |
| 登录态本地保存 | 启动后自动恢复；账号令牌只保存在本机配置目录，不上传 |
| 头像 / 昵称回显 | 登录成功后首页账号区显示厂商头像、昵称、设备数量，并带状态指示 |
| 统一登录面板 | 首页账号区并列四家（含 Orca Cloud），点按展开对应登录面板 |

### 2. 统一设备页

- 拓竹、闪铸、快造的设备**平铺在同一列表**，不做品牌分类；
- 单一设备选择器即可切换任意机器，切换不闪屏；
- 选中设备后展示该品牌能提供的状态信息（温度、任务、耗材等，按厂商接口能力不同而异）；
- 设备行与厂商模块解耦，新增厂商只需实现一个 CloudModule。

### 3. 云控制与在线模型

- **拓竹**：云状态、局域网控制、打印任务下发；
- **闪铸**：闪铸云设备列表与状态、任务下发（AD5X 实测）；
- **快造**：通过官方云工作区查看 / 控制 U1；
- **在线模型库**：内嵌 MakerWorld、快造工坊、闪铸工坊，登录拓竹云后 MakerWorld 自动登录；
  页面内「下载并打开」直接把 3MF 拉进切片器，无需再手动导入。

### 4. 机型 / 耗材预设

从各厂商官方切片器迁移的机型与耗材预设，包含 Bambu Lab（含 P3C 等新机型）、
Snapmaker U1、FlashForge AD5X 等；可在预设管理里自由增删，不做强制分类。

### 5. 工程向改动

- 云厂商模块化：`Core`（注册表 / 设备行 / 模块接口）+ `Providers/<厂商>`（模块 + 界面面板）；
- 启动与运行优化：隐藏页延迟渲染、模型库增量渲染、云登录状态去抖、云刷新合并；
- 稳定性：WebKit 子进程崩溃自恢复、启动阶段 BBL 网络插件阻塞诊断与超时兜底。

## 支持矩阵

> 以 **Linux** 构建实测为准；能力随厂商固件与账号状态变化，标注 ✅ 表示本机实测通过。

| 能力 | 拓竹 Bambu Lab | 闪铸 FlashForge | 快造 Snapmaker |
|---|---|---|---|
| 厂商云登录 / 退出 | ✅ | ✅ | ✅ |
| 账号信息回显（头像 / 昵称） | ✅ | ✅ | ✅ |
| 云设备列表 | ✅ | ✅ | ✅ |
| 设备状态监控 | ✅ | ✅ | ⚠️ 部分 |
| 云端任务下发 | ✅ | ✅ AD5X | ⚠️ 开发中 |
| 局域网控制 | ✅ | ✅ | ⚠️ |
| 在线模型库 | ✅ MakerWorld | ✅ 闪铸工坊 | ✅ 快造工坊 |
| 模型库「下载并打开」 | ✅ | ✅ | ✅ |

## 快速开始

### 依赖

Linux（Arch / Debian / Ubuntu）需要：`cmake ≥ 3.13`、`ninja`、`gcc/clang`、`boost`、`wxWidgets 3.0+`、
`openssl`、`curl`、`tbb`、`eigen`、`glew`、`glu`、`gtk3`、`libsoup`、`webkit2gtk`、`python3`。
完整依赖清单见上游 [How to build](https://www.orcaslicer.com/wiki/how_to_build)。

### 编译

```bash
git clone https://github.com/chenshifanjian/InkBlade-Slicer.git
cd InkBlade-Slicer
git checkout team/multicloud

./build_linux.sh -u                 # 首次：安装系统依赖（需要 sudo）
./build_linux.sh -dsi -j "$(nproc)" # 编依赖 + 切片器 + AppImage
# 依赖已编过时，只编切片器：
# ./build_linux.sh -si -j "$(nproc)"
# 产物：build/src/Release/orca-slicer
```

### 运行

```bash
./build/src/Release/orca-slicer
```

首次启动建议在首页完成三家云的登录，再进入设备页查看设备。

### 厂商网络插件（非自由组件）

与上游一致，拓竹网络插件（`libbambu_networking_*.so`）属于厂商非自由组件，**本仓库不附带**，
需自行从官方渠道获取并放入运行时配置目录的 `plugins/` 下。闪铸、快造的云访问由本项目的
云端模块（`src/slic3r/Utils/*Cloud*Agent*`）与 `multicloud/` 中的实现完成。

## 多云端架构

```
src/slic3r/Cloud/
├── Core/                      # 与厂商无关的框架
│   ├── CloudModule.hpp        # 模块接口：登录/登出/设备/状态/下发
│   ├── CloudModuleRegistry    # 模块注册表
│   └── DeviceRow.hpp          # 统一设备行模型
├── Providers/
│   ├── Bambu/                 # 拓竹模块 + 账号面板 + MakerWorld
│   ├── Flashforge/            # 闪铸模块 + 账号面板 + 闪铸工坊
│   └── Snapmaker/             # 快造模块 + 账号面板 + 快造工坊
└── README.md                  # 模块契约与接入说明

multicloud/                    # Python 侧启动器、云面板、探针与校验脚本
resources/web/homepage/        # 首页账号区与设备选择器（JS/HTML）
resources/web/{flashlibrary,snaplibrary}/   # 闪铸 / 快造 工坊内嵌页
```

设计原则：**界面统一、底层独立**。厂商差异被限制在各自的 Provider 内，设备页只消费统一设备行。

## 目录结构

```
CMakeLists.txt / build_linux.sh   构建入口
src/slic3r/GUI/                   主界面（含首页账号区、设备页、WebView 对话框）
src/slic3r/Cloud/                 多云模块框架与各厂商模块
src/slic3r/Utils/                 云 Agent、设备代理
multicloud/                       启动脚本、云控制面板、自动化校验
resources/web/                    首页、在线模型库页面
deps / deps_src                   第三方依赖
```

## 从上游同步

```bash
git remote add upstream https://github.com/OrcaSlicer/OrcaSlicer.git
git fetch upstream
git merge upstream/main          # 或 rebase
```

已知冲突点：

- `CMakeLists.txt` 中的云模块/UI 源文件是**显式列表**，上游新增文件需要补进来；
- 云端相关头文件在 `src/slic3r/Utils/CMakeLists.txt` 中同样需要登记；
- 预设迁移脚本 `scripts/stage_*_machines.py` 依赖厂商切片器安装目录，仅开发机可用。

## 已知限制

- 目前仅 **Linux** 构建验证；Windows / macOS 尚未适配打包。
- 快造云的「任务下发」未完全打通；快造设备状态以官方云工作区为准。
- 厂商云接口不公开，官方更新可能导致登录或设备接口变动，需要同步调整。
- 登录态有效期由厂商决定，长连接场景下可能被官方服务器要求重新登录。
- 本项目不附带任何厂商闭源组件，也不提供绕过厂商授权的方式。

## 许可证与致谢

- **InkBlade Slicer** 依据 [GNU AGPL-3.0](LICENSE.txt) 发布；衍生自 OrcaSlicer，同样受 AGPL-3.0 约束。
- 上游：[OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer)（AGPL-3.0）；
  其历史可上溯至 [Bambu Studio](https://github.com/bambulab/BambuStudio)、
  [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer) 与 [Slic3r](https://github.com/Slic3r/Slic3r)。
- Bambu 网络插件基于 Bambu Lab 的非自由库，属可选组件，本仓库不包含。
- OrcaSlicer 的 Logo 由社区成员 Justin Levine 设计；InkBlade Slicer 的 Logo 由「墨刃工坊」设计。

**免责声明**：本项目与 OrcaSlicer 官方、Bambu Lab、Snapmaker、FlashForge 均无关联，也不是官方产品。
使用本项目登录厂商云、下发打印任务所产生的账号与设备风险由使用者自行承担。
