// P4CAN-NEO - Model 3/Y / Model YL firmware based on P4-CAN Universal

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <nvs_flash.h>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <freertos/semphr.h>
#include <Update.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>
#include <BLESecurity.h>
#if defined(CONFIG_BLUEDROID_ENABLED)
#include <esp_gap_ble_api.h>
#elif defined(CONFIG_NIMBLE_ENABLED)
#include <host/ble_gap.h>
#include <host/ble_store.h>
#include <nimble/nimble_port.h>
#endif
#include "driver/twai.h"
#include "pin_config.h"

#ifndef P4CAN_SERIAL_DIAGNOSTICS
#define P4CAN_SERIAL_DIAGNOSTICS 0
#endif
#include "serial_diag.h"
#if P4CAN_SERIAL_DIAGNOSTICS
#error "USB CAN logger requires diagnostics disabled to preserve protocol framing"
#endif
#if !ARDUINO_USB_MODE || !ARDUINO_USB_CDC_ON_BOOT
#error "USB CAN logger requires Hardware CDC and JTAG with CDC on boot"
#endif
#include "index_html.h"
#include "lab_fonts.h"
#include "dashboard_icon.h"
#include "p4_twai_diag.h"
#include "p4_twai_error_decode_pure.h"
#include "can_error_hooks.h"
#include "vehicle_profile.h"
#include "r79_timing_capture.h"
#define P4_R79_TIMING_GATE_REJECTED(bus, frame, wait, result) p4R79TimingGateRejected(bus, frame, wait, result)
#define P4_R79_TIMING_GATE_REASON(bus, frame, wait, result, reason) p4R79TimingGateRejected(bus, frame, wait, result, reason, p4CanReadinessMask())
#define P4_R79_TIMING_RX(bus, frame) p4R79TimingRx(bus, frame)
#define P4_R79_TIMING_TX_BEGIN(bus, frame, wait) p4R79TimingTxBegin(bus, frame, wait, p4CanReadinessMask())
#define P4_R79_TIMING_TX_END(token, frame, result, called) p4R79TimingTxEnd(token, frame, result, called)
#include "p4_can.h"
#include "can_gpio_runtime.h"
#include "r79_timing_driver.h"
#include "esp32-hal-hosted.h"
#include "p4_network.h"
#include "p4_uplink.h"
#include "summon_state_pure.h"
#include "auto_blinker_pure.h"
#include "runtime_gate_pure.h"
#include "can_task_diagnostics_pure.h"
#include "can_research_capture_pure.h"
#include "das_status_pure.h"
#include "ap_display_hold_pure.h"
#include "mode_h_pure.h"
#include "pedal_map_session_pure.h"
#include "ulc_compositor_pure.h"
#include "feature_config_migration_pure.h"
#include "can_busoff_persistence_pure.h"
#include "auto_lane_change_enable_pure.h"
#include "country_override_pure.h"
#include "nvs_keep_ble_reset_pure.h"
#include "tsl9_input_scheduler_pure.h"
#include "driver_window_lab_pure.h"
#include "preheat_pure.h"
#include "driver_monitor_capture_pure.h"
#include "r79_fixed_policy_pure.h"
#include "r79_dms_composition_pure.h"
#include "tsl9_hands_on_0x399_pure.h"
#include "fixed_point_pure.h"
#include "text_format_arduino.h"
#include "json_writer_arduino.h"
#include "feifan_battery.h"   // BMS 只读解析（首页电池卡数据源）
#include "feifan_body_state.h" // 车身门盖/转向角/CAN胎压只读解析
#include "scroll_gear_pure.h"   // 滚轮换挡安全判定（刹车 + 零速 + 数据新鲜）
#include "eap_session_pure.h"   // EAP 本次临时/持久 覆盖层纯逻辑
#include "drive_assist_extra_pure.h" // 多挡动能回收 / 地板油切运动 / 零百与电机功率纯逻辑

