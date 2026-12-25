# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-25（custom.20 / c20）

- 限制周期补发。只有确认处于 P 挡、辅助驾驶未接管且没有召唤信号时才允许。挡位或辅助驾驶信号过期、原车信号活跃时暂停。两种模式每个窗口均限制在 120 秒、40 帧以内。
- 「系统 → 服务模式」分别显示开机检查结果和后续补发计数，并显示模块运行时间、复位原因与最近一次 CAN B 长时间静默。信号中断不能证明车机重启。
- 保留原有 CAN 发送保护。开机时未就绪会跳过发送。首次解锁黑屏问题仍需实车验证。

# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-24（custom.19 / c19）

- 修复离车泊入开关、开始和中止按钮未发出请求的问题。补充 BODY 总线车机请求帧接收、校验和检查和开始前检查。页面展示阻止发送的具体原因，发送成功后仍提示接管或停车未确认。
- 脉冲喇叭改为连续按满 1 秒启动，松手停止。网页测试时长仍为 2 秒。
- 新增四侧门开门双闪和转向联动，默认关闭。模式 1 取消本次自动双闪，模式 2 在转向结束并确认灯光连续熄灭 1.2 秒后按需恢复。两种模式仅覆盖模块的开门和倒车双闪，保留原车请求和急刹警示。
- P 挡或挡位信号失效时停止重放座椅、车门等状态，排除对原车空调保持的一项潜在干扰。未确认原车空调故障的根因。
- 已做主机模拟和离线页面测试。未做硬件台架或实车验证。

# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-22（custom.18 / c18）

- 修复备用电量读数停在首帧的问题。首页按报文独立判断 5 秒有效期，数据不全或锁扣状态未知时不再显示全车门盖已关闭。
- 修复热点回退后改名覆盖原密码的问题。热点名称和密码改为单条记录保存，兼容旧配置读取。降级固件只能读取旧版保存的凭据。
- 修复关联服务设置保存失败时误报成功的问题。第二项写入失败后尝试回滚，回滚失败时单独报错。
- 修复 CAN 心跳在毫秒计时回绕时误报超时的问题，并修正接收溢出统计。
- 保留 c17 的 GPIO 默认映射。以上修复已做离线测试，尚未经过硬件台架或实车验证。

# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-22（custom.17 / c17）

- 合并 AmenYang 测试分支 amen.20 至 amen.22。启动时先读取总开关，再初始化 CAN，网页服务在功能配置加载后启动。
- 修复喇叭接收时间略晚于服务时间导致的长按误清零。保留 2 秒阈值、600 毫秒断流保护和 10 秒接管上限。座椅和泊车保活不缓存带喇叭或远光按键的帧。
- 后雾灯领航常亮和脉冲要求 AP 已接管。退出、数据失效或关闭模式时释放模块请求，保留车辆自己的开灯请求。
- AP 内用稳定的远光请求替代重复模拟按键，隔离远光爆闪手势和有拨杆、无拨杆输入。保留非 AP 手势。
- 上述行为使用模拟帧验证。固件尚未经过隔离台架或实车验收。

# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-16（custom.16 / c16）

修复「P 挡长按右侧顶灯 3 秒没有反应」（c14 引入）：

- **根因**：右顶灯手势在灯光任务 `lightingService()` 持有 `canTxBarrierMutex` 期间调用 `lightingSetEapMode()`，其中 `serviceSettingsSetRestore()` 需要再取同一把非递归锁，100 ms 超时后返回失败，所以既不切换 EAP 也不双闪。左顶灯走的是只改运行态的路径，不取锁，因此正常。按键位本身无误（`0x3E2` bit15 `VCLEFT_FRMapLightSwitchPressed`，2026.26 车机 DBC 同样定义）。
- **修复**：把「每次上电自动」的切换挪到释放 `canTxBarrierMutex` 之后执行（`lighting/lighting_runtime.h`）。
- **防半开状态**：`lightingSetEapMode()` 若在写完 `features/cfg3282` 后某一步失败，回滚已写入的 NVS，不再留下「banned/restore 已开、0x331 免重启未开」的状态。c14/c15 上按过右顶灯的车，NVS 里可能残留这种状态：升级后在网页把「高速 EAP 模式」重新选一次即可同步。
- 测试：测试替身 `serviceSettingsSetRestore` 与真实实现一样要取 `canTxBarrierMutex`，旧代码在 `test_drive_extra_host` 7b 会直接断言失败。

# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-14（custom.15 / c15）

发布形态补齐 32MB 板（固件功能与 c14 相同）：

- **新增 32MB 全量线刷包** `P4-CAN-Universal-v3.35.3-FULL-32M.merged.bin`（33,554,432 B，bootloader 头声明 32 MB）。与 16M 包同一条 `app3M_fat9M_16MB` 分区布局，与上游 stable.1 的分包方式一致。
- **OTA 包一份通用**：CI 分别以 `FlashSize=16M` / `32M`（以及旧 `app5M_fat24M_32MB` 布局）编译后逐字节对比 OTA 镜像，程序代码段完全相同，仅镜像头 flash 大小字节、内嵌编译时间 / FQBN 字符串与末尾校验不同。固件只使用前 16 MB 内的 app / NVS 分区，不访问 FAT 分区，因此 32MB 板（含旧 32MB 分区布局）可直接网页 OTA。
- 不提供单独的 32M 头 OTA 包：16MB 板误刷会因头部声明大于实际容量而无法启动。
- CI：每次推送同时产出 OTA / FULL-16M / FULL-32M 三个包；README 说明 16MB / 32MB 板分别用哪个全量包。

# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-12（custom.14 / c14）

按实车反馈调整脉冲喇叭与 EAP 顶灯手势：

- **脉冲喇叭改为「按住期间脉冲、松手即停」**（`lighting/lighting_reference_pure.h`、`lighting/lighting_runtime.h`）：按住方向盘喇叭满 2 秒后立即开始（不再等松手），先进入「停」相位打断原厂长鸣，之后 120 ms 停 / 100 ms 响交替；松手立即停止并发一帧释放帧。2 秒内的正常鸣笛不受影响。
  - 车端按住期间每帧 MUX0 都带喇叭位：「停」相位只紧跟每一帧车端帧补发清零帧（`hornFollowPending`，≤5 ms），「响」相位让车端帧直接生效，不再做 20 ms 周期重发——避免我们的清零帧与车端松手帧内容相同被回显过滤误吞，导致松手后继续脉冲。
  - 安全：单次最长接管 10 秒（之后回到原厂长鸣直到松手，本次按住不再重新接管）；车端 MUX0 断流 600 ms 立即停止；模板超过 1.5 s 未更新不发帧。
  - 移除旧的「松手后自动脉冲、再按一下停止」行为。网页「测试脉冲」按钮与诊断信息保留。
- **新增：P 挡长按右侧（副驾）顶灯 3 秒切换「每次上电自动」EAP**（`0x3E2` byte1 bit7 `VCLEFT_FRMapLightSwitchPressed`）：写 NVS、断电保持；当前为「每次上电自动」时再按一次改为关闭（也写 NVS）。双闪提示与左侧一致（闪 2 下 = 开启，闪 1 下 = 关闭）。左侧顶灯仍为「本次临时」。若之前用左侧临时关闭了「每次上电自动」，按右侧会重新开启。
- 测试：`test_horn_pulse_host` 改为按住模式全流程（短按不接管、满 2 秒接管、停相位逐帧清零、松手即停、回显误吞后的下一帧仍能停、10 秒上限、断流停止、开关关闭）；`test_drive_extra_host` 新增右侧顶灯（D 挡不触发、未满 3 秒不触发、开启/重启保持/关闭/一次长按只切一次）。

# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-12（custom.13 / c13）

同步 AmenYang 上游 amen.15 → stable.1（本 fork 原基于 aac10a7）：

- **AP 强制远光修复无拨杆车型**（焕新款适用）：AP 强制远光运行时经 `0x3C2` MUX1 补发远光按键请求，直到 `0x3F5` 确认远光点亮（amen.16）。
- **驾驶员监控（DMS 抑制）可配置延迟启动**：进入 AP 后延迟 0–30 秒再抑制，默认 0；设置页「关闭驾驶员监控」改为二级页面（amen.16）。
- 远光爆闪手势相邻间隔可在网页调整（100–850 ms，默认 400）；首页总里程 `0x3B6` 跳变过滤（amen.16）。
- `0x249` SCCM 计数器回显判定，修复有拨杆车型车端空闲帧被当作自身回显吞掉导致爆闪中断（amen.17）。
- 自动换挡（SmartShift）支持 N 挡；有拨杆车型三连拉手势加相邻间隔限制（amen.15）。
- 冲突处理：保留本 fork 的版本号方案、脉冲喇叭 / EAP / 双闪等功能与「精简视图」标记，合入上游的 DMS 二级页与爆闪间隔控件。
- `tests/test_lighting_runtime.cpp` 接入本 fork 的 EAP 假实现后可以编译；其中 0x3E9 释放帧断言按 amen.16 行为更新。另有一条有拨杆车型「再推一次重新启用」断言在纯上游同样失败，属上游测试未同步，未改动、未纳入 CI。
- `automatic_shift/UPSTREAM.json` 更正：核心文件已有本地修改（amen.15），不再标记为与上游一致。
- 0x331 免重启：对照 Keystone / Kaiser 分支逐条核对，冷启动抢跑、让位、续窗封顶、仅 EAP（封禁 + TLSSC 恢复）开启时才发帧等均已具备，本版不改动。

# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-12（custom.12 / c12）

脉冲喇叭实车诊断版（实车反馈：开关已开，长按喇叭松手后只有原厂喇叭声、无脉冲；c4 的 0x3C2 单次鸣笛测试按钮实车可响 → 发帧通路正常，问题在「长按 2 秒」识别环节）：

