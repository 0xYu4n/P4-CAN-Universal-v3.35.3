#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "drive_assist_extra_pure.h"

using portMUX_TYPE = int;
using esp_err_t = int;
constexpr int portMUX_INITIALIZER_UNLOCKED = 0, pdTRUE = 1, ESP_OK = 0;
constexpr uint8_t P4_BODY = 0, P4_CHASSIS = 1, STALK_IDLE = 0, TURN_SIGNAL_STALK = 1;
constexpr uint8_t TESLA_GEAR_R = 2, TESLA_GEAR_N = 3, TESLA_GEAR_D = 4;
#define pdMS_TO_TICKS(x) (x)

int canTxBarrierMutex = 1, stateMux = 0, nagCtxMux = 0, blinkAMux = 0;
bool held = false, ready = true, passive = false, canTxAdministrativeHold = false, admission = true;
uint32_t now = 1000;
struct { uint32_t epoch = 3; } canTxBarrierState;
bool gateAPActive = false, dasAutopilotStateValid = true;
uint8_t dasAutopilotState4 = 0, gear118Raw = TESLA_GEAR_D, activeTurn = 0, activeTurnSignalVariant = 1;
uint32_t lastDASStatusMillis = 1000, gear118Ms = 1000;
struct { bool vehicleSpeedValid = true; uint32_t lastVehicleSpeedMs = 1000; uint16_t vehicleSpeedRaw = 1000; } nagCtx;
struct { uint8_t pendingDir = 0; } blinkerTxRequestState;
struct FeifanBodySnapshot {
  bool valid102=false,valid103=false,flOpen=false,frOpen=false,rlOpen=false,rrOpen=false;
  uint32_t last102Ms=0,last103Ms=0;
  bool valid129 = false;
  uint32_t last129Ms = 0;
  int16_t steeringDeciDeg = 0;
  bool valid3F5 = false;
  uint32_t last3F5Ms = 0;
  bool turnLeftOn = false;
  bool turnRightOn = false;
  bool hazardOn = false;
  uint8_t hazardSource = 0;
};
FeifanBodySnapshot feifanBodySnapshot() { return FeifanBodySnapshot{}; }

void portENTER_CRITICAL(int *) {}
void portEXIT_CRITICAL(int *) {}
int xSemaphoreTake(int, int) { if (held) return 0; held = true; return 1; }
void xSemaphoreGive(int) { assert(held); held = false; }
uint32_t millis() { return now; }
bool canUsbPassive() { return passive; }
bool p4CanAllRunning() { return ready; }
uint8_t p4CanBusB() { return 1; }
bool twaiNonSummonAdmissionOpen() { return admission; }
void vTaskDelay(int) {}

struct CanFrame { uint32_t can_id = 0; uint8_t can_dlc = 0, bus = 0, data[8] = {}; };
std::vector<CanFrame> sent;
bool txSuccess = true;
int p4CanSendFrame(const CanFrame *f) { assert(held); sent.push_back(*f); return txSuccess ? 0 : -1; }

std::map<std::string, uint32_t> nvsStore;
bool writeOk = true;
struct Preferences {
  bool begin(const char *, bool) { return true; }
  uint32_t getUInt(const char *k, uint32_t def) { return nvsStore.count(k) ? nvsStore[k] : def; }
  size_t putUInt(const char *k, uint32_t v) { if (!writeOk) return 0; nvsStore[k] = v; return 4; }
  void end() {}
};

#include "fakes/eap_settings_fake.h"

#include "runtime_gate_pure.h"
#include "lighting/lighting_runtime.h"

static void feedBody3E9() {
  uint8_t d[8] = {0xF1, 0x08, 0x20, 0x00, 0x00, 0x00, 0x30, 0x00};
  d[7] = teslaAdditiveChecksumPure(0x3E9u, d);
  lightingObserve(P4_BODY, 0x3E9u, 8, d, 3, now);
}

static void feedBrake39D(bool pressed, bool hard) {
  uint8_t d[8] = {};
  d[2] = pressed ? 2u : 0u;
  d[3] = hard ? 81u : 0u;
  lightingObserve(P4_CHASSIS, 0x39Du, 5, d, 3, now);
}