#ifndef FW_CUSTOM_REV
#define FW_CUSTOM_REV "c20"
#endif
#define FW_VERSION "v3.35.3-" FW_CUSTOM_REV

#include "continuous_ap_fsm_pure.h"
#include "p4can_core_state.h"
#include "p4can_forward.h"
#include "can_usb_logger.h"
#include "can_research_capture.h"
#include "driver_monitor_capture.h"
#include "s3xy_ble.h"
#include "can_core.h"
#include "can_busoff_persistence.h"
#include "vehicle_logic.h"
#include "automatic_shift/gear_shift_runtime.h"
#include "lighting/lighting_runtime.h"
#include "drive_assist_extra.h"
#include "seat_memory.h"
#include "away_park.h"
#include "fsd_hide.h"
#include "continuous_ap_runtime.h"
#include "preheat_runtime.h"
#include "web_api.h"
#include "can_runtime.h"
#include "can_usb_logger_task.h"

static void p4BootNetTask(void *) {
  wifiApBootStart();
  BaseType_t retWeb = xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 1, &webTaskHandle, 0);
  if (retWeb != pdPASS) {
    P4CAN_SERIAL_PRINTF("Web task creation failed: %d\n", retWeb);
    restartP4CanSafely();
  }
  vTaskDelete(nullptr);
}