- **脉冲喇叭诊断**（`lighting/lighting_reference_pure.h` `LightingHornDiagPure`、`/api/lighting/stats`、灯光功能页「脉冲喇叭诊断」）：开机后累计车端 `0x3C2` MUX0 帧数 / 喇叭按下帧数 / 回显帧数、帧间隔（最近/最短/最长）、按下与松开次数、实测按住时长、MUX0 断流超时清零次数、脉冲启停次数、发帧成功/失败/模板过期拦截次数、模板新鲜度，以及最近两种不同的 MUX0 载荷（hex）。只读统计，不影响任何发帧决策。
- **「测试脉冲」按钮**：跳过长按识别，直接按 100 ms 响 / 120 ms 停 脉冲 2 秒后自动释放，用于单独验证脉冲节奏在实车是否有效。需已收到 1.5 s 内的车端 `0x3C2` MUX0 帧。
- 宿主测试复现推测根因：车端 MUX0 帧间隔 > 600 ms（`LIGHTING_HORN_STALE_MS`）时，按住 3 秒会被反复判为松手，脉冲不会启动。待实车诊断数据确认后再改识别逻辑。

# P4-CAN Universal v3.35.3 · Custom Fork — 2026-12-11（custom.11 / c11）

安全修复与重构（审查 custom.1–custom.10 后）：

- **滚轮换挡安全门限**（`scroll_gear_pure.h`、`feifan_super3can.h`）：由「车速 ≤ 8 km/h」改为「车速为 0 + 踩住刹车（`0x145` ESP_driverBrakeApply == 2）+ 挡位/车速/刹车数据 500 ms 内新鲜 + AP 未接管 + 滚轮动作 400 ms 内」。修复旧版在 D 挡停车或低速跟车时向下滚动调音量/跟车距离即切 R 挡的问题，以及 `0x257`/`0x118` 缓存无时间戳、断流后沿用旧值的问题。新增 `driverBrake` / `gearBlock` 诊断字段。
- **EAP 本次临时不再泄漏进 NVS**（`eap_session_pure.h`、`vehicle_logic.h`、`lighting/lighting_runtime.h`）：新增会话覆盖层。旧版临时开启后再修改任意功能开关，会把 `banned`/`restore` 写入 NVS，重启后界面显示「每次上电自动」但实际只开了一半；同时修改其它设置会把临时 EAP 顺手关掉。服务模式直接操作底层开关前会先结束临时覆盖。
- **脉冲喇叭默认关闭**，并补上车端 `0x3C2` MUX0 模板 1.5 s 新鲜度检查（与 MUX1 远光注入路径一致）。已保存过开关状态的用户保持原选择。
- **0% 动能回收改发 raw=1**（上游 AP 驾驶策略 MINIMAL 实车验证值），旧 NVS 中保存的 0 自动迁移。
- 页面：Kickdown 说明仅在舒适模式生效，PERFORMANCE 目标标注仅高性能版。
- 清理：移除未使用的 `vcleftMux0FollowPending`、`LIGHTING_273_HORN_MASK`，P 挡判断改用常量。
- 测试：新增 `tests/test_scroll_gear_host.cpp`（CI 已接入）；EAP 回归测试覆盖「临时模式 + 修改其它设置 + 重启」与「永久模式 + 手势临时关闭」。

# P4-CAN Universal v3.35.3 · 正式版 — 2026-12-11（stable.1）

- 正式通道（`main`）的第一个版本。固件行为与 amen.19 完全一致：`automatic_shift/` 仍是 a1178aa 的回退版本（无手动换挡抑制、无 D↔R 回中前置、`driveReverseConfirmDeg` 默认 30°）。本版只改版本号与发布形态：`FW_VERSION` = `v3.35.3-stable.1`。
- 发布形态改为「一份 OTA + 两套全片包」：`...-OTA.bin` 1,923,504 B，网页上传，16 MB / 32 MB 板通用；`...-FULL-16M.bin` 16,777,216 B（bootloader 头声明 16 MB，分区表边界 0x1000000）；`...-FULL-32M.bin` 33,554,432 B（声明 32 MB）。两套全片包共用同一条 `app3M_fat9M_16MB` 分区布局，所以 OTA 只需一份。
- 明确 ESP32-P4 + C6 与 ESP32-P4 + C5 共用同一份固件：主机侧 esp_hosted 对两种从机没有功能分支，唯一差异是 `sdio_reg.h` 里 C6/C5/C61 共用同一组 SDIO 中断号定义，以及从机 OTA 的芯片 ID（本固件不做主机给从机刷固件）。因此只要从机模组预烧了与主机 2.12.13 协议匹配的 esp_hosted 从机固件、SDIO 走 18/19/14–17/54 布局，两种从机都能跑。`HOSTED_C6_BOOT(6)` 只被当作输入脚（`pinMode(6, INPUT)`），C5 板上无副作用。
- 通道约定：`main` = 正式版（`v3.35.3-stable.N`，Release 标 Latest）；`amen` = 测试版（`v3.35.3-amen.N`，Release 标 pre-release）。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-19（amen.22）

- **召唤距离解锁微调**（`summon_range_unlock_pure.h`、`vehicle_logic.h`、`web_api.h`）：将车坐标 `0x309` 新鲜度阈值收紧至 5 秒（`SUMMON_RANGE_CAR_FRESH_MS = 5000u`），手机坐标 `0x3DB` 与目标点 `0x3DC` 保持 15 秒。
- **开机抢跑与初始化顺序重构**（`feifan_eap_norestart.h`、`P4-CAN-Universal-v3.35.3.ino`）：
  - 移植 `feifanEapNrBootPrime()`，在 CAN B 初始化完成后、RX 任务启动前抢先入队最多 10 帧缓存 `0x331`（遵守 `p4MasterKill` 与车型门控）。
  - 取消开机 `300 ms` + `100 ms` 固定空等，优先加载必要配置并先装 CAN B，其余两路 CAN 与后台并行任务（Wi-Fi/Web `p4BootNetTask`）及功能配置延后启动。
- **新增离车泊入**（`away_park.h`、`can_runtime.h`、`web_api.h`）：逆向并安全重构自 C5/C6 离车泊入测试版（120 s 倒计时、挂 P 挡自动清除、`0x30A/0x3A1/0x3C2` 保活、`0x293` req=12/7 指令与 4-bit counter/CRC、接入 `p4MasterKill`）；去除「实验」字样并在首页功能入口与「功能 → 辅助驾驶」双处保留入口。
- **新增隐藏高阶辅助界面**（`fsd_hide.h`、`can_runtime.h`、`feifan_eap_norestart.h`、`web_api.h`）：仅在 P 挡停稳（raw 500..508）且非 AP/非召唤时按 250 ms 节流改写 `0x7FF` mux2 权益等级（2=EAP / 3=FSD），可选同步改写 `0x331`。
- **新增驾驶员监控「座椅占位保持」及独立延迟启动**（`away_park.h`、`web_api.h`、`dashboard_source.html`、`P4-CAN-Universal-v3.35.3.ino`）：复用 `0x30A/0x3A1/0x3C2` 模板捕获与 10 Hz 重放，独立持久化至 NVS `dms_seat`（`hold` / `delay`），支持 0~30 秒独立延迟启动（与摄像头监控延迟互不影响）。
- **新增车机兼容热点 IP（`100.100.1.1`）**（`p4_network.h`、`web_api.h`）：在「无线」设置页支持 `192.168.4.1` ↔ `100.100.1.1` 一键切换并持久化到 NVS（`wifiap.altIp`）。
- **修复开机 Wi-Fi 上游抢跑与首次连接等待**（`p4_uplink.h`）：`p4UpLoop()` 等待 `p4NetworkAllowsBle()` 就绪后再切 `WIFI_AP_STA`；`p4UpLoad()` 不再置位 `p4UpPending` 以遵守 P 挡 15 秒静默期，并通过 `p4UpFirstTryDone` 确保过完静默期立刻发起首次路由器连接（不再等 5 分钟）。
- **前端新拟态 UI 与分类重构**（`dashboard_source.html`、`index_html.h`、`dashboard_demo.html`）：
  - 采用清透冷蓝灰白新拟态（浅色 `#E6EEF8` / 深色 `#1B2230`）与苹果原生系统字体栈（移除失效 `Geist` woff2 404）；
  - 重排底部选项卡为 `首页 · 功能 · 系统 · 实验 · 设备`（`R79` 移入「实验」页，「服务模式」移入「系统 → 硬件与维护」，「解锁召唤距离」/「召唤状态」/「离车泊入」归入「功能 → 辅助驾驶」共 13 项，并修复 `panelSummon` 被 `labEnabled` 拦截）；
  - 首页功能入口调整为 5 列，快捷开关去掉前雾灯并将 4 个有二级面板的开关（方向盘提醒抑制 / 自动转向灯 / TLSSC 注入 / 驾驶员监控）关联点击跳转，移除「功能」页外层重复的「非高速自动变道」快捷开关；
  - 「灯光功能」新增「有拨杆 / 无拨杆」车型分类分段选择器（支持记忆并提示是否匹配实车检测）。
  - 首页电池/里程行精简为 4 项居中凹槽并统一各模块外凸阴影。
- 版本号更新为 `v3.35.3-amen.22`。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-19（amen.21）

- 合并两路冗余的 `0x331`（TLSSC 恢复）实时改写重发路径（`service_settings.h`、`feifan_eap_norestart.h`、`can_runtime.h`）：
  - 移除旧版 `chinaRestoreEcho` 的重复发送与调用点，统一由 `feifanEapNrHandle331` 作为唯一 `0x331` 实时回发与缓存入口（原厂已是 `0x1B` 时跳过不发），消除收到 1 帧 `0x331` 连发 2 帧的问题。
  - 通过 `serviceSettingsRecordRestoreTx` 同步更新维护模式 `restoreTxOk` / `restoreTxFail` 计数，保持 `/api/service-mode/stats` 与 `/api/feifan/status` 统计一致。
- 版本号更新为 `v3.35.3-amen.21`。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-18（amen.20）

