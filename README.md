# P4-CAN Universal v3.35.3 · Custom Fork (Based on AMEN Build)

**English** | [中文说明](#p4-can-universal-v3353--amen-定制版)

> ### 本 Fork 定制增强功能（0xYu4n / 16MB ESP32-P4 适配 · 最新发版：[GitHub Releases](https://github.com/0xYu4n/P4-CAN-Universal-v3.35.3/releases)）
>
> - **固件简短版本号 + OTA 刷写安全自检**：固件版本号统一带简短定制后缀（如 `v3.35.3-c17`），首页与设置页直接可见；「设置 → 固件更新」页面内置发版地址与一键复制，且前后端双重校验固件文件大小（禁止 `< 1 MB` 残缺包与 `> 3 MB` 全量包误刷）与 ESP32 镜像头魔数 `0xE9`，未通过直接拦截、不中断 CAN、不切换启动分区。
> - **高速 EAP 三挡模式（首页 + 辅助驾驶双入口）+ P 挡顶灯盲操**：
>   - 位于 **「首页 → 快捷开关」第一行** 与 **「设置 → 辅助驾驶」第一行**，提供 **关闭（纯原厂）/ 本次临时（不写 NVS，断电自动关闭）/ 每次上电自动（持久化至 NVS）** 三挡切换，并与「服务模式」底层 `bannedCar` / `tlsscRestore` / `chinaRestore` / `eapNr` 联动。「本次临时」由独立覆盖层实现（`eap_session_pure.h`），期间修改任何其它设置都不会把临时状态写进 NVS，也不会把临时 EAP 关掉；断电后一定回到关闭。
>   - 支持 **P 挡长按左侧（主驾）顶灯 3 秒**（BODY `0x3E2` Byte 1 Bit 6）盲操切换「本次临时」EAP；**P 挡长按右侧（副驾）顶灯 3 秒**（`0x3E2` Byte 1 Bit 7）切换「每次上电自动」EAP（写 NVS，断电保持）。两侧都有双闪提示（闪 2 下 = 开启，闪 1 下 = 关闭）。
>   - **冷启动极速抢帧与抢帧让锁**：移除冷启动空等、延后 Wi-Fi/BLE 协处理器初始化至 CAN 与 `feifanEapNrTask`（优先级 3 / 15ms 抢跑）就绪之后，并接实 `P4_TLSSC_NR_PRIORITY_YIELD` 在唤醒黄金窗口让灯光/座椅任务让出 TX 锁，消除 `TX-busy`。
> - **滚轮换挡独立双开关（适配焕新款上 D 下 R 直觉）**：位于「设置 → 驾驶·车身 → 底盘与动力扩展」，拆分为 **「滚轮向上切 D 档（`q1g`）」** 与 **「滚轮向下切 R 档（`q1h`）」** 两个完全独立的 NVS 持久化开关（支持 `0x229` 与焕新款 `0x678`，关闭任一方向时该方向完全忽略绝不发帧）。**安全条件**（`scroll_gear_pure.h`）：车速为 0 + 踩住刹车（`0x145` ESP_driverBrakeApply，与 SmartShift 同源）+ 挡位/车速/刹车数据 500 ms 内新鲜 + AP 未接管 + 滚轮动作 400 ms 内，任一不满足即丢弃本次滚动；拒绝原因见 `/api/feifan/config` 的 `gearBlock`。
> - **AP 灯光联动（c17）** 在「功能 → 灯光」选择后雾灯的 AP 联动常亮或脉冲，退出 AP、状态过期或关闭设置后释放模块请求。手动前雾灯和倒车照明独立控制。开启 AP 强制远光后，AP 内前推拨杆或按远光键切换常亮，再操作一次关闭。AP 内暂停双按、三连拉和长按爆闪手势。
> - **脉冲喇叭（c19）** 在「功能 → 灯光」开启，默认关闭。短按不足 1 秒保持原厂鸣笛。连续按满 1 秒后，继续按住会按停 120 毫秒、响 100 毫秒的节奏循环，行车中同样生效。松手、按键信号中断 600 毫秒或接管达到 10 秒时停止脉冲。触发上限后需松手才能再次启动。网页「测试脉冲」独立运行 2 秒。
> - **设置页精简视图 + 一键展开**：默认隐藏次要/调试项（如 S3XY 按键、CAN GPIO、视觉限速等），在「设置 → 功能模块」顶部提供 **「显示全部功能」** 开关，随时切换精简/完整模式。
> - **自动双闪（c19）** 在「功能 → 灯光」分别设置开门、倒车和急刹双闪。新增开门双闪和转向联动默认关闭，升级会保留原有设置。
>   - **开门双闪** 任一侧门打开或未关严就请求双闪，直到全部侧门关好。只看四扇侧门，前后备厢、充电口不触发。左右侧信号分别计时，超过 1 秒未更新就停止使用该侧信号。若同时启用倒车双闪，关门后仍在倒挡会继续闪。
>   - **打转向取消双闪** 可设为关闭、模式 1 或模式 2。关闭时不联动。开启后识别拨杆、方向盘转向键或单侧转向灯反馈。仅作用于模块自动开启的开门和倒车双闪。原车手动双闪请用原车开关控制。急刹警示及 EAP 确认闪烁独立工作。
>   - **模式 1 · 本次取消** 左转或右转时取消当时生效的自动双闪，结束转向也不再恢复。全部侧门关好后再开门、退出倒挡再挂入，分别算作新事件。
>   - **模式 2 · 转向后恢复** 转向时暂停。灯光反馈连续 1.2 秒显示左右转向灯和双闪全灭后，仅恢复仍有效的开门或倒车请求。若转向过程中已关好车门并退出倒挡，就不会再闪。短暂灭灯或反馈中断不能触发恢复。
>   - **急刹双闪** D 挡车速达到 30 km/h 时急刹，警示保持 3 秒。倒车双闪退出 R 挡后有约 250 毫秒防抖时间。
> - **离车泊入（实验，仅限台架）** 开启后 120 秒自动关闭。按钮灰色时查看「车辆状态」，可区分 P 挡、挡位过期、辅助驾驶状态过期、车机请求帧缺失及只听模式。待命时「退出待命」只关闭模块。开始或中止提示只反映请求发送情况，不能确认车机是否接管或车辆是否停稳。请勿离车测试或依赖网页停车。
> - **驻车与座椅占位** 在 P 挡或挡位信号超过 800 毫秒未更新时，座椅占位保持和离车泊入均暂停重放。此项用于排除对原车驻车功能的潜在干扰。空调保持仍由车机控制，实际效果尚待验证。
> - **多挡动能回收调节**：通过 `0x334` 支持 **原厂 / 0%（纯滑行，实发 raw=1，与上游实车验证的 MINIMAL 一致）/ 25% / 50% / 75% / 100%** 多挡回收力度调节（NVS 持久化，AP 期间自动让位给 AP 策略）。
> - **地板油自动切运动（Kickdown）**：仅在车辆当前为舒适（Chill）加速模式时生效：深踩油门超过阈值（75%–90%，默认 85%，80 ms 防抖）自动瞬切运动/狂暴模式，松油门（< 50%）持续 4 秒后自动恢复舒适模式。
> - **0–100 km/h 零百计时器 + 实时电机功率表**：纯只读被动监听（`0x266` 后电机、`0x2E5` 前电机、`0x132` 高压电池总功率 + 车速），停稳自动待命、起步自动记录 0–60 / 0–100 km/h 与历史最佳及峰值功率（不因重新起步清除上次成绩），零总线注入风险。
> - **GitHub Actions 云端自动编译**：推送至 `main` 自动运行宿主机单测并编译 **ESP32-P4（postv3 / 16MB Flash，`app3M_fat9M_16MB`）** 固件，同时产出 **OTA 升级包**（`P4-CAN-Universal-v3.35.3-OTA.bin`，16MB / 32MB 板通用）与 **全量线刷包**：16MB 板用 `P4-CAN-Universal-v3.35.3-FULL-16M.merged.bin`，32MB 板用 `P4-CAN-Universal-v3.35.3-FULL-32M.merged.bin`（均从 `0x0` 写入；两者分区布局相同，都是 `app3M_fat9M_16MB`）。

A customized fork of **P4-CAN Universal v3.35.3** by [@06066060606060](https://github.com/06066060606060), running on an **ESP32-P4 + C6 / C5** board with **3 × SN65HVD230** CAN transceivers, for Tesla Model 3 / Model Y (legacy and Juniper / Highland) and Model Y L.

The dashboard is a bilingual single-page web app embedded in the firmware (`dashboard_source.html`, gzip-compressed into flash) with live English / 中文 switching. Connect your phone to the board's Wi-Fi access point to open it.

- Main upstream: [06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock) (GPL-3.0)
- Releases: see [Releases](https://github.com/AmenYang/P4-CAN-Universal-v3.35.3/releases) — `-OTA.bin` for the web updater, `-FULL-16M.bin` / `-FULL-32M.bin` for USB/esptool (both written at `0x0`)
- Offline UI preview: open [dashboard_demo.html](dashboard_demo.html) directly in a browser (uses mocked telemetry, no vehicle or hardware required)

## Release Channels · 发布通道

| Channel | Branch | Version | Release 标记 |
| --- | --- | --- | --- |
| **Stable 正式版** | `main` | `v3.35.3-stable.N` | Latest |
| **Beta 测试版** | `amen` | `v3.35.3-amen.N` | Pre-release |

- 正式版按 flash 容量出两套全片包（`-FULL-16M` / `-FULL-32M`），网页 OTA 包一份通用：分区布局两块板完全一致，OTA 只写 app 分区，与 flash 容量无关。
- `16M` 包的 bootloader 头声明 16 MB、分区表边界 `0x1000000`，16 MB 板刚好放下，32 MB 板也能刷（只按 16 MB 用）；`32M` 包声明 32 MB，用于保留 32 MB 芯片的完整识别。
- 同一条发布同时支持 **ESP32-P4 + ESP32-C6** 与 **ESP32-P4 + ESP32-C5**：主机侧 esp_hosted 对两种从机没有功能差异（`sdio_reg.h` 中 C6/C5/C61 共用同一组 SDIO 中断号；C5 专属的只有从机 OTA 的芯片 ID，本固件不走到那一步）。前提是从机模组已烧入与主机协议版本匹配的 esp_hosted 从机固件，SDIO 走 `18/19/14–17/54` 布局。

## Recent Highlights (`v3.35.3-amen.14`)

- **Wi-Fi AP & Cellular Coexistence**: In pure AP mode (or when Wi-Fi uplink relay is disconnected), the AP DHCP server omits default gateway and DNS options so phones keep 4G/5G cellular internet while accessing `192.168.4.1`; gateway and upstream DNS are offered only when NAPT uplink is active.
- **UI & Diagnostics**: Keep native English bus names (`BODY` / `CHASSIS` / `PARTY`); remove unsupported TPMS UI/endpoints; add `resetReason` hardware reset reason to `/api/system/stats`; include CAN GPIO auto-scan crosstalk pull-up and full-match validation.
- **Driver Assist & Lighting Safety**: `0x370` torque safety backoff on `0x399` takeover; frame-following lighting injection (`lighting/`) with manual front-fog toggle, front-fog follow strobe, and continuous rear-fog strobe gesture; dedicated task-notify preemption for TLSSC no-reboot.

## Upstream Projects & Acknowledgements

Roughly 95% of this firmware is other people's work. **All CAN protocol decoding, vehicle profiles, the injection framework, S3XY BLE, battery preheating, and the dashboard skeleton come from upstream.**

| Project | Author | Used for | License |
| --- | --- | --- | --- |
| [P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock) `v3.35.3` | [@06066060606060](https://github.com/06066060606060) | **Main upstream**: 3-bus CAN framework, vehicle profiles, R79/0x3FD injection, TLSSC, AP features, lighting module, dashboard skeleton | GPL-3.0 |
| [P4Can-automatic-shifting](https://github.com/kl79613/P4Can-automatic-shifting) `f3a16437` | [@kl79613](https://github.com/kl79613) | SmartShift automatic gear selection (`automatic_shift/`) | See upstream repo |
| [P4can-universal-noreboot-plus](https://github.com/VictorHall6055/P4can-universal-noreboot-plus) | [@VictorHall6055](https://github.com/VictorHall6055) | Task-notify preemption architecture for TLSSC no-reboot and wireless/C5/C6 runtime optimizations | See upstream repo |
| [espressif/esp-idf](https://github.com/espressif/esp-idf) `v5.5.5` → `9fd7cb7` | Espressif | ECC fix in `third_party/tinycrypt/` ([issue #19002](https://github.com/espressif/esp-idf/issues/19002)) | Apache-2.0 |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) `3.3.12` | Espressif | Toolchain and `esp32p4` board package | LGPL-2.1 / Apache-2.0 |

If you find this useful, please star / support the upstream projects first:
- Upstream sponsorship: <https://tesla-mods.fkey.id/> · [PayPal](https://www.paypal.com/donate/?hosted_button_id=Q2YMMMJYTAPJE) · [Buy Me a Coffee](https://www.buymeacoffee.com/xbmod)
- Upstream Discord: <https://discord.gg/euPbYG8Npc>

## Changes vs Upstream

- **Top-down Vehicle Home Card & BMS Telemetry**: `#carHero` uses top-down real vehicle renders supporting multiple models (`Model Y L` / `Y Juniper` / `Y Legacy` / `3 Highland` / `3 Legacy`) and multiple wheel/tire setups, with live closure (`0x102` / `0x103` / `0x2E1` / `0x25D`), exterior light (`0x3F5`), steering angle (`0x129`), and mirror-fold readouts, plus HV BMS telemetry (`0x292` / `0x33A`) and symmetrical `CAN` / `R79` status cards.
- **Lighting Bus Safety (`lighting/`)**: Uses a frame-following token window (`LIGHTING_FOLLOW_WINDOW_MS = 40u`) with `0x273` echo filtering and 3-failure fault fuse back to `IDLE`, avoiding bus contention and head-unit reboots.
- **Bilingual Settings UI**: Grouped list layout with appearance (`FOLLOW PHONE` / `LIGHT` / `DARK`), refresh rate (`250` / `500` / `1000 ms`), and instant EN/ZH switching.

## Hardware & Default Wiring

| Physical bus | Controller | Default TX | Default RX |
| --- | --- | --- | --- |
| CAN 1 `BODY` | TWAI 0 | GPIO4 | GPIO5 |
| CAN 2 `CHASSIS` | TWAI 1 | GPIO26 | GPIO27 |
| CAN 3 `PARTY` | TWAI 2 | GPIO2 | GPIO3 |

- Board: ESP32-P4 + C6 (32 MB flash), three SN65HVD230 CAN transceivers.
- GPIO pins can be edited or auto-scanned on the "CAN GPIO" page (reboot required; factory reset restores defaults).

## Build

Arduino-ESP32 `3.3.12`, FQBN:

```text
esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio
```

```bash
python tools/build_dashboard.py     # dashboard_source.html -> index_html.h (gzip)
python tools/build_demo.py          # dashboard_source.html -> dashboard_demo.html
arduino-cli compile --fqbn "esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio" --output-dir build_out .
```

Current `v3.35.3-amen.14` output: Sketch `1,919,198 B` (40%), OTA binary `1,919,904 B`.

## Flash

- **OTA (recommended)** — connect to the board AP (`192.168.4.1`) and upload `P4-CAN-Universal-v3.35.3-OTA.bin` via the Web UI or:

```bash
curl -H "Expect:" -F "firmware=@P4-CAN-Universal-v3.35.3-OTA.bin" http://192.168.4.1/update
```

- **USB / esptool** — write the 32 MB full image at `0x0`:

```bash
esptool.py --chip esp32p4 -p COM5 write_flash 0x0 P4-CAN-Universal-v3.35.3-FULL-32M.bin
```

> The board is powered from the vehicle and shuts down when the car sleeps; wake the vehicle before OTA.

## Disclaimer & License

Experimental personal-vehicle tool that modifies CAN frames on vehicle buses. Use at your own risk; validate on a bench before road use. Maintained by AMEN and not affiliated with upstream authors. Licensed under **GNU GPL v3 or later** (`LICENSE`).

---

# P4-CAN Universal v3.35.3 · AMEN 定制版

基于**上游 P4-CAN Universal v3.35.3** 的定制分支，运行在 **ESP32-P4 + C6 + 3 × SN65HVD230** 三路 CAN 一体板上，服务于 Tesla Model 3 / Model Y（老款与焕新版）及 Model Y L。

面板是内嵌在固件里的单页双语 Web 应用（`dashboard_source.html` 经 gzip 后写入 flash），支持中文 / English 实时切换，手机连上板子热点即可打开。

- 上游主项目：[06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock)（GPL-3.0）
- 最新发布（`v3.35.3-amen.14`）：`P4-CAN-Universal-v3.35.3-OTA.bin` 用于 OTA；`P4-CAN-Universal-v3.35.3-FULL-32M.bin`（32 MB 整片镜像，从 `0x0` 写入）用于 USB 线刷
- 本地离线预览：仓库根目录提供 [dashboard_demo.html](dashboard_demo.html)，下载后可直接用浏览器双击打开预览最新版界面（内置模拟数据，无需连接硬件）

## 最近更新（截至 `v3.35.3-amen.14`）

- **Wi-Fi 热点与蜂窝网络共存**：纯 AP 热点（未连接上游 Wi-Fi 中继时）不再下发默认网关与 DNS，手机连上板子热点查看看板时可继续正常使用 4G/5G 蜂窝网络上网；仅当上游中继连通并启用 NAPT 后恢复下发网关与上游 DNS。
- **界面与诊断优化**：前端 `BODY` / `CHASSIS` / `PARTY` 总线名称保持原始英文显示；移除未适配的 TPMS 模块与首页胎压显示；`/api/system/stats` 新增 `resetReason` 硬件复位原因字段；包含 CAN GPIO 自动扫描抗串扰上拉与全匹配校验。
- **驾驶辅助与灯光安全**：`0x399` 接管时 `0x370` 扭矩注入安全退避；跟帧限流灯光逻辑（`lighting/`），新增前雾灯手动开关、前雾灯跟随爆闪与后雾灯手势持续爆闪；TLSSC 免重启独立高优任务抢占。

## 上游项目与致谢

这个固件 95% 的工作来自上游与开源社区。本分支仅在此基础上做了定制与修复，**核心 CAN 协议解析、车辆档案、注入框架、S3XY BLE、电池预热及面板骨架均来自上游**。

| 项目 | 作者 | 用途 | 许可 |
| --- | --- | --- | --- |
| [P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock) `v3.35.3` | [@06066060606060](https://github.com/06066060606060) | **主上游**：三路 CAN 框架、车辆档案、R79/0x3FD 注入、TLSSC、AP 相关功能、灯光模块、Web 面板骨架 | GPL-3.0 |
| [P4Can-automatic-shifting](https://github.com/kl79613/P4Can-automatic-shifting) `f3a16437` | [@kl79613](https://github.com/kl79613) | SmartShift 自动换挡（`automatic_shift/`） | 见上游仓库 |
| [P4can-universal-noreboot-plus](https://github.com/VictorHall6055/P4can-universal-noreboot-plus) | [@VictorHall6055](https://github.com/VictorHall6055) | 独立任务通知即时抢占的 TLSSC 免重启思路、无线与 C5/C6 运行时优化参考 | 见上游仓库 |
| [espressif/esp-idf](https://github.com/espressif/esp-idf) `v5.5.5` → `9fd7cb7` | Espressif | `third_party/tinycrypt/` 的 ECC 修复（对应 [issue #19002](https://github.com/espressif/esp-idf/issues/19002)） | Apache-2.0 |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) `3.3.12` | Espressif | 编译工具链与 `esp32p4` board 定义 | LGPL-2.1 / Apache-2.0 |

如果这个项目对你有帮助，请优先给上游项目点 star / 支持：
- 上游赞助页：<https://tesla-mods.fkey.id/> ・ [PayPal](https://www.paypal.com/donate/?hosted_button_id=Q2YMMMJYTAPJE) ・ [Buy Me a Coffee](https://www.buymeacoffee.com/xbmod)
- 上游 Discord：<https://discord.gg/euPbYG8Npc>

## 与上游的主要差异

**首页实车状态与 BMS 遥测**

- 首页车辆卡片 `#carHero` 采用实拍俯视角度车图，支持多车型（Model Y L / Y Juniper / Y 老款 / Model 3 焕新版 / Model 3 老款）与多轮毂/轮胎规格设定；实时联动门盖开合（`0x102` / `0x103` / `0x2E1` / `0x25D`）、外灯（`0x3F5`）、方向盘转角（`0x129`）与后视镜折叠，集成高压 BMS 遥测（`0x292` / `0x33A` 等），底部配备单行平铺状态胶囊与两栏对称 `CAN` / `R79` 状态。

**灯光总线安全修复（`lighting/`）**

- 采用跟帧令牌窗口（`LIGHTING_FOLLOW_WINDOW_MS = 40u`），结合 `0x273` 回显过滤与连续发送失败 ≥ 3 次自动熔断回 `IDLE`，避免抢总线引发 BIT 错误导致车机重启。

**双语设置界面**

- 设置页采用分组列表风格，支持外观（跟随系统 / 浅色 / 深色）、刷新间隔（250 / 500 / 1000 ms）以及中文 / English 实时切换。

## 硬件与默认接线

| 物理总线 | 控制器 | 默认 TX | 默认 RX |
| --- | --- | --- | --- |
| CAN 1 `BODY` | TWAI 0 | GPIO4 | GPIO5 |
| CAN 2 `CHASSIS` | TWAI 1 | GPIO26 | GPIO27 |
| CAN 3 `PARTY` | TWAI 2 | GPIO2 | GPIO3 |

- 板子：ESP32-P4 + C6（32 MB flash），三路 SN65HVD230。
- GPIO 引脚可在面板「CAN GPIO」页修改或自动扫描，保存后重启生效；恢复出厂设置会清除自定义引脚映射。

## 编译

使用 Arduino-ESP32 3.3.12，本仓库 FQBN：

```text
esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio
```

```bash
python tools/build_dashboard.py     # dashboard_source.html -> index_html.h (gzip)
python tools/build_demo.py          # dashboard_source.html -> dashboard_demo.html
arduino-cli compile --fqbn "esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio" --output-dir build_out .
```

当前版本（`v3.35.3-amen.14`）编译输出：Sketch 1,919,198 B（40%），OTA 应用镜像 1,919,904 B。

## 刷写

**OTA（推荐）**：连上设备热点（`192.168.4.1`）后可在网页端上传 `P4-CAN-Universal-v3.35.3-OTA.bin`，或使用命令行：

```bash
curl -H "Expect:" -F "firmware=@P4-CAN-Universal-v3.35.3-OTA.bin" http://192.168.4.1/update
```

**USB / esptool**：整片镜像从 `0x0` 写入：

```bash
esptool.py --chip esp32p4 -p COM5 write_flash 0x0 P4-CAN-Universal-v3.35.3-FULL-32M.bin
```

> 板子随车休眠断电。车休眠时 OTA 会失败，请在唤醒状态下推送。

## 免责声明与许可

本项目为个人车辆上的本地实验性工具，改动车辆总线上的普通 CAN 帧，**使用后果自负**；请先在隔离总线的台架环境验证。本分支由 AMEN 维护，与上游作者无隶属关系。基于 **GNU GPL v3 or later**（`LICENSE`）开源，分发衍生作品请保留同一许可与上游溯源记录。
