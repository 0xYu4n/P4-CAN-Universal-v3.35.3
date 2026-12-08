# P4-CAN Universal v3.35.3 · AMEN 定制版

基于**上游 P4-CAN Universal v3.35.3** 的定制分支，运行在 **ESP32-P4 + C6 + 3 × SN65HVD230** 三路 CAN 一体板上，服务于 Tesla Model 3 / Model Y（老款与焕新版）。

面板是内嵌在固件里的单页双语 Web 应用（`dashboard_source.html` 经 gzip 后写入 flash），支持中文 / English 实时切换，手机连上板子热点即可打开。

- 上游主项目：[06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock)（GPL-3.0）
- 最新发布（`v3.35.3-amen.14`）：`P4-CAN-Universal-v3.35.3-OTA.bin` 用于 OTA；`P4-CAN-Universal-v3.35.3-FULL-32M.bin`（32 MB 整片镜像，从 `0x0` 写入）用于 USB 线刷
- 本地离线预览：仓库根目录提供 [dashboard_demo.html](dashboard_demo.html)，下载后可直接用浏览器双击打开预览最新版界面（内置模拟数据，无需连接硬件）

## 最近更新（截至 `v3.35.3-amen.14`）

- **Wi-Fi 热点与蜂窝网络共存**：纯 AP 热点（未连接上游 Wi-Fi 中继时）不再下发默认网关与 DNS，手机连上板子热点查看看板时可继续正常使用 4G/5G 蜂窝网络上网；仅当上游中继连通并启用 NAPT 后恢复下发网关与上游 DNS。
- **界面与诊断优化**：前端 `BODY` / `CHASSIS` / `PARTY` 总线名称保持原始英文显示；移除未适配的 TPMS 模块与首页胎压显示；`/api/system/stats` 新增 `resetReason` 硬件复位原因字段；包含 CAN GPIO 自动扫描抗串扰上拉与全匹配校验。
- **驾驶辅助与灯光安全**：`0x399` 接管时 `0x370` 扭矩注入安全退避；跟帧限流灯光逻辑（`feifan_lighting.h`），新增前雾灯手动开关、前雾灯跟随爆闪与后雾灯手势持续爆闪；TLSSC 免重启独立高优任务抢占。

## 上游项目与致谢

这个固件 95% 的工作来自上游与开源社区。本分支仅在此基础上做了定制与修复，**核心 CAN 协议解析、车辆档案、注入框架、S3XY BLE、电池预热及面板骨架均来自上游**。

| 项目 | 作者 | 用途 | 许可 |
| --- | --- | --- | --- |
| [P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock) `v3.35.3` | [@06066060606060](https://github.com/06066060606060) | **主上游**：三路 CAN 框架、车辆档案、R79/0x3FD 注入、TLSSC、AP 相关功能、灯光模块、Web 面板骨架 | GPL-3.0 |
| [P4Can-automatic-shifting](https://github.com/kl79613/P4Can-automatic-shifting) `f3a16437` | [@kl79613](https://github.com/kl79613) | SmartShift 自动换挡：`gear_shift_pure.h`、`gear_shift_policy_pure.h`、`gear_hint_v12_live_pure.h`、`gear_hint_display_runtime.h` | 见上游仓库 |
| [P4can-universal-noreboot-plus](https://github.com/VictorHall6055/P4can-universal-noreboot-plus) | [@VictorHall6055](https://github.com/VictorHall6055) | 独立任务通知即时抢占的 TLSSC 免重启思路（`tlssc_norestart.h`）、无线与 C5/C6 运行时优化参考 | 见上游仓库 |
| [espressif/esp-idf](https://github.com/espressif/esp-idf) `v5.5.5` → `9fd7cb7` | Espressif | `third_party/tinycrypt/` 的 ECC 修复（对应 [issue #19002](https://github.com/espressif/esp-idf/issues/19002)） | Apache-2.0 |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) `3.3.12` | Espressif | 编译工具链与 `esp32p4` board 定义 | LGPL-2.1 / Apache-2.0 |

如果这个项目对你有帮助，请优先给上游项目点 star / 支持：
- 上游赞助页：<https://tesla-mods.fkey.id/> ・ [PayPal](https://www.paypal.com/donate/?hosted_button_id=Q2YMMMJYTAPJE) ・ [Buy Me a Coffee](https://www.buymeacoffee.com/xbmod)
- 上游 Discord：<https://discord.gg/euPbYG8Npc>

## 与上游的主要差异

**首页实车状态与 BMS 遥测**

- 首页车辆卡片 `#carHero` 采用实拍俯视角度车图，支持多车型（Model Y L / Y Juniper / Y 老款 / Model 3 焕新版 / Model 3 老款）与多轮毂/轮胎规格设定；实时联动门盖开合（`0x102` / `0x103` / `0x2E1` / `0x25D`）、外灯（`0x3F5`）、方向盘转角（`0x129`）与后视镜折叠，集成高压 BMS 遥测（`0x292` / `0x33A` 等），底部配备单行平铺状态胶囊与两栏对称 `CAN` / `R79` 状态。

**灯光总线安全修复（`feifan_lighting.h`）**

- `LIGHTING_FOLLOW_WINDOW_MS = 40u`：所有灯光注入改为「收到原厂帧才配发一次令牌」（`stalkToken` / `vehicleToken` / `bodyToken`），避免盲目抢总线触发 BIT 错误导致车机重启。
- 增加 `0x273` 回显过滤，连续发送失败 ≥ 3 次自动熔断回 `IDLE`；`0x3E9` 改为跟帧限流。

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

修改前端后先重新生成内嵌页面与离线预览，再编译：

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

## 免责声明

本项目为个人车辆上的本地实验性工具，改动的是车辆总线上的普通 CAN 帧。部分功能与 Tesla 的服务条款及当地法规存在冲突风险，**使用后果自负**；不当发帧可能造成车机异常或功能受限。请先在隔离总线的台架环境验证，再决定是否上车。

本分支由 AMEN 维护，与上游作者无隶属关系；上游不对本分支的任何改动负责。

## 许可

GNU GPL v3 or later（`LICENSE`），与上游一致。分发本固件或其衍生作品时请保留同一许可，并保留上游版权声明与各模块溯源记录。