- 移植 `06066060606060/P4can-universal-unlock`（`Prerealease/summon_range_unlock.h`）召唤距离诊断字段到 `amen` 测试版通道（`summon_range_unlock_pure.h`、`vehicle_logic.h`、`can_runtime.h`、`web_api.h`、`dashboard_source.html`、`index_html.h`、`dashboard_demo.html`）：
  - 新增 28/29-bit 有符号小端坐标解码（`summonRangeCoordsDecodePure`）、等距圆柱米级距离计算（`summonRangeDistanceMPure`）及 8 字节 HEX 格式化（`summonRangeFormatHexPure`）。
  - `summonRangeObserve3DC` 现同步缓存有效 `0x3DC` 目标点坐标与时间戳，`summonRangeObserve3DBAndFollow` 记录原厂 `0x3DB` 实测间隔 `carGapMs`。
  - `/api/summon-range-unlock/config` 在保留原有字段基础上新增 `goalValid`、`carAgeMs`、`goalM`（车↔0x3DC 目标点距离）、`stockM`（车↔原厂 0x3DB 手机坐标距离）、`outM`（车↔我方发出 0x3DB 距离）、`carGapMs`、`carHex`、`inHex`、`outHex`，前端「解锁召唤距离」描述栏同步实时显示距离与间隔摘要。
- 版本号更新为 `v3.35.3-amen.20`。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-11（amen.19）

- 自动换挡整体回退到 amen.17 的行为（`automatic_shift/gear_hint_v12_live_pure.h`、`gear_shift_pure.h`、`gear_shift_runtime.h`、`gear_shift_web.h` 全部还原为 a1178aa 的版本）：撤销手动换挡后的 20 秒屏蔽、撤销 D↔R 的「先回中央 ±5°」前置条件、`driveReverseConfirmDeg` 默认值回到 30°，拒绝原因与 `STEERING_REARM_REQUIRED` 一并移除，`/api/smartshift/stats` 不再输出 `manualShiftHold` / `manualShiftRemainMs` / `manualShiftCount`。
- amen.18 的换挡改动整体作废，只保留版本号机制：`FW_VERSION` 改为 `v3.35.3-amen.19`，用来把「已回退的构建」和 amen.18 区分开。
- 刷写注意：机内 NVS 里由 amen.18 写入的配置块带迁移标记（第 25 字节 = 1），amen.19 的旧校验会把整块判为无效并退回出厂默认，所以刷完后 `driveReverseConfirmDeg` 显示 30，之前在页面上改过的其他参数也需要重新保存一次。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-10（amen.18，已作废）

- 手动换挡后暂时屏蔽自动换挡（`automatic_shift/gear_hint_v12_live_pure.h`、`gear_shift_pure.h`、`gear_shift_runtime.h`、`gear_shift_web.h`）：挡位变化连续 3 个 tick（约 30 ms）确认后，若 3 秒内没有我们发出、且目标挡一致（D=4 / R=2）的换挡指令，就判定为司机手动换挡，此后最长 20 秒、最短 5 秒内不再接管；满足「已过 5 秒 + 刹车连续松开 ≥1 秒」可提前恢复。抑制期间清空并持续复位 prearm / 雷达转向 / 刹车转向三个跟踪器，解除后必须重新建立参考角。进 P 不抑制（P 里踩刹车出 P 本来就是司机主动动作）。拒绝原因新增 `MANUAL_SHIFT`，`/api/smartshift/stats` 新增 `manualShiftHold`、`manualShiftRemainMs`、`manualShiftCount`。
- D↔R 反向换挡加「先回中央」前置条件并抬高默认阈值（同文件）：刹车期间挡位为 R 或 D 时，必须先观测到方向盘回到中央 ±5° 以内（`kDrSteeringCenterDeci`）才允许用相对转向触发反向换挡，否则报 `STEERING_REARM_REQUIRED`——「扶着已经打死的方向倒车」不再被当成新的反向请求；`driveReverseConfirmDeg` 默认 30° → 45°，机内仍是旧默认 30° 的配置在首次加载时自动迁移到 45°（配置字节 25 加迁移标记，页面上显式保存过一次后不再改动）。
- 固件版本号带上 fork 标识：`FW_VERSION` 改为 `v3.35.3-amen.18`，`/api/feifan/status` 的 `fw`、`/api/system/stats` 的 `fwVersion`、USB 日志 `@HELLO` 都能直接看出是哪一家的固件。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-10（amen.17）

- 移植 t2can-universal-unlock PR #47 的 0x249 回环判定（`lighting/lighting_reference_pure.h`、`lighting/lighting_runtime.h`、`lighting/lighting_web.h`、`tests/test_lighting_runtime.cpp`）：原实现把最近 6 帧、699ms 内逐字节相同的 0x249 全判为我方回环，而爆闪帧只是车端待机模板的副本（仅 PULL 位、计数器、校验和不同），车端 10–20Hz 的待机帧经常正好同字节被丢掉 —— 模板超过 300ms 不再刷新后爆闪自行停发，`prevPull` 卡在 PULL 又让下一次拉拨杆不成上升沿，表现为「爆闪闪几下就断」「三连拉偶发不灵」。改为按 SCCM 计数器分类：车端计数器只会走 last+1/+2，我方爆闪族（爆闪、释放、扩展手势、喇叭闪灯）发送时避开车端后续 3 个计数值，落在这两个值上的待机帧直接判为车端；我方最后一帧为待机帧时，同字节待机帧不再按回环丢弃；计数器基线只跟随「非我方回环」的帧，首帧建立与车端跳计数自愈都靠这一条。PULL/PUSH 通路与 AP 远光补推的连续计数器串保持不变。
- `/api/lighting/stats` 新增 `sccmCounter`、`sccmValid`、`lastStalkSentIdle`、`stalkAccepted`、`stalkEchoDropped`、`strobeStaleSkips`，用于实车区分「我们没发」和「帧被自己过滤掉」。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-10（amen.16）

- 驾驶员监控（DMS 抑制）新增可配置延迟启动（`r79_dms_composition_pure.h`、`vehicle_logic.h`、`can_runtime.h`、`p4can_core_state.h`、`web_api.h`、`dashboard_source.html`）：进入 AP 后延迟 0–30 秒（整数秒，网页可设，默认 0 不延迟）才开始注入，每次重新进入 AP 重新计时；退出 AP 与 bus-off 恢复时计时清零；驻车/召唤期间不注入。参数写入 NVS（`dmsDelaySec`），页面实时显示剩余延迟。
- 修复无拨杆车型 AP 强制远光不可用（`lighting/lighting_runtime.h`、`tests/test_lighting_runtime.cpp`）：AP 强制远光运行时经 0x3C2 MUX1 补发远光按键请求，0x3F5 确认远光已点亮后释放 0x3C2、仅保持 0x3E9 远光决策；解除爆闪的那一次按压不再误触发 AP 强制远光开关。有拨杆车型不受影响。
- 收紧有拨杆车型远光爆闪手势并支持网页自定义（`lighting/lighting_reference_pure.h`、`lighting/lighting_runtime.h`、`lighting/lighting_web.h`、`dashboard_source.html`、`tests/test_lighting_runtime.cpp`）：相邻两次拉拨杆 / 按远光键的最大间隔默认由 850ms 收紧到 400ms，「拉 2 下、停顿、再拉 2 下」不再被拼成 3 连拉误启动爆闪，只有连续快速 3 拉才启动；灯光页新增「爆闪手势 · 相邻最大间隔（ms）」输入框（100–850，默认 400），存 NVS `hsStepMs`，掉电保留；新增对应回归断言。
- 修复首页总里程跳变（`feifan_battery.h`、`feifan_api.h`、`web_api.h`、`dashboard_source.html`、`tests/test_feifan_battery_host.py`）：0x3B6 只收 DBC 定义的 4 字节帧；排除 SNA（raw 4294967）与全 FF；锁定后拒收 >1km 的跳变帧（同一被拒值连续 50 次视为换表等真实基线变化并重新锁定）；gauge JSON 与车身面板新增「里程来源总线 / 拒收异常帧」便于实车核验。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-09（amen.15）

- 新增自动换挡（SmartShift）对 N 挡（`gear == 3`）的支持（`automatic_shift/gear_shift_pure.h`、`automatic_shift/gear_hint_v12_live_pure.h`）：N 挡下踩刹车可按方向盘转角或雷达判定切入 D/R 挡。
- 优化有拨杆车型远光 3 连拉爆闪手势（`lighting/lighting_reference_pure.h`）：新增相邻两次拉拨杆最大间隔限制（`LIGHTING_HS_STEP_MAX_MS = 850 ms`），防止连续“闪 2 下”提醒前车之间间隔较短时误拼成 3 连拉触发爆闪。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-08（amen.14）

- 修复纯 AP 热点（未连接上游 Wi-Fi 中继时）下发默认网关与 DNS 导致手机无法同时使用 4G/5G 蜂窝网络上网的问题（`p4_network.h`、`p4_uplink.h`）：无外网路由时不下发 Router/DNS，仅在中继成功连通并启用 NAPT 后恢复下发。
- 前端界面（`dashboard_source.html` / `index_html.h`）所有 `BODY` / `CHASSIS` / `PARTY` 总线文案取消中文翻译，统一以原始英文显示。
- 移除不可用的 TPMS 胎压监测功能及首页车辆卡片上的胎压显示与相关 API（`feifan_api.h`、`feifan_body_state.h`、`web_api.h`、`s3xy_ble.h`、`P4-CAN-Universal-v3.35.3.ino`）。
- 在 `/api/system/stats` 中新增 `resetReason` 硬件复位原因字段（`web_api.h`），便于排查掉电或异常复位。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-07（amen.13）

- 修复 CAN GPIO 自动扫描串扰误命中问题：启用上拉并采用全匹配校验（`can_gpio_runtime.h`）。

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-05（amen.9）