int main() {
  // ── 1. 测试 0x118 油门踏板与 0x266/0x2E5 逆变器功率解码 ──
  uint8_t d118[8] = {0, 0, 0, 0, 213, 0, 0, 0}; // 213 * 0.4 = 85.2% -> 85%
  assert(driveExtraDecodeAccelPedalPctPure(d118, 8) == 85u);

  uint8_t pPos[8] = {0x90, 0x01, 0, 0, 0, 0, 0, 0}; // 0x190 = 400 -> 200.0 kW = 2000 (0.1kW)
  assert(driveExtraDecodeInverterPowerKwX10Pure(pPos, 8) == 2000);
  uint8_t pNeg[8] = {0xEC, 0x07, 0, 0, 0, 0, 0, 0}; // 0x7EC -> sign-ext -20 -> -10.0 kW = -100
  assert(driveExtraDecodeInverterPowerKwX10Pure(pNeg, 8) == -100);

  // ── 2. 测试多挡动能回收校验 ──
  assert(DRIVE_REGEN_RAW_0 == 1u);  // 0% 用上游实车验证的 MINIMAL=1，不发 0
  assert(driveExtraRegenSanitizePure(DRIVE_REGEN_RAW_0) == 1u);
  assert(driveExtraRegenSanitizePure(0u) == 1u);   // custom.1~10 旧 NVS 值迁移
  assert(!driveExtraRegenSelectablePure(0u));     // 网页不再接受 0
  assert(driveExtraRegenSanitizePure(DRIVE_REGEN_RAW_25) == 5u);
  assert(driveExtraRegenSanitizePure(DRIVE_REGEN_RAW_50) == 10u);
  assert(driveExtraRegenSanitizePure(DRIVE_REGEN_RAW_75) == 15u);
  assert(driveExtraRegenSanitizePure(DRIVE_REGEN_RAW_100) == 20u);
  assert(driveExtraRegenSanitizePure(99u) == DRIVE_REGEN_RAW_STOCK);

  // ── 3. 测试地板油切运动状态机（80ms 防抖触发，松油门 4000ms 自动恢复）──
  DriveKickdownPure kd = {};
  assert(!driveKickdownStepPure(kd, true, true, 86u, 85u, 1000u) && !kd.active);
  assert(!driveKickdownStepPure(kd, true, true, 88u, 85u, 1050u) && !kd.active);
  assert(driveKickdownStepPure(kd, true, true, 90u, 85u, 1080u) && kd.active && kd.triggerCount == 1u);
  // 油门回落到 30%，3999ms 仍保持运动模式
  assert(!driveKickdownStepPure(kd, true, true, 30u, 85u, 2000u) && kd.active);
  assert(!driveKickdownStepPure(kd, true, true, 30u, 85u, 5999u) && kd.active);
  // 满 4000ms 自动恢复舒适模式
  assert(driveKickdownStepPure(kd, true, true, 30u, 85u, 6000u) && !kd.active);

  // ── 4. 测试 0-100 km/h 零百计时器 + 峰值功率 ──
  DriveDragTimerPure drag = {};
  driveDragTimerStepPure(drag, true, 0, 0, 1000u);
  assert(drag.state == DRIVE_DRAG_IDLE);
  driveDragTimerStepPure(drag, true, 0, 0, 1300u);
  assert(drag.state == DRIVE_DRAG_READY);
  driveDragTimerStepPure(drag, true, 200, 1800, 1500u); // 起步 (2.0 km/h)
  assert(drag.state == DRIVE_DRAG_RUNNING);
  driveDragTimerStepPure(drag, true, 6100, 3200, 3900u); // 2.40s 破 60
  assert(drag.last0To60Ms == 2400u);
  driveDragTimerStepPure(drag, true, 10100, 3500, 5850u); // 4.35s 破 100
  assert(drag.state == DRIVE_DRAG_FINISHED);
  assert(drag.last0To60Ms == 2400u && drag.best0To60Ms == 2400u);
  assert(drag.last0To100Ms == 4350u && drag.best0To100Ms == 4350u);
  assert(drag.runPeakPowerKwX10 == 3500);
  // 再次停稳并轻微起步（未破 60）时，上一次的 0-60 / 0-100 成绩必须保留不消失
  driveDragTimerStepPure(drag, true, 0, 0, 7000u);
  driveDragTimerStepPure(drag, true, 0, 0, 7400u);
  assert(drag.state == DRIVE_DRAG_READY);
  driveDragTimerStepPure(drag, true, 200, 500, 7600u);
  assert(drag.state == DRIVE_DRAG_RUNNING);
  assert(drag.last0To60Ms == 2400u && drag.last0To100Ms == 4350u);

  // ── 5. 测试倒车自动双闪（0x3E9 d0 bits 3..2 == 0x04，且不破坏 d0 bits 1..0）──
  lightingState = {};
  sent.clear();
  now = 1000;
  feedBody3E9();
  lightingReverseHazard = true;
  lightingHardBrakeHazard = false;
  gear118Raw = TESLA_GEAR_R;
  gear118Ms = now;
  lightingService();
  assert(lightingState.autoHazardActive);
  assert(!sent.empty() && sent.back().can_id == 0x3E9u);
  assert((sent.back().data[0] & 0x0Cu) == 0x04u); // hazard ON
  assert((sent.back().data[0] & 0x03u) == 0x01u); // 原厂低 2 位保持不变

  // 退出 R 挡超过 250ms 后自动关闭双闪
  now = 1300;
  gear118Raw = TESLA_GEAR_D;
  gear118Ms = now;
  lightingService();
  assert(!lightingState.autoHazardActive);
  assert((sent.back().data[0] & 0x0Cu) == 0x00u);

  // ── 6. 测试急刹自动双闪（D 挡 >= 30 km/h 急刹保持 3 秒）──
  lightingReverseHazard = false;
  lightingHardBrakeHazard = true;
  now = 2000;
  gear118Raw = TESLA_GEAR_D;
  gear118Ms = now;
  nagCtx.lastVehicleSpeedMs = now;
  nagCtx.vehicleSpeedRaw = 2000; // > 30 km/h
  feedBody3E9();
  feedBrake39D(true, true);
  lightingService();
  assert(lightingState.autoHazardActive);
  assert((sent.back().data[0] & 0x0Cu) == 0x04u);

  // 松开刹车 1 秒后仍保持双闪
  now = 3000;
  gear118Ms = now;
  nagCtx.lastVehicleSpeedMs = now;
  feedBrake39D(false, false);
  lightingService();
  assert(lightingState.autoHazardActive);

  // 满 3 秒后自动熄灭双闪
  now = 5050;
  gear118Ms = now;
  nagCtx.lastVehicleSpeedMs = now;
  feedBody3E9();
  feedBrake39D(false, false);
  lightingService();
  assert(!lightingState.autoHazardActive);
  assert((sent.back().data[0] & 0x0Cu) == 0x00u);

  // ── 7. 测试 P 挡长按主驾照明灯（0x3E2 byte1 bit6）3 秒切换临时 EAP + 双闪确认 ──
  lightingHardBrakeHazard = false;
  fakeEapReboot();
  lightingState.mapEap = {};
  now = 10000;
  gear118Raw = TESLA_GEAR_D; // D 挡绝不允许触发
  gear118Ms = now;
  uint8_t mapBtnOn[7] = {0x00, 0x40, 0, 0, 0, 0, 0};
  uint8_t mapBtnOff[7] = {0x00, 0x00, 0, 0, 0, 0, 0};
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, mapBtnOn, 3, now);
  for (int i = 1; i <= 35; ++i) {
    now = 10000u + static_cast<uint32_t>(i * 100);
    gear118Ms = now;
    lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, mapBtnOn, 3, now);
    lightingService();
  }
  assert(!lightingEapActiveNow()); // D 挡长按 3.5s 绝不触发

  // 松手并切回 P 挡，再长按 3 秒 -> 开启临时 EAP + 双闪 2 下（4 边沿）
  now = 14000;
  gear118Raw = 1u; // TESLA_GEAR_P
  gear118Ms = now;
  feedBody3E9();
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, mapBtnOff, 3, now);
  lightingService();
  now = 14100;
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, mapBtnOn, 3, now);
  for (int i = 1; i <= 29; ++i) {
    now = 14100u + static_cast<uint32_t>(i * 100);
    gear118Ms = now;
    lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, mapBtnOn, 3, now);
    lightingService();
    assert(!lightingEapActiveNow());
  }
  now = 17100; // 满 3000ms
  gear118Ms = now;
  feedBody3E9();
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, mapBtnOn, 3, now);
  lightingService();
  assert(lightingEapActiveNow());
  assert(lightingState.mapEap.hazardAckEdgesLeft == 4u);
  assert(lightingState.autoHazardActive);
  assert((sent.back().data[0] & 0x0Cu) == 0x04u);

  // 松手后再长按 3 秒 -> 关闭临时 EAP + 双闪 1 下（2 边沿）
  now = 18500;
  gear118Ms = now;
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, mapBtnOff, 3, now);
  lightingService();
  now = 18600;
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, mapBtnOn, 3, now);
  for (int i = 1; i <= 30; ++i) {
    now = 18600u + static_cast<uint32_t>(i * 100);
    gear118Ms = now;
    if (i == 30) feedBody3E9();
    lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, mapBtnOn, 3, now);
    lightingService();
  }
  assert(!lightingEapActiveNow());
  assert(lightingState.mapEap.hazardAckEdgesLeft == 2u);

  // ── 7b. 测试 P 挡长按副驾（右侧）照明灯（0x3E2 byte1 bit7）3 秒切换「每次上电自动」EAP ──
  {
    uint8_t frOn[7] = {0x00, 0x80, 0, 0, 0, 0, 0};
    uint8_t frOff[7] = {0x00, 0x00, 0, 0, 0, 0, 0};
    auto holdRight = [&](uint32_t from, uint8_t gear, uint32_t ms) {
      gear118Raw = gear;
      now = from; gear118Ms = now;
      lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, frOff, 3, now);
      lightingService();
      now = from + 100;
      lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, frOn, 3, now);
      for (uint32_t t = 100; t <= ms; t += 100) {
        now = from + 100 + t; gear118Ms = now; feedBody3E9();
        lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, frOn, 3, now);
        lightingService();
      }
      now += 100; gear118Ms = now;
      lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 7, frOff, 3, now);
      lightingService();
    };
    fakeEapReboot();
    lightingState.mapEap = {};
    lightingState.mapEapR = {};
    assert(lightingCurrentEapMode() == EAP_MODE_OFF);

    // D 挡长按 3.5 秒：绝不触发
    holdRight(30000, TESLA_GEAR_D, 3500);
    assert(lightingCurrentEapMode() == EAP_MODE_OFF && !lightingEapPersistedNow());

    // P 挡按 2.5 秒：未满 3 秒不触发
    holdRight(40000, 1u, 2500);
    assert(lightingCurrentEapMode() == EAP_MODE_OFF);

    // P 挡长按 3 秒：开启「每次上电自动」，写 NVS，双闪 2 下
    lightingState.mapEap.hazardAckEdgesLeft = 0;
    holdRight(50000, 1u, 3000);
    assert(lightingCurrentEapMode() == EAP_MODE_PERSISTENT && lightingEapPersistedNow());
    assert(lightingState.mapEap.hazardAckEdgesLeft >= 3u);   // 4 边沿起步，期间已走 0-1 个边沿
    assert(eapSessionOverride == EAP_OVERRIDE_NONE);

    // 断电重启后仍保持开启
    fakeEapReboot();
    lightingState.mapEap = {};
    lightingState.mapEapR = {};
    assert(lightingCurrentEapMode() == EAP_MODE_PERSISTENT);

    // 左侧临时关闭后，再按右侧：重新开启（清除临时覆盖）
    lightingApplyEapRuntime(false, now, false);
    assert(!lightingEapActiveNow() && lightingEapPersistedNow());
    holdRight(60000, 1u, 3000);
    assert(lightingCurrentEapMode() == EAP_MODE_PERSISTENT && eapSessionOverride == EAP_OVERRIDE_NONE);

    // 再长按 3 秒：关闭并写 NVS，双闪 1 下；重启后仍关闭
    lightingState.mapEap.hazardAckEdgesLeft = 0;
    holdRight(70000, 1u, 3000);
    assert(lightingCurrentEapMode() == EAP_MODE_OFF && !lightingEapPersistedNow());
    assert(lightingState.mapEap.hazardAckEdgesLeft >= 1u && lightingState.mapEap.hazardAckEdgesLeft <= 2u);
    fakeEapReboot();
    assert(lightingCurrentEapMode() == EAP_MODE_OFF);

    // 一次长按只切换一次（按住 7 秒不会来回切）
    holdRight(80000, 1u, 7000);
    assert(lightingCurrentEapMode() == EAP_MODE_PERSISTENT);
    holdRight(90000, 1u, 3000);
    assert(lightingCurrentEapMode() == EAP_MODE_OFF);
    fakeEapReboot();
    lightingState.mapEap = {};
    lightingState.mapEapR = {};
  }

  // ── 8. 测试 EAP 三挡模式（0=关闭, 1=本次临时, 2=每次上电自动）──
  assert(lightingSetEapMode(1u) && lightingCurrentEapMode() == 1u && !lightingEapPersistedNow());
  assert(lightingSetEapMode(2u) && lightingCurrentEapMode() == 2u && lightingEapPersistedNow());
  assert(lightingSetEapMode(0u) && lightingCurrentEapMode() == 0u && !lightingEapPersistedNow());

  std::cout << "test_drive_extra_host PASSED\n";
  return 0;
}
