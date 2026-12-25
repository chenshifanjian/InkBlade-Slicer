# 闪铸云 AD5X 控制

## 结论
闪铸云账号登录后可通过本地控制页直接操作 AD5X。软件启动时 `FlashforgeCloudServiceAgent::start()` 会拉起 `multicloud/flash_control.py`；该进程只监听 `127.0.0.1`，写入 `flash_control.json`。`FlashforgeCloudModule::open_url()` 读取这个 URL，左侧设备面板选中 AD5X 后，右侧内嵌该控制页，而不是独立弹窗。

## 架构
- `multicloud/vendor/ffcloud`：离线打包的 `ffcloud` 客户端（云 API + FlashNetwork SDK MQTT 命令）。
- `multicloud/flash_control.py`：本地 HTTP 控制服务，状态读取和命令白名单。
- `src/slic3r/Cloud/Providers/Flashforge/FlashforgeCloudModule.hpp`：设备入口，`open_url()` 指向本地控制页。
- `src/slic3r/Utils/FlashforgeCloudServiceAgent.cpp`：进程启动时拉起服务，并用 `flash_control.lock` 防重复。

## 控制命令
当前白名单：`pause`、`resume`、`cancel`、`light_on`、`light_off`。
灯命令实际发送的是 `open` / `close`（AD5X 协议），不是 `on` / `off`。
状态字段映射：`nozzleTemps[0]`、`platformCurTemperature`、`progress`、`jobID`、`light`。

## 验证记录
- `flash_control.py --status` 成功读取到设备 `AD5X`，状态 `ready`，在线。
- `light_off` 后 `detail.light` 从 `open` 变为 `close`。
- `light_on` 后恢复 `open`。
- `pause`/`resume`/`cancel` 依赖当前存在打印任务，已做无任务拦截，未在真实打印任务上验证。
- 服务已随主程序重启并正常写入 `flash_control.json`。

## 后续
- 可增加温度、风扇、断点续打等命令，必须逐一验证 AD5X 协议。
- 若账号下有多台 AD5X，目前默认取第一台或名字含 `AD5X` 的第一台，需要加设备选择。
- 控制页目前不直接发起打印任务，只做状态和任务控制。