- Decode CAN `0x219` as a secondary four-wheel TPMS source (`feifan_body_state.h`): wheel from `d4 & 0x07` with `d0 & 0x03` fallback, pressure `d1 × 25` (kPa×10), temperature `d2 − 40`, sensor battery `1500 + d3 × 10` mV, accepted on anything except `PARTY`; add `canTpmsBattMv[4]` and keep `0x31F` as the primary path.
- Add "Front Fog Follow Strobe" (`lighting/lighting_runtime.h`, `lighting/lighting_web.h`): mirror the high-beam strobe / hold-strobe / double-burst / horn-flash level onto BODY `0x273` d0 bit3 with 20–40 ms debounce, hand the lamp back to cornering-fog demand on release, persist as `features/lighting_ext` bit6 (`0x40`) and expose `frontFogFollow` in `/api/lighting/stats` + `/api/lighting/update`.
- Tighten `0x3F5` front-fog state parsing to `d5 bit0-1` only; the former `bit2-3` term produced false "lamp on" reports that suppressed cornering-fog hold-off.
- Make the BLE TPMS one-shot scan active and 6 s long (`tpms_ble.h`), and report sensor battery mV for CAN-sourced wheels in `tpmsCollectFourWheels()`.
- Relax BLE TPMS payload parsing (`tpms_pure.h`): minimum 6-byte payload, automatic 2-byte prefix offset for 8+ byte frames, and battery decoded for sleep frames too.
- Dashboard (`dashboard_source.html` / `index_html.h`): add the 前雾灯跟随爆闪 toggle plus EN labels, hide the passenger seat-memory row (9 → 8 items), rename the CAN TPMS source to `0x219/0x31F`, 6 s scan copy, flex hero battery bar, and skip hidden rows when switching panels.

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-05（amen.8）

- Add read-only BODY/CHASSIS closure, exterior light, steering angle and CAN TPMS decoding (`feifan_body_state.h`), plus extended HV voltage/power/cell-delta/odometer decoding (`feifan_battery.h`).
- Add Tesla OEM / Autel passive BLE TPMS scanning and parked GATT polling with CAN `0x31F` fallback (`tpms_ble.h`, `tpms_pure.h`) and passenger seat memory automation (`seat_memory.h`, `seat_memory_pure.h`), along with host unit tests (`tests/test_extensions_pure.cpp`, `tests/test_seat_memory.cpp`).
- Upgrade the home hero card (`dashboard_source.html` / `index_html.h`) to real top-down Tesla renders with factory wheel & recommended cold tire-pressure selection, single-row 4-chip bar (`BT` / `Mirrors` / `Steer` / `SOC · Range`), symmetrical 2-column `CAN` / `R79` footer, 5 reorganized quick switches, unified translucent language dropdown menu, and live EN/ZH switching.

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-04（amen.7）

- Fix vehicle CAN power-on clock (`vehiclePowerOnS`) resetting across concurrent CAN RX tasks due to unsigned timestamp underflow, and raise `P4_VEHICLE_SLEEP_TIMEOUT_MS` from 10 s to 30 s (`p4_can.h`).
- Enable the frontend "Horn Flash High Beam" toggle (`#lightingHornFlash`) for stalkless profiles whenever `BODY` TX is supported (aligning UI gating with the existing `0x3E9` backend path in `lighting/lighting_runtime.h` and `lighting/lighting_web.h`).
- Clean up repository documentation and remove screenshots.

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-12-02（amen.4）

本分支改动，基于上游 v3.35.3。上游来源与致谢见 README「上游项目与致谢」。

- The `0x3FD` MUX0 clone path (`injectTLSSC`) now receives the real dequeue timestamp instead of `millis()` at processing time, so the existing 100 ms gate in `fsdSettingsTransmit()` actually enforces; previously it compared against itself and always passed.

# P4-CAN Universal v3.35.3 · AMEN 定制版 — 2026-11-30

本分支改动，基于上游 v3.35.3。上游来源与致谢见 README「上游项目与致谢」。

- Disable DMS suppression cloning when stationary in Park (`r79DmsControlActive()` returns `false` while parked, preventing stray `0x3FD mux1` DMS-only clones from `r79DmsOnlyTransmit()`).
- Add a global master kill switch. All injection TX goes through `p4CanSendFrame()` / `p4CanSendB()`, which now reject when the switch is on and count the rejection in `p4CanTxRejected[bus]`. Persisted in NVS (`master` / `kill`), exposed as `GET|POST /api/features/master`, and surfaced as the first row of the Experimental page ("全部功能总开关") only — home and settings pages unchanged.
- Add Wi-Fi uplink reconnect backoff: 15 s × 3, then 60 s × 3, then 300 s, capped at 30 s when the car is parked, instead of a fixed 15 s retry that triggered a full-channel scan every cycle. `/api/wifi/uplink` now also reports `failStreak`, `retryMs` and `parked`.
- Reduce parked R79 arbitration noise: `r79TxDecisionPure()` no longer sends `0x3FD` by default outside AP.
- Fix Lighting tearing the BODY bus: injections now follow a fresh factory frame (`LIGHTING_FOLLOW_WINDOW_MS = 40` token model) instead of re-posting 0x249 / 0x273 on a 100 ms half-period, 0x273 gains echo filtering, and the module self-fuses to IDLE after 3 consecutive TX failures. 0x3E9 AP high-beam / dynamic brake now follow-frame instead of the former >=20 ms floor re-post.
- Add BMS data to the home page from `0x292` (SOCave) and `0x33A` (UI_Range / UI_SOC), with a graceful "0x292/0x33A not received" fallback.
- Rebuild the dashboard: companion-style home page (vehicle card, tinted metric tiles, battery ring, row switches), iOS-style settings list, full zh-CN, corrected settings-to-panel mapping.
- Home page "已同步 · time" is now "已上电 · elapsed", driven by the board uptime (`/api/system/stats?section=system`), i.e. how long the car has been awake since 12 V came up.
- Battery ring now floors SOC like the head unit does (`68.9 %` shows as `68 %`, not `69 %`), and the `%` glyph is anchored as a superscript inside the ring instead of hanging off the baseline.
- Add a gear button to the top-right of the home vehicle card: it opens a model picker (Model S / 3 / X / Y, each with two generations), switches the hero artwork and the model badge, and remembers the choice in `localStorage`. Display only — the CAN vehicle profile is untouched.

# P4-CAN Universal v3.35.3 — 2026-11-19


- Fix R79 injection error after AP disengage/reengage.
- Add Lighting Features
- Add AP Forced High Beam and Dynamic Brake Light (Off / Light press / Hard press) to Lighting Features in standard and Chinese dashboards.
Isolate implementation in lighting/: reuse the supplied pure reference, persist settings in features/lighting, add /api/lighting/stats and /api/lighting/update, observe all three physical RX routes and service from a dedicated task. AP permission requires a driver PUSH, stops on AP exit/staleness, writes BODY 0x3E9 and can send four checksum-correct 0x249 PUSH frames on fresh dark feedback. Dynamic brake uses pedal input, fresh D/speed >8 km/h and only the 0x3E9 brake-request bit. Preserve transport/recovery gates and normal blinker priority. 
- Add Compile-P4-Variants.cmd / .ps1 to build postv3 and prev3 using the requested 32M flash, app3M_fat9M_16MB partition, PSRAM and USB options. Isolate firmware, compiler work files and logs in build_variants/<variant>; support dry run and report failures.

# P4-CAN Universal v3.35.2 — 2026-11-19
- Add S3XY actions AP Right Lane Change (UP_2=4) and AP Left Lane Change (DOWN_2=8), with saved button assignments. Use existing single/legacy blinker transport and TX gates on stalk profiles; retain normal Blinker/Auto Blinker commands. Update dashboard, demo and embedded HTML.
- Remove LAB Menu, the LAB landing page and LAB bottom navigation. Move CAN Research Capture into System directly below Diagnostics / Recovery with Settings back navigation. Remove its former LAB runtime/API gate, and decouple Auto Lane Change from that removed menu while retaining AP/feature/transport gating. 
- Add an Experimental Settings card between Features and System. Move FSD Visualisation (Experimental), SmartShift, Country / Map, Lane Change and Continuous AP  into it. Change the Lane Change row subtitle to "Off-Highway lane change", including live rendering. Update demo and embedded dashboard.
- Replace the Actions Menu by a clickable Battery Preheating Settings entry. Open the existing preheat/thermal controls as a Settings detail panel,
- Added experimental SmartShift feature from https://github.com/kl79613/P4Can-automatic-shifting
- Add the S3XY action FSD Visualisation. 
- Restore Settings > Auto Lane Change Enable. 
- Add S3XY button support for lane change on standard AP configuration: LEFT emits DOWN_2 (0x8), RIGHT emits UP_2 (0x4).

# P4-CAN Universal v3.35.0 — 2026-11-17

- Replace the Settings Firmware row with a clickable About page showing the current firmware version, the project source repository and Discord invitation. 
- Add Service mode. Enter Service Mode sends one frame per click, without automatic retry or replay.
- Add FSD visualisation settings.
- Generate dashboard_demo.html from the current source with standalone Model Y preview and local LAB navigation.

# P4-CAN Universal v3.34.9 — 2026-11-07

- Restore the shared final ULC snooze composer used by driver-door and S3XY Auto Blinker cancellation. It now reads the current epoch under the caller-owned TX barrier instead of trying to reacquire that nonrecursive mutex and validating the resulting failure sentinel epoch0. The defective nested snapshot was introduced with ULC final composition in v3.33.9.
- Preserve one-shot bit36 composition in R79 immediate/periodic and existing DMS/vision owners, the idle-only standalone clone, protected pending ULC, R79 priority and MUX fencing. Keep NOA/0x24A input gates, request expiry, both required bus freshness bits, idle admission, payload policies, GPIOs, NVS, routing and dashboard unchanged.
- Strengthen native composition tests with the production epoch snapshot, the actual pure epoch/freshness predicate and a faithful nonrecursive mutex. Cover both application button entries, edge/resume behavior, 16 input/owner/congestion combinations, non-default epochs, each required freshness mask, stale/invalid NOA context, disabled/short door inputs and rejection/request retention. Update the dependent recovery harness to reuse the shared mutex hook.
- Host/native tests and local target compilation do not establish BLE delivery, door hardware input, ECU acceptance, controller behavior or road performance.

# P4-CAN Universal v3.34.8 — 2026-11-04

