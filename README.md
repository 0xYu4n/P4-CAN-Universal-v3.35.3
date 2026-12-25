# P4CAN-NEO

面向 Tesla Model 3、Model Y 和 Model Y L 的 ESP32-P4 三路 CAN 定制固件，由 [@0xYu4n](https://github.com/0xYu4n) 维护。连接模块热点后，可用手机浏览器查看车况、电池和总线状态，配置灯光联动并进行 OTA 更新。界面支持中文和英文。

**[下载最新固件](https://github.com/0xYu4n/P4CAN-NEO/releases/latest)** · [更新日志](CHANGELOG.md) · [离线预览](dashboard_demo.html) · [编译记录](https://github.com/0xYu4n/P4CAN-NEO/actions/workflows/build-firmware.yml)

## 当前版本 [v3.35.3-c20](https://github.com/0xYu4n/P4CAN-NEO/releases/tag/v3.35.3-custom.20)

- **启动诊断**　在「系统 → 服务模式」查看模块复位原因、运行时间、开机检查结果和补发统计。首次解锁时的车机黑屏问题仍待实车验证。
- **驻车补发**　仅在确认 P 挡、辅助驾驶未接管且无召唤信号时允许。车辆状态过期或原车信号活跃时暂停，每个窗口最多 120 秒、40 帧。
- **灯光与喇叭**　在「功能 → 灯光」配置开门双闪、倒车双闪和长按 1 秒触发的脉冲喇叭。打转向时可取消本次自动双闪，或在转向结束后按需恢复。

## 选择固件

适用于 ESP32-P4 `postv3` 板卡。下载前请核对闪存容量和分区布局。已发布的 c20 文件沿用旧项目前缀，按下表中的后缀选择即可。

| 使用场景 | 文件后缀 |
| --- | --- |
| 网页 OTA 更新，16 MB 与 32 MB 共用 | `-OTA.bin` |
| 16 MB 板 USB 全量刷写 | `-FULL-16M.merged.bin` |
| 32 MB 板 USB 全量刷写 | `-FULL-32M.merged.bin` |

网页升级只选 `-OTA.bin`。发布页提供 `SHA256SUMS` 供核对文件。下载 [dashboard_demo.html](dashboard_demo.html) 后用浏览器打开，即可通过模拟数据预览界面。

> [!WARNING]
> 本项目会向车辆 CAN 总线发送指令。请先在隔离台架验证。离车泊入仍属实验功能，网页显示已发送请求无法确认车辆接管或停稳，请勿离车测试。

## 开发

将仓库克隆到 `P4CAN-NEO` 目录，用 Arduino 打开 [P4CAN-NEO.ino](P4CAN-NEO.ino)。修改网页后运行 `python3 tools/build_dashboard.py` 和 `python3 tools/build_demo.py`。推送到 `main` 会触发[单元测试和双容量编译](.github/workflows/build-firmware.yml)，正式固件以 Releases 为准。

## 致谢

感谢以下作者和项目为 P4CAN-NEO 提供基础与参考。

- [@06066060606060（XBmod）](https://github.com/06066060606060/P4can-universal-unlock) 提供 P4-CAN Universal 原始项目、三路 CAN 框架和车辆档案。
- [@AmenYang](https://github.com/AmenYang/P4-CAN-Universal-v3.35.3) 维护本项目直接基于的 AMEN 分支，完善了双语面板、灯光和诊断功能。
- [@kl79613](https://github.com/kl79613/P4Can-automatic-shifting) 提供 SmartShift 自动换挡模块。
- [@VictorHall6055](https://github.com/VictorHall6055/P4can-universal-noreboot-plus) 和 [@ldchenzee](https://github.com/ldchenzee/P4CAN-PureEdition) 的项目为启动任务调度、驻车判断和诊断设计提供了参考。
- 感谢 Espressif 的 [ESP-IDF](https://github.com/espressif/esp-idf) 和 [Arduino-ESP32](https://github.com/espressif/arduino-esp32)，以及所有参与测试、反馈问题的车友。

[GPL-3.0-or-later](LICENSE) · 第三方组件保留各自的版权和许可声明。