void setup() {
  const uint32_t diagnosticBootId = esp_random();
  p4TwaiDiagInit(diagnosticBootId);
  canDiagInit(diagnosticBootId);
  bootTime = millis();
  Serial.begin(115200);
  // 极速冷启动：移除开机空等 delay(300)+delay(100)，并将 Wi-Fi/BLE 协处理器
  // 初始化延后到 CAN 驱动和 0x331 免重启任务就绪之后，抢赢车机唤醒读配置窗口。
  canUsbLoadMode();
  setCanTxAdministrativeHold(false);

  rtcBootCount++;
#if P4CAN_SERIAL_DIAGNOSTICS
  esp_reset_reason_t reset_reason = esp_reset_reason();
  Serial.printf("\n=== P4-CAN Unified BOOT ===\n");
  Serial.printf("Reset reason: %d (%s)\n", reset_reason, resetReasonName(reset_reason));
  Serial.printf("RTC boot count: %lu\n", (unsigned long)rtcBootCount);
  if (reset_reason == ESP_RST_BROWNOUT) {
    Serial.println("WARNING: Brownout detected!");
  }
  Serial.printf("IDF version: %s\n", esp_get_idf_version());
#endif

  // NVS init. Universal v3.x never auto-erases a configured profile because of an
  // initialization error. An explicit first-Universal migration or Factory
  // Reset is the only path that erases the full NVS partition.
  esp_err_t err = nvs_flash_init();
  if (err != ESP_OK) {
    vehicleProfileNvsError = true;
    vehicleProfileSetupMode = true;
    P4CAN_SERIAL_PRINTF("NVS: Init failed %d (%s) -> SAFE SETUP MODE, no CAN/BLE\n",
                  (int)err, esp_err_to_name(err));
  } else {
    bool keepBleResetGuardActive = false;
    const bool keepBleResetGuardReadOk =
        resetNvsKeepBleGuardRead(keepBleResetGuardActive);
    const NvsKeepBleGuardBootActionPure keepBleBootAction =
        nvsKeepBleGuardBootActionPure(
            keepBleResetGuardReadOk, keepBleResetGuardActive);
    if (keepBleBootAction == NVS_KEEP_BLE_GUARD_SAFE_ERROR_PURE) {
      vehicleProfileNvsError = true;
      vehicleProfileSetupMode = true;
      P4CAN_SERIAL_PRINTLN("BLE-preserving reset guard unreadable -> SAFE SETUP MODE");
    } else if (keepBleBootAction == NVS_KEEP_BLE_GUARD_RECOVER_PURE) {
      if (!resetNvsKeepBleRecoverIfNeeded()) {
        vehicleProfileNvsError = true;
        P4CAN_SERIAL_PRINTLN("BLE-preserving reset recovery failed -> SAFE SETUP MODE");
      } else {
        P4CAN_SERIAL_PRINTLN("BLE-preserving reset recovered after interrupted reset");
      }
      vehicleProfileSetupMode = true;
    } else {
      CheckedPreferences profileProbe;
      bool universalInitialized = false;
      uint8_t storedProfile = VEHICLE_PROFILE_NONE;
      const bool profileProbeOpened =
          profileProbe.begin(VEHICLE_PROFILE_NAMESPACE, true);
      if (profileProbeOpened) {
        universalInitialized = profileProbe.getBool(VEHICLE_UNIVERSAL_INIT_KEY, false);
        storedProfile = profileProbe.getUChar(VEHICLE_PROFILE_KEY, VEHICLE_PROFILE_NONE);
        vehicleProfileMigrationNotice = profileProbe.getBool(VEHICLE_MIGRATION_NOTICE_KEY, false);
      }
      const bool profileProbeReadOk = profileProbeOpened && profileProbe.ok();
      profileProbe.end();

      if (!profileProbeReadOk) {
        vehicleProfileNvsError = true;
        vehicleProfileSetupMode = true;
        P4CAN_SERIAL_PRINTLN("Vehicle profile read failed -> SAFE SETUP MODE, preserving NVS");
      } else if (!vehicleProfileValid(storedProfile)) {
        if (!universalInitialized) {
          P4CAN_SERIAL_PRINTLN("Universal first boot: erasing previous NVS configuration...");
          if (P4_CAN_DIAG_NVS_WRITE(5, nvs_flash_erase()) == ESP_OK && nvs_flash_init() == ESP_OK &&
              vehicleProfileWriteBootstrapMarker(true)) {
            vehicleProfileMigrationNotice = true;
          } else {
            vehicleProfileNvsError = true;
            P4CAN_SERIAL_PRINTLN("Universal migration erase/re-init failed -> SAFE SETUP MODE");
          }
        }
        vehicleProfileSetupMode = true;
      } else if (!vehicleProfileLoadFromNvs()) {
        vehicleProfileSetupMode = true;
        P4CAN_SERIAL_PRINTLN("Vehicle profile invalid/incomplete -> SAFE SETUP MODE");
      }
    }
  }

  // Respect a persisted master stop before any boot-time CAN transmission.
  p4MasterKillLoad();
  (void)p4CanGpioLoadAtBoot();

  canTxBarrierMutex = xSemaphoreCreateMutex();
  if (!canTxBarrierMutex) {
    P4CAN_SERIAL_PRINTLN("CAN TX recovery barrier allocation failed! Rebooting...");
    restartP4CanSafely();
  }

  // No valid profile means fail-closed setup mode: Wi-Fi/Web/OTA/profile
  // selection only. CAN controllers, CAN tasks, recovery supervisor and BLE
  // are not initialized.
  if (vehicleProfileSetupMode || vehicleProfileNvsError) {
    P4CAN_SERIAL_PRINTF("PROFILE SETUP MODE profile=%u nvsError=%s migrationNotice=%s\n",
                  (unsigned)activeVehicleProfile, vehicleProfileNvsError ? "YES" : "NO",
                  vehicleProfileMigrationNotice ? "YES" : "NO");
    if (!p4NetworkPrepare())
      Serial.println("[P4-CAN WiFi] HOSTED_PINS_FAILED: WiFi/BLE initialization blocked");
    wifiApBootStart();
    BaseType_t retWeb = xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 1, &webTaskHandle, 0);
    if (retWeb != pdPASS) {
      P4CAN_SERIAL_PRINTF("Web task creation failed in setup mode: %d\n", retWeb);
      restartP4CanSafely();
    }
    P4CAN_SERIAL_PRINTLN("BOOT SAFE SETUP MODE");
    return;
  }

  P4CAN_SERIAL_PRINTF("Vehicle Profile=%s CAN A=%s CAN B=%s Turn=%s\n",
                vehicleProfileName(activeVehicleProfile),
                activeProfileCanAName(),
                activeProfileCanBName(),
                turnSignalVariantName(activeTurnSignalVariant));

  // GPIO faults are separate from profile setup so the ordinary Settings page
  // remains available to repair wiring; never install CAN/start its tasks or BLE.
  if (!p4CanGpioValid) {
    Serial.printf("[P4-CAN] %s; WiFi/dashboard recovery only\n", p4CanGpioLastError);
    if (!p4NetworkPrepare())
      Serial.println("[P4-CAN WiFi] HOSTED_PINS_FAILED: WiFi/BLE initialization blocked");
    wifiApBootStart();
    const BaseType_t retWeb = xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 1, &webTaskHandle, 0);
    if (retWeb != pdPASS) restartP4CanSafely();
    return;
  }

  // ==== 开机提速：0x331 抢跑优先 ====
  // 1) 仅先加载 0x331 补发必需的配置（schema / featureCfg / eapNr），其余配置延后加载
  nvsSchemaRead();
  (void)(featureConfigMigrateToSchema2() && featureConfigMigrateToSchema3());
  featureCfgLoad();
  feifanEapNrLoad();

  // 2) 优先安装 CAN B（CHASSIS），就绪后立即抢发 0x331，不等另外两路 CAN 与 Wi-Fi
  P4CAN_SERIAL_PRINTLN("Driver-wake power detected. Starting CAN B for earliest 0x331...");
  const bool canBReady = p4CanInstall(p4CanBusB(), canUsbPassive(), TWAI_TX_QUEUE_LEN);
  twaiReady = canBReady && p4CanOnline[p4CanBusB()];
  Serial.printf("[P4-CAN] CAN%u %s TWAI%u TX%d RX%d %s: %s\n", p4CanBusB() + 1,
      p4CanRoleName(p4CanBusB()), p4CanBusB(), p4CanTxPins[p4CanBusB()], p4CanRxPins[p4CanBusB()],
      p4CanPassive[p4CanBusB()] ? "LISTEN_ONLY" : "NORMAL", esp_err_to_name(p4CanInitError[p4CanBusB()]));

  // 3) 安装其余两路 CAN，其余配置加载后再启动 Wi-Fi/Web
  bool allCanReady = canBReady;
  for (uint8_t bus = 0; bus < P4_CAN_COUNT; ++bus) {
    if (bus == p4CanBusB()) continue;
    const bool ready = p4CanInstall(bus, canUsbPassive(), 32);
    allCanReady = ready && allCanReady;
    Serial.printf("[P4-CAN] CAN%u %s TWAI%u TX%d RX%d %s: %s\n", bus + 1,
        p4CanRoleName(bus), bus, p4CanTxPins[bus], p4CanRxPins[bus],
        p4CanPassive[bus] ? "LISTEN_ONLY" : "NORMAL", esp_err_to_name(p4CanInitError[bus]));
  }
  nativeAReady = p4CanOnline[p4CanBusA()];
  // YL additional BODY is optional for VEHICLE R79; keep its failure visible
  // while allowing the required VEHICLE/PARTY pair to start normally.
  if (!allCanReady && !(activeProfileIsYl() && nativeAReady && twaiReady))
    restartP4CanSafely();
  canTwaiResetErrorAlertWindow();
  feifanEapNrBootPrime();
  canInitTime = millis();
  bootCaptureMarkOnce(&bootCapCanInitDoneMs);

  // 4) 加载其余功能配置（不影响 0x331 抢跑）
  feifanS3Load();
  fsdSettingsLoad();
  fsdHideLoad();
  gearShiftConfigLoad();
  serviceSettingsLoad();
  lightingSettingsLoad();
  driveExtraSettingsLoad();
  seatMemoryLoad();
  seatOccHoldLoad();
  continuousApControlLoad();
  nagCfgLoad();
  summonCfgLoad();
  ulcCfgLoadAndMigrate();
  retiredLabSpeedSettingsCleanup();
  visionControlCfgLoad();
  autoLaneChangeLabCfgLoadAndMigrate();
  countryOverrideCfgLoad();
  r79CfgLoad();
  s3xyAutoLoadConfig();
  nvsSchemaFinalize();
  canBusOffPersistenceLoad();
  preheatMenuLoad();
  if (labMenuEnabled) {
    researchCaptureInit();
    driverMonitorCaptureInit();
  } else {
    P4CAN_SERIAL_PRINTLN("CAN Research Capture: LAB OFF · resources not allocated");
    P4CAN_SERIAL_PRINTLN("Driver Monitoring Capture: LAB OFF · resources not allocated");
  }

  P4CAN_SERIAL_PRINTF("Nag mode=%u id=0x%03X torqueCount=%u enabled=%u\n",
    nagCfg.mode, nagCfg.targetId, nagCfg.torqueCount, nagCfg.enabled);
  P4CAN_SERIAL_PRINTLN("Summon Monitor=ALWAYS_ON (state/capture/priority only)");
  P4CAN_SERIAL_PRINTF("TLSSC enabled=%s highwayGate=%s (0x3FD mux0 bit38/39)\n",
                tlsscEnabled ? "true" : "false",
                tlsscHighwayGateEnabled ? "true" : "false");
  P4CAN_SERIAL_PRINTF("LAB enabled=%s ULC alcOff=%u blind=%u ulcOff=%u confirmTiming=%u legacyGate=AUTOSTEER policyGate=AP_ACTIVE\n",
                labMenuEnabled ? "ON" : "OFF",
                (unsigned)lab3f8AlcMode, (unsigned)lab3f8UlcBlindMode,
                (unsigned)lab3f8UlcOffHighwayMode, (unsigned)ulcNoConfirmTimingMode);
  P4CAN_SERIAL_PRINTF("R79 mode=1 bit19=0 bit47=%s bit18Mode=%u mode1WaitMode=%u mode1DelayMs=%u policy=DEFAULT_ON_MANUAL_DR_SUSPEND\n",
                r79Hw3Active() ? "STOCK" : "1", (unsigned)r79Bit18Policy,
                (unsigned)r79Mode1TxWaitMode, (unsigned)r79Mode1DelayMs);
  P4CAN_SERIAL_PRINTF("S3XY bluetooth=%s auto-connect=%s registry=%u/%u\n",
                s3xyBluetoothEnabled ? "ON" : "OFF",
                s3xyAutoEnabled ? "true" : "false",
                (unsigned)s3xyRegisteredCount(), (unsigned)S3XY_MAX_DEVICES);

  if (!recoveryStartCanTasks()) restartP4CanSafely();
  if(xTaskCreatePinnedToCore(gearShiftTask,"autoShift",12288,nullptr,2,nullptr,0)!=pdPASS)restartP4CanSafely();
  if(xTaskCreatePinnedToCore(feifanEapNrTask,"eapNr",4096,nullptr,3,nullptr,0)!=pdPASS)restartP4CanSafely();
  if(xTaskCreatePinnedToCore(lightingTask,"lighting",6144,nullptr,1,nullptr,0)!=pdPASS)restartP4CanSafely();
  if(xTaskCreatePinnedToCore(seatMemoryTask,"seatMem",4096,nullptr,1,nullptr,0)!=pdPASS)restartP4CanSafely();
  if(xTaskCreatePinnedToCore(awayParkTask,"awayPark",4096,nullptr,1,nullptr,0)!=pdPASS)restartP4CanSafely();
  bootCaptureMarkOnce(&bootCapCanTasksStartedMs);

  BaseType_t retSup = xTaskCreatePinnedToCore(canSupervisorTask, "canSup", 6144, nullptr, 3, &canSupervisorHandle, 0);
  if (retSup != pdPASS) {
    P4CAN_SERIAL_PRINTF("CAN supervisor task creation failed: %d\n", retSup);
    restartP4CanSafely();
  }

  P4CAN_SERIAL_PRINTF("[BOOT] CAN RX tasks started at %lu ms\n", (unsigned long)(millis() - bootTime));

  if (!p4NetworkPrepare())
    Serial.println("[P4-CAN WiFi] HOSTED_PINS_FAILED: WiFi/BLE initialization blocked");
  // Wi-Fi 慢路径（SDIO 握手 + C6/C5 启动）放到后台任务，避免在功能配置加载前开放写入
  {
    BaseType_t retNet = xTaskCreatePinnedToCore(p4BootNetTask, "netBoot", 8192, nullptr, 1, nullptr, 0);
    if (retNet != pdPASS) {
      P4CAN_SERIAL_PRINTLN("[BOOT] netBoot task creation failed; WiFi/web will start inline");
      wifiApBootStart();
      BaseType_t retWeb = xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 1, &webTaskHandle, 0);
      if (retWeb != pdPASS) {
        P4CAN_SERIAL_PRINTF("Web task creation failed: %d\n", retWeb);
        restartP4CanSafely();
      }
    }
  }

  // S3XY BLE task runs independently on core 0. If Bluetooth Master is OFF it
  // never initializes BLEDevice at all. If ON, the mapper remains lazy with no
  // saved target and auto-initializes for saved targets or explicit commands.
  if (s3xyBluetoothEnabled) {
    BaseType_t retS3xy = xTaskCreatePinnedToCore(s3xyMapperTask, "s3xyMap", 8192, nullptr, 1, &s3xyTaskHandle, 0);
    if (retS3xy != pdPASS) {
      P4CAN_SERIAL_PRINTF("S3XY mapper task creation failed: %d\n", retS3xy);
      // Mapping is diagnostic only; do not reboot or disturb proven CAN logic.
    }
  } else {
    s3xyTaskHandle = nullptr;
    P4CAN_SERIAL_PRINTLN("S3XY: OFF · BLE task not started");
  }

  P4CAN_SERIAL_PRINTLN("BOOT OK");
  canUsbStartTask();
  __atomic_fetch_add(&canUsbControllerEpoch, 1U, __ATOMIC_RELAXED);
}