- Stop waiting on an initial R79 echo when a newer standard DATA MUX1 becomes queued during contention. Preserve one nonblocking authorized fallback and let the RX owner compose the newer input; immediate retry due/index and authority rules remain intact.
- Permit a final nonblocking admission attempt exactly at the selected wait budget in both guards. Do not extend the budget after an overslept tick; retain per-attempt permission, generation, cancellation and quiet hard-deadline checks, including rollover.
- Keep an independent IMMEDIATE recovery reservation when periodic quiet work is accepted. Periodic acceptance is not wire completion and cannot erase the longer-lived recovery if the pending periodic descriptor later loses its MUX window. Preserve retry due/index/budget and AP authority ownership.
- Load authorized tagged IMMEDIATE work before unrelated HAL RX parse/capture/queue work on direct idle and pending dispatch paths; retain bounded RX progress afterward. Keep pre-admission RX fencing for incoming or existing pending PERIODIC work, including protected ULC, and retain final periodic MUX/residual-RX checks and combined IRQ RX-first order.
- Preserve R79 native priority, PARTY gear/AP validity, VEHICLE CPU priority, active hardware nonpreemption, FIFO/counts, protected ULC, BUS_OFF/hold guards, payload transforms, GPIOs, bit timing, NVS and dashboard assets. Host ordering evidence is not proof of physical delivery .

# P4-CAN Universal v3.34.7 — 2026-11-04

- Defer an application IMMEDIATE recovery while a newer standard DATA MUX1 is successfully queued for processing. Preserve its due time, index and retry budget. Recheck input freshness at each bounded admission attempt and before yielding; if a new MUX1 arrives during contention, stop waiting and retain the reservation. Unrelated RX backlog does not defer recovery, and periodic MUX/deadline rules remain unchanged.
- Remove the native intentional latest-input handoff idle window and its reset-on-replacement state. An authorized R79 request loads immediately into free hardware instead of waiting for unprocessed input or a later expiry checkpoint. Busy hardware still retains the newest authorized unprotected pending request; protected ULC, active TX and ordinary FIFO are preserved.
- Preserve P-gear and strict AP authority/generation/expiry validation through admission and native dispatch. No GPIO, bit timing, NVS, dashboard, transform or task-priority changes.
- Extend the actual scheduler plus guarded-transport regression across P/AP, queue positions0/8/63, barrier/native backpressure, arrivals during admission wait, retained reservation accounting and unrelated backlog. Native tests cover 300us queued bursts, immediate idle/completion loading, pending replacement, protected one-shots and cancellation.
- Availability tradeoff: an older already-authorized transformed R79 response can occupy a hardware frame before a newer unprocessed input. Only pending, untransmitted work is replaceable. No wire-atomic, hard latency, physical delivery or bus-timing guarantee is claimed.

# P4-CAN Universal v3.34.6 — 2026-11-04

- Fix a v3.34.5 regression where due application retry work could spend its two-ms bounded admission wait before an already-queued latest MUX1 was dequeued. Probe RX without blocking first; process an available frame immediately. Only an empty timeout permits due service followed by the existing one-tick queue wait.
- Refresh the captured RX authority epoch after pre-wait service and before a blocking receive. Retain first-receive error handling, cumulative runnable fairness, eight-frame/one-ms checkpoints, native MUX fencing and retry budgets.
- Keep AP retry/authority protection, YL PARTY-first/BODY budgeting, R79 native and VEHICLE CPU priority, payload transforms, GPIOs, bit timing, NVS and dashboard unchanged.
- Add a production scheduler plus guarded-transport regression for queued latest input with an older due P retry, under barrier contention and native admission backpressure. Host-controlled comparison isolates the task order: v3.34.4 first newest admission at1005 versus v3.34.5 at1007; corrected queued-input cases have zero added pre-dequeue wait. This is software scheduling evidence, not a measured vehicle latency or bus-timing fix.

# P4-CAN Universal v3.34.5 — 2026-11-04

- Extend bounded R79 admission-failure recovery to fresh real DRIVE with fresh active AP and an allowed AP gate. Keep parked traffic priority separate; manual/unknown/stale AP does not gain recovery. Preserve the existing relative 5/15/30ms cadence, three-attempt budget, final permission checks, native R79 priority and periodic MUX/hard-deadline rules.
- Bind AP-dependent reservations to a strict authority generation from creation through service, bounded admission waits and native pending dispatch. Publish a live minimum gear/DAS expiry in internal RAM; invalidate old work across AP/gear loss and unobserved freshness gaps, including when optional AP control is bypassed. A later valid observation does not revive an old reservation or native descriptor. Existing P-gear recovery remains independent of this AP-only authority.
- Service due R79 retry/quiet work before the first bounded receive wait through the existing native-MUX and fresh-state checkpoint. Retain the one-tick queue wait on unresolved work, cumulative runnable fairness, 64-frame/four-ms VEHICLE batches and VEHICLE priority6 above PARTY/BODY5.
- On Model Y L, process required PARTY traffic before additional BODY diagnostic/drain work. Limit BODY drain to eight frames or one cooperative millisecond per loop while preserving progress. Non-YL retains its previous 32-frame extra-bus budget and ordering; callbacks are not preempted.
- Preserve ordinary FIFO, protected ULC one-shots, active hardware TX, BODY recovery isolation, GPIOs, bit timing, NVS, payload transforms and dashboard assets. Physical latency and CAN errors still require field validation.

# P4-CAN Universal v3.34.4 — 2026-11-04

- Replace CAN-B idle polling/sleep with a first receive wait of at most one RTOS tick, waking on queued RX. Keep subsequent draining nonblocking and carry the runnable epoch across short nonempty batches. Force a one-tick scheduler handoff after 64 frames, four milliseconds of cumulative runnable work, or a receive error; preserve YL VEHICLE priority 6, PARTY/BODY priority 5 and 8-frame/1ms R79 checkpoints.
- Attach native MUX1 sequence and FIFO observation time to RX queue items; capture dequeue time and carry the latest processed MUX1 origin through authorized R79 admission and lifecycle records. No physical wire timestamp or ECU acceptance is inferred.
- If a newer valid MUX1 was successfully queued, use zero admission wait for the older echo so it cannot spend two milliseconds blocking newer input processing. Retain an accepted older unprotected immediate response as fallback; defer its hardware load for up to a 1ms eligibility window while the application composes the newer response. Replace only through the existing authorized immediate admission. Processing completion without replacement, or the first native progress checkpoint after expiry, releases the still-authorized fallback. No autonomous microsecond timer or hard wire-latency bound is claimed.
- Preserve ULC-protected pending messages, active hardware TX, ordinary FIFO and native guard/deadline/cancellation checks. Dropped newer input and receive resets do not permanently suppress the older response; MUX0/2 alone do not cancel immediate recovery. Latest periodic-MUX readiness and BODY isolation remain intact.
- Service already-admitted native work independently of the application state-refresh lock at bounded checkpoints. New application retry/periodic admission still requires a successful refresh and existing PARTY/AP validity.
- Export optional tx.rxOrigin with decimal-string sequence, observedUs and dequeuedUs for tagged R79 requests. Maximum synthetic full-ring JSON is 412,493 bytes; raise the bounded export cap from 384 to 416 KiB. Fixed native diagnostic runtime plus snapshot is 79,549 bytes under the existing 96 KiB cap.
- Preserve GPIOs, bit timing, NVS, payload bit policies and dashboard design. Parallel vehicle original frames remain present; actual latency, bus errors and field behavior require field validation.

# P4-CAN Universal v3.34.3 — 2026-11-04

- Service authorized R79 periodic additions and retries during unrelated RX backlog, at the existing bounded RX slice and batch checkpoints. Replace whole software queue-empty gating with a native relevant-MUX readiness check; preserve retry due/index while readiness or state refresh is unavailable.
- Track standard DATA 0x3FD/DLC8 MUX0/1/2 boundaries at native hardware receive, before queue admission. Carry a boundary token with each RX queue item. A periodic window is eligible only when the latest observed boundary has been delivered and is MUX2.
- Recheck native MUX readiness at periodic admission and capture the boundary in the priority slot. Recheck the captured boundary before actual hardware load, including HAL RX that arrived after the interrupt event snapshot. Record RX_BOUNDARY cancellation for obsolete queued periodic requests. Ordinary software RX backlog does not invalidate a boundary.
- If RX arrives during the bounded HAL snapshot drain, defer unclassified work without cancelling the accepted periodic slot. RX-only interrupts and task-side service resume priority dispatch (or the preserved ordinary FIFO after genuine cancellation). Admission returns timeout for unclassified residual RX; direct-load diagnostic cancellation uses RX_PENDING. No double retirement on combined RX/TX events.
- Invalidate boundary readiness on unknown hardware loss and RX queue lifecycle resets. A dropped boundary cannot be acknowledged by an older queued frame; a new latest delivered MUX2 permits resynchronization. RX queue elements add one 32-bit token, with fixed per-controller state and no new ISR allocation.
- Preserve immediate recovery, periodic hard deadlines, AP/PARTY validity, YL VEHICLE CPU priority 6 versus PARTY/BODY 5, native R79 priority, protected ULC one-shots, ordinary FIFO, BODY isolation, bit timing, GPIOs, NVS and dashboard. Already active hardware TX remains nonpreemptable. Hardware reception and TX-register writes are not wire-atomic; field delivery and field behavior require vehicle testing.

# P4-CAN Universal v3.34.2 — 2026-11-04

