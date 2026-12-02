# P4-CAN Universal v3.35.3 · AMEN Build

**English** | [中文说明](#p4-can-universal-v3353--amen-定制版)

A customized fork of **P4-CAN Universal v3.35.3** by [@06066060606060](https://github.com/06066060606060), running on an **ESP32-P4 + C6** board with **3 × SN65HVD230** CAN transceivers, for Tesla Model 3 / Model Y (legacy and Juniper).

The dashboard is a single-page web app embedded in the firmware (gzip-compressed into flash). Open it from a phone connected to the board's access point.

- Upstream: [06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock) (GPL-3.0)
- Releases (latest tag `v3.35.3-amen.4`): `P4-CAN-Universal-v3.35.3.ino.bin` for OTA, `P4-CAN-Universal-v3.35.3.ino.merged.bin` (32 MB, full flash image, flash at `0x0`) for USB/esptool

## Screenshots

<p align="left">
  <img src="docs/screenshots/home.png" width="330" alt="Dashboard home: vehicle card, uptime since this wake, gear, Autopilot state, BMS ring, bus state">
  <img src="docs/screenshots/service_mode_tlssc.png" width="330" alt="Maintenance mode: banned vehicle, TLSSC restore, TLSSC anti-restart, sparse lease switch with live counters">
</p>

Left: the home / status page. Vehicle card top-left carries the uptime of *this* wake (`已上电 · 1h 38m`, straight from the board's `uptimeS` — the board is fed off the car's 12 V, so a power cut zeroes it), gear, Autopilot and NOA state, the BMS ring decoded live from `0x292` / `0x33A`, three-bus health and injection counters.

Right: Maintenance mode — 被封车辆 / TLSSC 恢复 / TLSSC 免重启, and the **稀疏租约模式** switch this build adds. The grey line under the switches is live: frames replayed, failures, yields, car-side `0x331` count, current lease (120 s / 40 frames), free renewals and the per-cycle frame budget.

Both are real captures from the car-mounted board over its own Wi-Fi (480 pt wide, 2× DPR) — no mock data. The car was parked and awake, which is why gear shows `—`, Autopilot `未激活` and the counters are small.

---

## Upstream projects & acknowledgements

Roughly 95% of this firmware is other people's work. This branch only adds a handful of fixes on top of a project that was already complete. **All CAN protocol decoding, vehicle profiles, the injection framework, S3XY BLE, battery preheating and the dashboard skeleton come from upstream.**

| Project | Author | Used for | License |
| --- | --- | --- | --- |
| [P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock) `v3.35.3` | [@06066060606060](https://github.com/06066060606060) | **Main upstream**: 3-bus CAN framework, vehicle profiles, R79 / 0x3FD injection, TLSSC, all AP-related features, lighting module, dashboard skeleton, zh-CN translation | GPL-3.0 |
| [P4Can-automatic-shifting](https://github.com/kl79613/P4Can-automatic-shifting) `f3a16437` (2026-11-20) | [@kl79613](https://github.com/kl79613) | SmartShift automatic gear selection: `gear_shift_pure.h`, `gear_shift_policy_pure.h`, `gear_hint_v12_live_pure.h`, `gear_hint_display_runtime.h` (core files unmodified — only a TX barrier and config persistence were adapted) | See upstream repo |
| [espressif/esp-idf](https://github.com/espressif/esp-idf) `v5.5.5` → `9fd7cb7` | Espressif | ECC fix in `third_party/tinycrypt/` (see [issue #19002](https://github.com/espressif/esp-idf/issues/19002)); sha256 provenance in `third_party/tinycrypt/UPSTREAM.json` | Apache-2.0 |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) `3.3.12` | Espressif | Toolchain and the `esp32p4` board definition | LGPL-2.1 / Apache-2.0 |

Thanks to the upstream author for publishing the whole Tesla CAN reverse-engineering effort — everything on this board rests on that work. Thanks also to the SmartShift author for writing the shifting logic as portable pure modules, which is what made integration into another firmware possible.

If you find this useful, please star / support the upstream project first:
- Upstream sponsorship: <https://tesla-mods.fkey.id/> · [PayPal](https://www.paypal.com/donate/?hosted_button_id=Q2YMMMJYTAPJE) · [Buy Me a Coffee](https://www.buymeacoffee.com/xbmod)
- Upstream Discord: <https://discord.gg/euPbYG8Npc>

---

## Changes vs upstream

**Home page rebuilt**

- Companion-app style: "Status" heading, pale-green vehicle card (three-quarter view of a legacy Model Y on a transparent background), four tinted metric tiles, battery card, vehicle-state card, row-style quick switches.
- Real BMS data (`feifan_battery.h`): decodes `0x292` (SOCave) and `0x33A` (UI_Range / UI_SOC); `homeFastSnapshotToJson()` in `web_api.h` appends a `battery` object (including `hex292` / `hex33A`) and the frontend renders a ring gauge. Falls back to "0x292/0x33A not received" when the frames are missing.

**Three lighting safety fixes (important)**

The original implementation used SCCM's own `0x249` as a template on the BODY bus, modified bits and re-injected it, and re-claimed `0x273` (the head-unit UI frame) for 40 frames on a 100 ms half-period. On a real car this produced continuous BIT errors (`tx.identifier=585`, `tec=78`, `busErrors=16`, `arbLost=113`) and the head unit rebooted to a black screen.

Fix (`feifan_lighting.h`):

- New `LIGHTING_FOLLOW_WINDOW_MS = 40u`: all three injection points now issue one token per fresh factory frame (`stalkToken` / `vehicleToken` / `bodyToken`) instead of blind re-posting.
- `FfLightingState` gained `stalkRxSeq/stalkTxSeq/vehicleRxSeq/vehicleTxSeq/bodyRxSeq/bodyTxSeq/consecutiveTxFail`.
- `0x273` gained echo filtering; the module self-fuses back to `IDLE` after 3 consecutive TX failures.
- `0x3E9` (AP high-beam assist / dynamic brake light) now follows frames too; the old `>= 20 ms` floor re-post (the actual 50 Hz bus hog) was removed.

Cost: high-beam strobe follows SCCM at ~5 Hz, fog lights follow the head unit at ~1 Hz, high-beam assist at ~10 Hz, dynamic brake light latency ≤ 100 ms.

**Global master kill switch (Experimental page)**

- Every injected frame leaves through two functions, `p4CanSendFrame()` and `p4CanSendB()` in `p4_can.h`. Both reject after their argument checks when the switch is on, count the rejection in `p4CanTxRejected[bus]`, and report `P4_CAN_DIAG_TX(..., ESP_ERR_INVALID_STATE)`.
- Persisted in NVS (namespace `master`, key `kill`); boot prints `MASTER KILL is ON (NVS)`.
- API: `GET/POST /api/features/master` (`?kill=0|1`), deliberately **not** gated by the lab switch.
- Entry point is the first row of the *Experimental* page only ("全部功能总开关"). Home and Settings pages are unchanged.
- Semantics: only CAN transmission is blocked; Wi-Fi, the web UI and diagnostics keep working; TLSSC restore stops as well.

**Wi-Fi uplink reconnect backoff**

The STA used to call `WiFi.begin()` every 15 s after a disconnect, and each call triggered a 2–3 s full-channel scan — roughly 15–20% of radio time spent scanning while driving. Now:

- Failure streak `p4UpFailStreak` is still counted, but it no longer drives the retry interval.
- **Driving (not in P): no scan is ever started.** Each `WiFi.begin()` costs a 2–3 s channel scan, which is useless on the move and drops AP clients.
- **Just shifted into P: 15 s of radio silence for the STA**, so the hotspot is immediately connectable from a phone.
- **Parked, settle elapsed: one attempt every 5 min** (`P4_UP_PARK_RETRY_MS`). The manual connect/scan button (`POST /api/wifi/uplink`, `/api/wifi/uplink/scan`) bypasses all of these gates.
- `/api/wifi/uplink` reports `failStreak / retryMs / parked`.

**TLSSC without a reboot**

`feifan_eap_norestart.h` lays the patched `0x331` DAS configuration on the bus from the first frame after boot, so the head unit recognises it without a restart. Only active with *Banned Vehicle* + *TLSSC Restore* both enabled.

**Dashboard**

- Settings became an iOS-style list: 30 px rounded coloured icon, title, runtime subtitle, chevron, whole row tappable, one card per group (replacing the 4-column grid).
- "Display" card pinned on top: appearance (system / light / dark) and refresh interval (250 / 500 / 1000 ms) as segmented rows.
- "Quick switches" card: ISA suppression, driver monitoring, S3XY buttons, LAB menu.
- "Ban & restore" card: banned vehicle, TLSSC restore — red card, red text, double confirmation.
- Fixed mismatched settings entries (the old "TLSSC no restart" pointed at the traffic-light panel); split into "Traffic light control" and "TLSSC no restart" (jumps to the page owning `0x331`).
- Full Chinese localisation, including runtime subtitles.

---

## Hardware & wiring

| Physical bus | TWAI | TX | RX |
| --- | --- | --- | --- |
| CAN 1 BODY | TWAI 0 | GPIO20 | GPIO21 |
| CAN 2 CHASSIS | TWAI 1 | GPIO22 | GPIO23 |
| CAN 3 PARTY | TWAI 2 | GPIO26 | GPIO27 |

- Board: ESP32-P4 + C6 (32 MB flash), three SN65HVD230 transceivers.
- Recommended: remove the 120 Ω termination on each bus and enable high-speed mode (see the upstream README images).
- GPIO pins are editable on the "CAN GPIO" page; requires a reboot. Factory reset clears the mapping.

## Build

Arduino-ESP32 3.3.12; the FQBN actually used by this repository:

```text
esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc
```

Regenerate the embedded frontend before compiling:

```bash
python tools/build_dashboard.py     # dashboard_source.html -> index_html.h (gzip)
arduino-cli compile --fqbn "esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc" --build-path build .
```

> Do not use `--output-dir` pointed at an old directory: it will not overwrite the previous artefacts and it is easy to flash the wrong build. Always check the timestamp of `build/*.ino.bin` afterwards.

A full build takes 20–30 minutes. Current release (`v3.35.3-amen.4`): sketch 1,811,804 B (38 %), app image 1,812,512 B, merged 32 MB image 33,554,432 B.

## Flash

**OTA (recommended)** — join the `P4-CAN-xxx` access point first:

```bash
curl -X POST -F "firmware=@build/P4-CAN-Universal-v3.35.3.ino.bin" http://192.168.4.1/update
curl -X POST http://192.168.4.1/api/system/reboot
```

**USB / esptool** — the merged image is a complete 32 MB flash dump:

```bash
esptool.py --chip esp32p4 -p COM5 write_flash 0x0 P4-CAN-Universal-v3.35.3.ino.merged.bin
```

Alternatively write the app image into both OTA slots (`0x10000` and `0x490000`, app0/app1 are 0x480000 each).

> The board is powered from the car and dies when the car sleeps. OTA fails while the car is asleep; wake it first.

## Disclaimer

This is a personal, experimental tool for a privately owned vehicle. It modifies ordinary CAN frames on the vehicle bus. Some features conflict with Tesla's terms of service and with local regulations; **you are on your own**. Bad frames can crash the head unit, disable features, or get a vehicle banned. Validate on a bench with an isolated bus before touching a real car.

This branch is maintained by AMEN and is not affiliated with the upstream author, who is not responsible for any change made here.

## License

GNU GPL v3 or later (`LICENSE`), matching upstream. Redistributing this firmware or a derivative requires the same license, and the upstream copyright notices plus the provenance records in `README.upstream.md` and each module's `UPSTREAM.json` must be preserved.

---

# P4-CAN Universal v3.35.3 · AMEN 定制版

基于**上游 P4-CAN Universal v3.35.3** 的定制分支，运行在 **ESP32-P4 + C6 + 3 × SN65HVD230** 三路 CAN 一体板上，服务于 Tesla Model 3 / Model Y（老款与焕新版）。

面板是内嵌在固件里的单页 Web 应用（gzip 后写入 flash），纯中文界面，手机连上板子热点即可打开。

- 上游主项目：[06066060606060/P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock)（GPL-3.0）
- 发布包（最新标签 `v3.35.3-amen.4`）：`P4-CAN-Universal-v3.35.3.ino.bin` 用于 OTA；`P4-CAN-Universal-v3.35.3.ino.merged.bin`（32 MB 整片镜像，从 `0x0` 写入）用于 USB 刷写

## 界面截图

<p align="left">
  <img src="docs/screenshots/home.png" width="330" alt="首页：车辆卡、本次上电时长、挡位、自动驾驶状态、BMS 环图、三路总线状态">
  <img src="docs/screenshots/service_mode_tlssc.png" width="330" alt="维护模式：被封车辆、TLSSC 恢复、TLSSC 免重启、稀疏租约模式开关与实时计数">
</p>

左：首页 / 状态页。车辆卡左下是**本次上电**时长（`已上电 · 1h 38m`，直接取板子自己的 `uptimeS`——板子吃车的 12V，断电即归零），上面是挡位、自动驾驶与 NOA 状态，电池环图实时解析 `0x292` / `0x33A`，下面是三路总线健康度与注入计数。

右：维护模式——被封车辆 / TLSSC 恢复 / TLSSC 免重启，以及本版新加的**稀疏租约模式**开关。开关下面那行灰字是活的：补发帧数、失败、让位、车端 `0x331` 帧数、当前租约（120s / 40 帧）、免费续租次数、周期帧预算。

两张都是车上那块板子经自己热点抓的实拍（480 pt 宽、2 倍像素密度），不是 mock 数据。当时车停着但醒着，所以挡位显示 `—`、自动驾驶 `未激活`、计数也都还很小。

## 上游项目与致谢

这个固件 95% 的工作是别人做的。本分支只是在一个已经很完整的项目上加了几处修补，**所有 CAN 协议解析、车辆档案、注入框架、S3XY BLE、预热、面板骨架都来自上游**。

| 项目 | 作者 | 用途 | 许可 |
| --- | --- | --- | --- |
| [P4can-universal-unlock](https://github.com/06066060606060/P4can-universal-unlock) `v3.35.3` | [@06066060606060](https://github.com/06066060606060) | **主上游**：三路 CAN 框架、车辆档案、R79/0x3FD 注入、TLSSC、AP 相关全部功能、灯光模块、Web 面板骨架、zh-CN 翻译 | GPL-3.0 |
| [P4Can-automatic-shifting](https://github.com/kl79613/P4Can-automatic-shifting) `f3a16437`（2026-11-20） | [@kl79613](https://github.com/kl79613) | SmartShift 自动换挡：`gear_shift_pure.h`、`gear_shift_policy_pure.h`、`gear_hint_v12_live_pure.h`、`gear_hint_display_runtime.h`（核心文件未改，只做了 TX 屏障与配置持久化适配） | 见上游仓库 |
| [espressif/esp-idf](https://github.com/espressif/esp-idf) `v5.5.5` → `9fd7cb7` | Espressif | `third_party/tinycrypt/` 的 ECC 修复（对应 [issue #19002](https://github.com/espressif/esp-idf/issues/19002)），sha256 溯源见 `third_party/tinycrypt/UPSTREAM.json` | Apache-2.0 |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) `3.3.12` | Espressif | 编译工具链与 `esp32p4` board 定义 | LGPL-2.1 / Apache-2.0 |

特别感谢上游作者把整套 Tesla CAN 逆向成果公开，这个板子上能跑的一切都建立在他们的工作上；也感谢 SmartShift 作者把换挡逻辑写成可移植的 pure 模块，才可能被集成进别的固件。

如果你觉得有用，请优先给上游项目点 star / 打赏：
- 上游赞助页：<https://tesla-mods.fkey.id/> ・ [PayPal](https://www.paypal.com/donate/?hosted_button_id=Q2YMMMJYTAPJE) ・ [Buy Me a Coffee](https://www.buymeacoffee.com/xbmod)
- 上游 Discord：<https://discord.gg/euPbYG8Npc>

## 与上游的主要差异

**首页（状态页）重做**

- 参照 companion App 的状态页：大标题「状态」+ 淡绿车辆卡（斜前方老款 Model Y 透明底车图）+ 4 张 tint 指标小卡 + 电池卡 + 车辆状态卡 + 行式快捷开关。
- 新增 BMS 真实数据接入（`feifan_battery.h`）：解析 `0x292`（SOCave）与 `0x33A`（UI_Range / UI_SOC），`web_api.h` 的 `homeFastSnapshotToJson()` 追加 `battery` 对象（含 `hex292` / `hex33A`），前端 `renderHomeFast` 渲染环图。收不到帧时降级为「未收到 0x292/0x33A」。

**灯光三条安全修复（重要）**

原实现会在 BODY 总线上把 SCCM 自己的 `0x249` 当模板改位再插帧，并以 100 ms 半周期抢注 `0x273`（车机 UI 帧）40 帧，实测触发连续 BIT error（`tx.identifier=585`、`tec=78`、`busErrors=16`、`arbLost=113`），导致车机黑屏重启。

修复方式（`feifan_lighting.h`）：

- 新增 `LIGHTING_FOLLOW_WINDOW_MS = 40u`，三处注入改为「收到原厂帧才配发一次令牌」（`stalkToken` / `vehicleToken` / `bodyToken`），不再无脑重发。
- `FfLightingState` 增加 `stalkRxSeq/stalkTxSeq/vehicleRxSeq/vehicleTxSeq/bodyRxSeq/bodyTxSeq/consecutiveTxFail`。
- `0x273` 增加 echo 过滤；发送连续失败 ≥ 3 次熔断回 `IDLE`。
- `0x3E9`（AP 远光补发 / 动态刹车灯）同样改为跟帧限流，删除原来的 `>=20 ms` 保底重发（那是 50 Hz 抢总线的原因）。

代价：远光爆闪跟 SCCM 约 5 Hz、雾灯跟车机约 1 Hz、远光补发约 10 Hz、动态刹车灯延迟 ≤ 100 ms。

**全局总开关（实验页）**

- 所有注入帧的唯一出口 `p4_can.h` 的 `p4CanSendFrame()` / `p4CanSendB()` 在参数检查后统一拦截，计入 `p4CanTxRejected[bus]`，诊断走 `P4_CAN_DIAG_TX(..., ESP_ERR_INVALID_STATE)`。
- NVS 持久化：namespace `master`，key `kill`；启动时串口打印 `MASTER KILL is ON (NVS)`。
- API：`GET/POST /api/features/master`（`?kill=0|1`），**不受 LAB 开关门控**。
- 入口只放「实验」页卡片首行「全部功能总开关」，首页与设置页不动。
- 语义：只拦 CAN 发送，Wi-Fi / 网页 / 诊断不受影响；TLSSC 恢复也会一起停。

**Wi-Fi 中继重连退避**

原来 STA 断开后固定每 15 s 调 `WiFi.begin()`，每次触发 2–3 秒全信道扫描，行驶中约 15–20% 时间射频在扫描。改为：

- 连续失败计数 `p4UpFailStreak` 仍然记录，但不再驱动重试间隔（只作诊断）；
- **行驶中（非 P 挡）一次都不扫描**：每次 `WiFi.begin()` 都要先做 2–3 秒全信道扫描，开车时没用，还会踢掉 AP 客户端；
- **刚挂 P 挡静默 15 s**：这段时间射频只给 AP，手机能立刻连上热点；
- **驻车且静默期过后：每 5 分钟试一次**（`P4_UP_PARK_RETRY_MS`）。手动「连接/扫描」按钮（`POST /api/wifi/uplink`、`/api/wifi/uplink/scan`）不受这些门控限制；
- `/api/wifi/uplink` 新增 `autoRetry / driveBlocked / settleLeftMs / failStreak / retryMs / parked` 字段：`autoRetry=false` 就代表此刻不会有任何扫描。

**TLSSC 免重启**

`feifan_eap_norestart.h`：上电后从第一帧起就把补丁过的 `0x331` DAS 配置铺在总线上，车机不再需要重启即可识别。仅在「被封车辆」+「TLSSC 恢复」都开启时生效。

**Web 面板**

- 设置页由 4 列宫格改为 iOS 设置风格的小图标列表：30 px 圆角彩色图标 + 标题 + 状态副标题 + 右侧 chevron，整行可点，每组分一张卡。
- 「显示」卡置顶：外观（跟随 / 浅色 / 深色）、刷新间隔（250 / 500 / 1000 ms），分段控件行式排布。
- 「快速开关」卡：ISA 抑制、驾驶员监控、S3XY 按键、LAB 菜单，iOS 拨杆行。
- 「封禁与恢复」卡：被封车辆、TLSSC 恢复，红卡红字，需二次确认。
- 修正设置项与二级面板错配（原「TLSSC 免重启」指向红绿灯控制面板），拆为「红绿灯控制」+「TLSSC 免重启」（跳转 `0x331` 所在页）。
- 全量中文化，含状态副标题运行时文案。

## 硬件与接线

| 物理总线 | TWAI | TX | RX |
| --- | --- | --- | --- |
| CAN 1 BODY | TWAI 0 | GPIO20 | GPIO21 |
| CAN 2 CHASSIS | TWAI 1 | GPIO22 | GPIO23 |
| CAN 3 PARTY | TWAI 2 | GPIO26 | GPIO27 |

- 板子：ESP32-P4 + C6（32 MB flash），三路 SN65HVD230。
- 建议去掉每路 120 Ω 终端电阻、开到高速模式（见上游 README 图片）。
- GPIO 引脚可在面板「CAN GPIO」页改，改完重启生效；恢复出厂会清除该映射。

## 编译

Arduino-ESP32 3.3.12，本仓库实际使用的 FQBN：

```text
esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc
```

改前端后先生成内嵌头，再编译：

```bash
python tools/build_dashboard.py     # dashboard_source.html -> index_html.h（gzip）
arduino-cli compile --fqbn "esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=32M,PartitionScheme=app5M_fat24M_32MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc" --build-path build .
```

> 注意：不要用 `--output-dir` 输出到旧目录，它不会覆盖旧产物，容易把上一版刷进去。编译完核对 `build/*.ino.bin` 的时间戳。

全量编译约 20–30 分钟。当前发布包：Sketch 1,706,898 B，app 镜像 1,707,600 B，整片合并镜像 33,554,432 B。

## 刷写

**OTA（推荐）**：连上 `P4-CAN-xxx` 热点后

```bash
curl -X POST -F "firmware=@build/P4-CAN-Universal-v3.35.3.ino.bin" http://192.168.4.1/update
curl -X POST http://192.168.4.1/api/system/reboot
```

**USB / esptool**：整片包从 `0x0` 写入

```bash
esptool.py --chip esp32p4 -p COM5 write_flash 0x0 P4-CAN-Universal-v3.35.3.ino.merged.bin
```

也可以只写 app 镜像到两个 OTA 槽（`0x10000` 与 `0x490000`，app0 / app1 各 0x480000）。

> 板子随车休眠断电。车睡着时 OTA 会失败，等车醒再推。

## 免责声明

本项目为个人车辆上的本地实验性工具，改动的是车辆总线上的普通 CAN 帧。部分功能与 Tesla 的服务条款、当地法规存在冲突风险，**使用后果自负**；不当发帧可能造成车机异常、功能受限甚至车辆被封禁。请先在隔离总线的台架环境验证，再决定是否上车。

本分支由 AMEN 维护，与上游作者无隶属关系；上游不对本分支的任何改动负责。

## 许可

GNU GPL v3 or later（`LICENSE`），与上游一致。分发本固件或其衍生作品时请保留同一许可，并保留上游版权声明与 `README.upstream.md`、各模块 `UPSTREAM.json` 里的来源记录。