void loop() {
#if P4CAN_SERIAL_DIAGNOSTICS
  static unsigned long lastBeatLog = 0;
  static uint32_t loopBeat = 0;
  loopBeat++;
  const unsigned long now = millis();

  if (now - lastBeatLog >= 5000) {
    lastBeatLog = now;
    const unsigned long canAgeMs = (lastCanFrameMs == 0) ? 999999 : (now - lastCanFrameMs);
    Serial.printf(
      "[BEAT] uptime=%lu loop=%lu canBeat=%lu canRxTotal=%lu webBeat=%lu canFrames=%lu canAgeMs=%lu nativeATxOk=%lu nativeATxFail=%lu sumTxOk=%lu sumTxFail=%lu heap=%u\n",
      now / 1000,
      (unsigned long)loopBeat,
      (unsigned long)canBeat,
      (unsigned long)canRxTotal(),
      (unsigned long)webBeat,
      (unsigned long)canRxTotal(),
      canAgeMs,
      (unsigned long)nativeATxOk,
      (unsigned long)nativeATxFail,
      (unsigned long)sumTxOk,
      (unsigned long)sumTxFail,
      ESP.getFreeHeap()
    );
  }
#endif
  p4UpLoop();
  vTaskDelay(pdMS_TO_TICKS(1000));
}