- Give YL VEHICLE (logical B / physical CAN1) CPU task priority 6, above PARTY/BODY task priority 5 on core 1. Other profiles retain priority 4/5. Keep the task sleep and bounded RX work so PARTY can update vehicle state.
- Service immediate R79 recovery after eight RX frames or one elapsed millisecond, with a cooperative 64-frame/four-millisecond drain cap. Use nonblocking authorization refresh and preserve pending due/index on contention. Service R79 before lower-priority periodic features. Allow periodic R79 only after actual empty RX or fresh empty-queue status, so unread MUX boundaries cannot be bypassed.
- Replace an untransmitted native IMMEDIATE/PERIODIC R79 slot with a newer valid IMMEDIATE, recording REPLACED and a new request identity. Preserve active hardware TX, ordinary FIFO and message counts. A pending request carrying an accepted ULC one-shot is protected from replacement; subsequent requests retain ordinary bounded retry behavior.
- Separate live AP permission expiry from the fixed periodic hard deadline. Valid allowed observations atomically renew the internal-RAM permission deadline; stale/invalid permission revokes generation even in inactive NON_AP. Keep native hold/generation/expiry rechecks and never revive an already-cancelled request across invalid state.
- Preserve PARTY gear/AP rules, BODY isolation, Mode 1, R79 highest native priority, bit timing, GPIO, payload transforms and dashboard. Continuous RX saturation can defer periodic work; per-call latency and hardware-active transmission are not preempted. No physical bus-error or field delivery is claimed without vehicle evidence.

# P4-CAN Universal v3.34.1 — 2026-11-03

- Isolate additional BODY (physical CAN2) faults on Model Y L from authorized R79 on VEHICLE (physical CAN1). Only the explicit guarded R79 priority route requires VEHICLE and PARTY readiness without BODY; ordinary feature TX retains its existing all-controller gate.
- Keep BODY BUS OFF/recovery/start failures local. Preserve BODY error/recovery diagnostics and retry installed-controller recovery through the existing status service; do not invalidate VEHICLE/PARTY observations or request a whole-subsystem restart solely for BODY failure.
- Base YL supervisor acquisition/sleep/stale decisions on the required VEHICLE/PARTY pair. Permit startup and controlled recovery with that pair healthy if additional BODY initialization fails. Non-YL behavior remains unchanged.
- Preserve PARTY gear/AP validity policies, final permission/generation/deadline checks, native R79 highest priority, ordinary FIFO, Mode 1 settings, GPIOs, bit timing, payloads and dashboard. Global maintenance, explicit reinitialize and genuine required-bus/task faults retain their existing behavior.
- No live BODY handle teardown is introduced. Missing/unrecoverable BODY may remain degraded until controlled reinitialization. This contains software fault propagation; physical bus errors, wire delivery, ECU reception and field behavior remain unverified.

# P4-CAN Universal v3.34.0 — 2026-11-03

- Remove R79 Mode 2 runtime, mode selector, delayed state and configurable API. Stock reception and service now always use Mode 1. Preserve Mode 1 bit18/wait/reinjection settings. Legacy stored mode/Mode2 bytes are ignored; the existing schema-1 blob layout is preserved and retired bytes are normalized on save. Retired API parameters are rejected before any write, including mixed requests.
- Classify transient R79 TX barrier contention as timeout backpressure; retain invalid-state rejection for a missing lock and all actual policy/generation/hold failures. The selected admission budget yields without holding the TX barrier.
- Reserve and account bounded recovery under the short R79 state lock, without reacquiring the contested transport barrier. Fresh PARK_STANDBY/READY/ACTIVE retain recovery; stale/unknown gear without valid evidence does not. Keep relative 5/15/30 ms delays and at most three recovery attempts. Contention now advances failure/index/exhaustion bookkeeping.
- Preserve an existing immediate recovery due time and attempt index when fresh stock admission fails again. Periodic work cannot replace immediate recovery; promotion from periodic to immediate retains the earlier due time and remaining budget. Final admission and dispatch still enforce permission, cancellation generation and periodic deadlines.
- Move Continuous AP NVS begin/write/end outside the shared TX barrier. Publish configuration/generation and cancel pending gestures only after successful persistence, under the short barrier.
- Preserve the native R79 priority slot, ordinary FIFO contents, nonpreemptable active hardware TX, YL CAN1 VEHICLE route, GPIOs, bit timing and payload policies. No actual CAN/vehicle test is implied; bus-error elimination and field behavior remain unverified.

# P4-CAN Universal v3.33.12 — 2026-11-03

- Extend existing Mode1 bounded R79 retry eligibility to fresh real PARK_STANDBY, alongside P-gear READY/ACTIVE. Immediate echo admission failure and eligible MUX2 periodic failure can now schedule recovery while parked.
- Preserve relative retry intervals of 5, 15 and 30 ms, at most three recovery attempts, latest-stock recomposition, final R79 permission checks, generation/cycle cancellation and periodic hard deadlines. NORMAL, stale/unknown gear without valid evidence and unsupported priority values remain ineligible. The legacy helper name does not authorize FIFO clearing.
- Preserve Mode2 zero-wait behavior, bit transforms, native priority/FIFO, profile/GPIO/bus timing and dashboard. This improves software recovery coverage; actual CAN delivery, ECU acceptance and field behavior remain unverified.

# P4-CAN Universal v3.33.11 — 2026-11-03

- Move synchronous NVS work for country/map, LAB, Visual Speed Control, DMS/ISA and R79 AP settings outside the shared CAN TX barrier. Existing serialized web ownership (startup migrations before CAN tasks) remains; only final publication and cancellation generations use the brief barrier. Failed saves leave live settings unchanged. Do not widen R79 permissions or retry policies.
- Bound SNAPSHOT capture critical sections to 16 rows at a time. Freeze a fixed RX census and TX state; preserve each first overwritten latest RX value in fixed PSRAM so a multi-chunk snapshot remains coherent. Add reset/owner, config/mode, export and LAB off/on cancellation checks; do not publish partial history or archive data. Add 110,592 bytes of fixed PSRAM shadow storage and include it in reported capture memory. Whole snapshot work remains synchronous and proportional to captured IDs/slots.
- Keep preheating auto-off persistence pending after write/open failure and retry no more often than once per second. Explicit ON supersedes pending OFF; maintenance immediately attempts to flush outstanding OFF even during backoff and reports failure. CAN task performs no flash I/O for this work.
- Preserve YL CAN1 VEHICLE/R79 route, GPIOs, bus timing, native TX priority/FIFO, all R79 bit and permission policies, and dashboard assets. P-state audit found no additional authorized R79 producer emitting stock bits19/47; ordinary PARK_STANDBY still does not reserve an extra retry after a failed echo. Native vehicle stock traffic remains present on the parallel CAN attachment.
- Physical flash latency, field bus-error rates and field behavior remain unverified.

# P4-CAN Universal v3.33.10 — 2026-11-03

- Prevent shared CAN-B ULC/DMS/Visual Speed Control stock clones from entering the ordinary FIFO and later following a newer R79 message with old R79 bits. Use a dedicated standard 0x3FD/DLC8/MUX1 native immediate-only API, atomically checked against hardware occupancy, message backlog and R79 pending state.
- Return ESP_ERR_TIMEOUT when busy, without waiting, queueing, deleting unrelated traffic or promoting an ordinary frame to R79 priority. ULC requests remain pending until accepted or their existing expiration; DMS/vision are recomposed from the next fresh stock frame. A pending ULC request can also merge into the next authorized R79 message.
- Preserve generic ordinary FIFO behavior, BODY vision, R79 priority/cancellation/authorization, active hardware TX, CAN profiles/GPIO/timing and the dashboard. No additional ISR loop, queue metadata or heap allocation.
- Busy ordinary clone attempts can increase TX rejected/timeout counters. This is software backpressure, not a CAN bus error. Sustained congestion can delay an overlay or allow a one-shot to expire under its existing policy.
- Require the new package-owned admission symbol in final link validation. Actual vehicle flicker/bus-error effects remain unverified.

# P4-CAN Universal v3.33.9 — 2026-11-03

- Compose one-shot ULC cancellation into the authorized R79 MUX1 final message, including Mode 1/2 and periodic admission, and into an existing DMS/vision clone. Prevent a second stock-based ULC clone for an already claimed frame. Preserve ULC NOA, both-bus freshness and idle policy checks; retain the request on failed admission.
- Replace RAW Research Capture's up-to-512 KiB interrupt-disabled PRE copy with archive reservation and bounded web-task service: at most 32 frames/512 bytes per lock, 16 chunks/8 KiB per call. Producers preserve one pending row before overwrite. Add 16 bytes of metadata with no extra PSRAM allocation; use bounded binary search for chronological history windows. Block export/retrigger/mode changes until reserved PRE rows are valid.
- Add a 15-second idle-progress timeout to diagnostic/research downloads. Abort stalled requests and readers, release polling, and show an English retry message. Positive chunks renew the deadline even without a percent change; progressing downloads have no fixed total-duration limit.
- Preserve CAN timing, GPIOs, routing, BODY listen-only, native priority and ordinary FIFO policy. Preheat changes are excluded. No field bus-error or flicker improvement is claimed.
- Known limits: already-admitted ordinary MUX1 clones can still dispatch after a later R79 request; existing SNAPSHOT capture and Reset metadata critical sections are unchanged. These require separate design work.

# P4-CAN Universal v3.33.8 — 2026-11-03

- Record YL physical CAN2 BODY successful native RX observations around ECC errors: four bounded windows, 16 preceding/16 subsequent observations, fixed 100 ms post deadline, explicit error sequences, observation ordering, controller session and overwrite/partial status. This does not recover the failed RX identifier or prove a physical cause.
- Keep completed windows through controller reconfiguration; reset live prehistory and close partial windows at a new configuration session. Capture is fixed internal RAM with no ISR allocation or flash writes.
- Add eight hard-reinitialize lifecycle events with begin/result times, reasons, request ordinal and timestamped cached counter/epoch context. Preserve them across controller installation and Reset Stats; reboot clears them.
- Fix traffic and controller status age snapshots so a concurrent RX/status update cannot underflow the unsigned age and falsely report Offline. Preserve rollover handling and existing UI design.
- Preserve BODY 500 kbit/s, 87.5% and LISTEN_ONLY, other bus timing/modes, saved GPIOs, routes, payloads and R79 priority. No field error reduction or timing-overhead claim is made.

# P4-CAN Universal v3.33.7 — 2026-11-02

- Add a Model Y L physical CAN2 BODY-only 87.5% sample-point comparison at unchanged 500 kbit/s and LISTEN_ONLY.
- Use legal XTAL40/BRP10, 4 MHz quanta, TSEG1 6, TSEG2 1, SJW1. Other buses/profiles retain SDK 80% timing.
- Export the selected installation timing in System Stats and CAN Error JSON; distinguish configured timing from hardware readback.
- Preserve R79 priority/authorization, routing, saved GPIOs, payloads, queue/recovery policy and dashboard design. No vehicle improvement is claimed.

# P4-CAN Universal v3.33.6 — 2026-11-02

- Capture actual controller-loaded TX ID, payload, flags, explicit R79 source, request token and software load time alongside each native ECC error. Retain identity but clear active on completion/lifecycle termination.
- Add bounded R79 queue/load/completion/cancellation history with reasons, and decoded gear/AP evidence with observation timestamps. Extend CAN Error JSON additively; record overwrites and interpretation limits.
- Invalidate previous-cycle periodic R79 on valid stock MUX0/1/2 before immediate admission, including after the periodic policy consumed its pending flag. Apply the same native cancellation guard to Mode 2 delayed work.
- Preserve ordinary TX FIFO, explicit R79 priority, payload transforms, authorization, physical bus/GPIO mappings, bit timing, YL CAN2 LISTEN_ONLY and dashboard appearance.
- This diagnostic patch does not establish the physical cause or guarantee removal of field bus errors. No hardware access is performed.

# P4-CAN Universal v3.33.5.1 — 2026-11-02

Build-only correction: validate Arduino-copied priority headers with the same exact optional original-path #line directive check used for C sources. Reject changed bytes, incorrect path/line, duplicate prefixes and shadow dependencies. All runtime headers/C sources are byte-identical to reviewed v3.33.5. The v3.33.5 target compiled/linked but publication was blocked by the header-copy checker.

# P4-CAN Universal v3.33.5 — 2026-11-02

- Give explicitly authorized R79 frames the next native TX opportunity before ordinary FIFO traffic without deleting queued frames. Reject ordinary admission while a valid R79 is pending; do not replace a pending priority frame.
- Recheck copied generation/cancellation/hold/deadline guards (including AP-enabled DAS freshness expiry) at dispatch, cancel pending R79 when manual authorization closes, and reset priority accounting on controller lifecycle changes.
- Make ordinary queue insertion and message accounting atomic with native dispatch; positive wait budgets yield outside the driver lock.
- Preserve YL CAN1 VEHICLE/R79 routing, all profile/GPIO/mode/payload policies, existing zero/2 ms R79 admission budgets, RX guards and deferred automatic persistence.
- Current hardware TX and CAN identifier arbitration remain unchanged. Field latency and bus-error effects require device validation.

# P4-CAN Universal v3.33.4.1 — 2026-11-02

Build-only correction: accept only Arduino's exact leading #line 1 directive for the selected package source in compiled-source verification. All four runtime corrections remain byte-identical to v3.33.4. The v3.33.4 target compiled and linked but publication was blocked by this overly strict checker; fresh v3.33.4.1 validation and paired build evidence are required.

# P4-CAN Universal v3.33.4 — 2026-11-02

- Reject DLC > 8 in a minimally patched, pinned package-owned native TWAI receive function; verify actual linked driver ownership and unchanged upstream source outside the guard.
- Remove R79 destructive shared TX queue flushes; preserve bounded recovery scheduling, authorization and payloads.
- Keep zero/2 ms admission budgets with zero-wait submissions under the barrier and unlocked yields between authorized attempts.
- Defer automatic BUS OFF NVS writes until confirmed maintenance stop; retain RAM export, dirty/error tracking and reset semantics. Unexpected power loss can discard deferred records.
- Preserve dashboard, physical CAN routes, GPIO, bit timing and profile mode policy. Field error reduction remains unverified.

# P4-CAN Universal v3.33.3 — 2026-11-02

- Fix undefined RX-to-TX flag propagation: clear destination flags before native receive, normalize successful RX to EXT/RTR only, and value-initialize the CAN-B task message.
- Preserve received ID/DLC/data and explicit direct-TX flags while preventing stale SS/SELF/DLC_NON_COMP/reserved bits from selecting unintended transmission behavior.
- Model the installed SDK's partial flag writes in transport regressions; cover dirty/reused destinations, three controllers, four EXT/RTR combinations, RX-to-TX copies, error/timeout counters and intentional direct-TX flag preservation.
- Preserve GPIO/NVS, profiles, timing, mode policy, HAL/ISR, queue sizes and feature payload logic. The software defect is verified; field bus-error/BUS-OFF elimination is not yet verified.

# P4-CAN Universal v3.33.2 — 2026-10-30

- Add a controlled YL-only passive isolation policy: physical CAN2 BODY uses LISTEN_ONLY during boot and reinstall. Keep CAN1 VEHICLE/R79 and CAN3 PARTY NORMAL; retain USB passive-all behavior and standard-profile modes.
- Report the effective mode in boot logs/API and mark TEC/REC frozen in listen-only. Reuse the Diagnostics soft note to prevent zero counters being mistaken for corrected signaling.
- Preserve500kbit/s/80% timing, GPIO/controller identities, queues, saved settings, R79 routes/waits/payloads and existing HAL/ISR/error capture. This is a diagnostic experiment, not a proven root-cause repair.

# P4-CAN Universal v3.33.1 — 2026-10-29

- Correct Model Y L labels across Home, setup, CAN GPIO, Diagnostics, API, exports and documentation: CAN 1 VEHICLE (original VH), CAN 2 BODY (additional bus), CAN 3 PARTY. Preserve physical identities, saved/default GPIO maps and standard-profile names.
- Extend opt-in R79 Timing Capture schema2 with same-bus/mux RX references, driver-call duration, actual gate-branch reasons and adjacent controller readiness. Retain original CAN decisions, calls, waits, payload/retry/recovery policies.
- Import existing CAN 2 ISR error evidence in the web task into the same CSV, retaining ISR time, import time, error sequence/ECC/TEC/REC/status, boot identity and explicit source-loss/snapshot/saturation/pending-tail metadata. Preserve HAL/ISR and existing64-error source rings; handle late stop/expiry tails without ISR PSRAM work.
- Preserve original dashboard style/controls. Diagnostic overhead, wire completion and actual flicker causality remain unverified on hardware.

# P4-CAN Universal v3.33.0 — 2026-10-29

- Remove the eight-pin CAN GPIO whitelist. Offer the P4 GPIO0–54 range while preventing concurrent use of the actual C6 transport pins6/14–19/54 and required hardware USB CDC/JTAG pins24/25. Preserve six-way duplicate blocking and reject out-of-range/invalid input.
- Derive API allowed pins from the shared boot/POST/record validator; expand editable source, embedded suggestions and validation without redesigning Settings. Document board wiring/I/O voltage considerations for other shared pins.
- Preserve the16-byte CRC record/version and existing saved mappings, defaults, Save & Reboot flow, reset behavior and all CAN timing, routes and HAL capture.

# P4-CAN Universal v3.32.0 — 2026-10-29

- Add Settings > CAN GPIO with existing menu/detail/field controls, active mapping display, complete six-pin validation and explicit Save & Reboot. Keep English labels and original Settings design; no new configuration polling when closed.
- Store one versioned checked physical mapping, load it once at boot, and use the same effective pins for native TWAI install, recovery, boot logs and diagnostics. Defaults remain BODY20/21, VEHICLE50/49 and PARTY26/27. Keep controller identities, routes, bit timing and frame policies.
- Reject partial, reserved, duplicate and corrupt maps. A present invalid record blocks CAN startup while retaining dashboard correction. Preserve wiring configuration during feature/setup resets; Factory Reset clears it. Maintenance/save failures are visible and never hot-apply pins.

# P4-CAN Universal v3.31.8 — 2026-10-29

- Move physical CAN 2 CHASSIS (YL: VEHICLE) from TX22/RX23 to TX50/RX49 for user-requested GPIO-path comparison. CAN 1 stays TX20/RX21 and CAN 3 stays TX26/RX27.
- Preserve the v3.31.7 ECC capture, controller identities, all feature routes, CAN timing/waits/policies, dashboard and saved settings. GPIO selection remains driver initialization work, with no added per-frame processing.
- Reconnect the CAN 2 transceiver TXD input to P4 GPIO50 and RXD output to P4 GPIO49 with power off. GPIO labels are not connector pin numbers. Hardware results and latency changes remain unverified.

# P4-CAN Universal v3.31.7 — 2026-10-28

- Capture raw ECC/type/direction/segment and adjacent TEC/REC/status at the existing P4 HAL error consumer, preserving its single read, IRQ registration and original decoding/flags.
- Add fixed-DRAM per-physical-bus 64-record error-only history with first/latest retention, boot scope, saturation and overwrite metadata. Extend the existing CAN Error JSON without changing dashboard design or polling.
- Pin the package-local HAL to upstream v5.5.5 and the actual SDK ABI. Gate OTA artifacts on final ELF/map owners, capture IRAM and state DRAM while preserving the native driver and TinyCrypt verification.
- Preserve CAN policies, timing, waits/retries/routes, stored settings and the installed SDK. No physical cause or failed RX frame identity is inferred from an error code alone.

# P4-CAN Universal v3.31.6 — 2026-10-28

- Add bounded boot-only physical CAN error journals, preserved first/latest error and fresh BUS OFF evidence, counter epochs, and TX submission/result, RX/service and recovery context.
- Correlate application-owned NVS mutation windows without adding error-triggered persistence. Preserve NVS contents, CAN decisions, bit timing, driver waits/retries/routes and SDK.
- Add a bounded coherent CAN Error JSON download to the existing Logs & Recovery controls; preserve Settings and Diagnostics navigation and the v3.31.5 TX CSV correction.

# P4-CAN Universal v3.31.5 — 2026-10-28

- Correct small BUS OFF TX CSV downloads to serialize a complete bounded response before sending, retaining all existing CSV fields and frozen evidence.
- Add managed physical-bus TX trace downloads to Diagnostics using existing controls. Preserve restored Settings, inline Diagnostics and all CAN/runtime/storage policies.

# P4-CAN Universal v3.31.4 — 2026-10-28

- Replace Diagnostics category/bus/detail navigation with eight inline accordion sections in one Diagnostics screen. Each CAN section directly exposes status, traffic, errors and recovery metrics.
- Open one section at a time, query only its existing section endpoint, and fence obsolete responses when selection/visibility changes. Keep direct reset/reinitialize confirmations and explicit downloads.
- Add smooth 200ms accordion expansion/collapse with keyboard, ARIA and closed-content focus handling. Preserve restored Settings, all existing diagnostic fields and all runtime/backend/CAN behavior.

# P4-CAN Universal v3.31.3 — 2026-10-28

- Restore Settings from the hash-verified v3.29.1 original: inline toggles and theme/refresh choices, Firmware row, descriptions, original colors and detailed page title/hero structure. Preserve current feature additions and approved removals.
- Keep Actions Menu as an original-style inline visibility toggle, independently of preheat engine state. Preserve current Bluetooth master API synchronization and visible-page status reads.
- Compare actual root controls and existing detail headers against the portable original reference at 320/390/430 px in light/dark. Keep CAN, persistence, transport and backend implementation unchanged.

# P4-CAN Universal v3.31.2 — 2026-10-28

- Restore shared warning-red text on Reboot, Reset Feature Settings, Reset Setup · Keep S3XY and Factory Reset using the existing nvsDanger class. Preserve ordinary menu colors and all confirmation behavior.
- Add actual Chromium computed-color regression checks for these actions at 320/390/430 px in both themes. Runtime/backend source and CAN behavior are unchanged.

# P4-CAN Universal v3.31.1 — 2026-10-28

- Restore the original Settings Features/System headings and always-visible menu rows; remove the major-category accordion layer. Keep existing detail pages, direct reset confirmations and English labels.
- Restore ordinary Diagnostics navigation rows without category expansion. Keep selected physical CAN/detail polling and all current diagnostic fields.
- Preserve preheat/Actions/Thermal, S3XY, R79 capture, profile-card simplification, YL VEHICLE/VH naming and all CAN/runtime/backend behavior.

# P4-CAN Universal v3.31.0 — 2026-10-28

- Add the supplied 3dfx Battery Preheat engine as a formal feature, retaining learned trip-ID selection, fixed source payloads, startup/transport guards, cadence/reply limits, target/no-heat shutdown, persistence and S3XY action semantics. Integrate only the feature into the current P4 framework rather than replacing the older whole firmware.
- Retain the Actions page and Thermal schematic from the supplied feature with current dashboard styling and visibility-scoped polling. Menu visibility remains independent of engine enable.
- Restrict accordion behavior to major Settings/Diagnostics categories; restore feature detail pages and direct confirmation for single actions/resets. Add approximately 200ms category expand/collapse/fade/chevron animation, including when the device requests reduced motion.
- Split Diagnostics into category navigation and selected detail views. CAN Status/Traffic/Errors/Recovery fetch only the selected physical bus/view while complete stats downloads remain available.
- Display Model Y L CAN 2 as VEHICLE (VH when abbreviated), without changing physical pins, enums or routes. Remove P4 profile-card bus/STALK/capability chips and their divider; retain internal feature support checks.
- Preserve current BLE ECC/security fixes, R79 Timing Capture, normal TLSSC, short TX OK labels and corrected CAN/paragraph alignment. No hardware behavior is established by host/browser checks.

# P4-CAN Universal v3.30.1 — 2026-10-28

- Fix centered physical CAN status text: remove the obsolete 56px/7px badge constraint and use the full column width with readable text. Keep controller-state and traffic-state decisions unchanged.
- Align direct card notes with the telemetry body inset, including expanded Home Details. Reuse the same readable paragraph size.
- Replace overlapping flex/Diagnostics-only row fixes with one shared telemetry grid. At 320/390px labels and values stack with the same left edge; at 430px values share a right edge. Explanatory rows retain their full-width paragraph behavior.
- Add actual Chromium text-range, baseline, inset and row-geometry regressions at all three widths in both themes. These checks catch alignment errors that overflow-only assertions missed.
- Keep backend production headers, CAN policies, API payloads, settings, polling and interactions byte-identical to v3.30.0.

# P4-CAN Universal v3.30.0 — 2026-10-28

- Combine physical BODY/CHASSIS/PARTY CAN indicators into one equal-width Home card, with optional RX-age/terminology details and unchanged state logic. Retain the short TX OK label.
- Expand full Settings controls inline with one item open at a time, including nested Mode H tuning. Poll only the open item. Preserve auto-save/Apply semantics, capture persistence and reset behavior, with common save-result feedback and short English labels.
- Move AP Control into R79 Mode and retain Timing Capture. Remove the menu visibility flag requirement from AP Control configuration only; runtime AP/transport safety remains. Consolidate Bluetooth Master into Wireless and retain the Devices shortcut.
- Leave only CAN Research Capture in LAB. Remove the five retired LAB screens and its live status board while retaining their existing firmware implementations.
- Preserve ordinary TLSSC. Keep cfg3282 at 14 bytes, ignore retired offsets 2/4 and write zero without shifting active settings.
- Rework Diagnostics for P4, measured internal RAM/PSRAM, Hosted C6/Wi-Fi, BLE and three physical TWAI controllers. Add validated section-specific stats, actual configured bitrate and counter lifetime metadata. Mark unavailable/stale telemetry; distinguish queue acceptance from wire completion.
- Reuse shared detail components in inline cards, wrap narrow selectors, improve 320px diagnostic readability and supply dark tokens for an unknown AP state. Preserve pin map, active CAN policies/waits/routes, recorder and BLE ECC/security fixes.

# P4-CAN Universal v3.29.4 — 2026-10-27

- Add opt-in ten-minute R79 timing capture in PSRAM, with physical-bus raw MUX0/1/2 task RX observations, driver submission calls and exact acceptance/error returns.
- Distinguish guard rejection before a driver call from failed enqueue. Preserve CAN waits, routing, payload transformations, gates, retries, bit timing, pins, NVS and v3.29.3 BLE fixes.
- Reuse the existing R79 panel controls for Start, Stop, CSV and status JSON. Freeze recordings for export, fence Stop/restart races and expose overflow/allocation failure without blocking CAN work.
- All timestamps are CPU software observations. No wire completion, ECU acceptance, vehicle compatibility or field timing resolution is claimed.

# P4-CAN Universal v3.29.3 — 2026-10-27

- Backport Espressif's complete P4 TinyCrypt ECC fix (`9fd7cb7e606a06111e1b14be7f4e00d77d9cf3dd`) as package-owned C objects. Correct native/peripheral conversion and regularized 257-bit ECDH handling associated with peer DHKey Check Failed (`1291`). Keep Secure Connections, native randomness and bonding enabled.
- Check the actual linked NimBLE DHKey path with the Bluetooth Core known-answer vector before allowing BLE operations. A failure stops the host and blocks pairing for the boot; API statistics retain the check result.
- Verify final ELF/map ownership and reject the old SDK ECC archive members before OTA artifact publication. Add actual-C arithmetic regressions, original-code failure evidence and failure-path lifecycle checks.
- Retain the v3.29.2 discovery speed improvements and bounded security behavior. Preserve the user-confirmed net2 wiring, CAN policies, NVS schema and dashboard bytes. The installed SDK and completed packages are unchanged.

# P4-CAN Universal v3.29.2 — 2026-10-27

- Repair the P4 NimBLE security flow with one native owner, actual-encryption verification, a bounded and cancellable ten-second security wait, one confirmed missing-key repair, and detailed failure codes. Preserve native SC bonding while preventing Arduino GATT errors from reentering its unbounded security helper.
- Stop manual discovery promptly after Pair selection, reuse recent typed discovery addresses and retain the fresh-scan fallback for missing or expired observations. Keep multi-candidate selection and existing dashboard interactions.
- Drain host callbacks before clearing scan results or reusing BLE state. Retain operational and probe diagnostics independently of heavy logging.
- Preserve the user-selected net2 CAN pin map, YL/other vehicle routes, CAN/NVS implementation and editable dashboard bytes. Create fresh paired artifacts rather than reusing the original archive's older BIN.

# Changements du portage P4 — 25 octobre 2026

## Correctif réseau et diagnostics — net2

- Séquence réseau reprise du sketch fonctionnel fourni : GPIO6 en entrée, initialisation SDIO avant Wi-Fi, contrôle des erreurs, IP 192.168.4.1, aucune désactivation Hosted au démarrage et Bluetooth autorisé après le premier point d'accès réussi.
- Messages de démarrage avant le journal USB ; conservation des identifiants NVS lors d'un échec temporaire.
- Démarrage TWAI dans l'ordre physique 0/1/2 ; réception native non bloquante commune aux trois bus et comptage avant les traitements véhicule.
- Échantillonnage des états à 100 ms ; Diagnostics / Recovery présente BODY, CHASSIS et PARTY avec erreurs, appels RX et files indépendantes.
- Aucun flash ni essai matériel ; la cause unique de l'absence de RX rapportée reste à confirmer sur la carte.

## Portage initial

- Trois contrôleurs TWAI natifs, bus physiques BODY 20/21, CHASSIS 22/23, PARTY 26/27.
- Tous les profils utilisent les trois bus ; ancien VH Y L raccordé à BODY.
- ESP-Hosted C6 par SDIO, configuré avant Wi-Fi et Bluetooth.
- Réception, récupération, maintenance et écoute seule couvrent les trois contrôleurs.
- Accueil web à trois bus, télémétrie physique, captures de recherche et USB protocole 2.
- Suppression du pilote CAN externe et de son ancien transport matériel.
- Les anciennes notes de validation et l'historique du projet initial sont préservés dans l'archive de sauvegarde externe créée avant modification. Leurs résultats ne constituent pas une validation du P4.

- Nom P4-CAN dans le projet, le dashboard, le SSID par défaut, le BLE, les exports et les identifiants internes.
- Retrait de 19 en-têtes inaccessibles depuis le sketch et les tests, ainsi que de la prévisualisation ancienne et des binaires préliminaires. Les deux en-têtes de structure toujours utilisés sont renommés.
