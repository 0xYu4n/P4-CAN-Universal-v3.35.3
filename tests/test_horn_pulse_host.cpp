#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <map>
#include <string>
#include <vector>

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
  bool valid129 = false;
  uint32_t last129Ms = 0;
  int16_t steeringDeciDeg = 0;
  bool valid3F5 = false;
  uint32_t last3F5Ms = 0;
  bool turnLeftOn = false;
  bool turnRightOn = false;
  bool hazardOn = false;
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

struct String : std::string {
  using std::string::string;
  String(const std::string &s) : std::string(s) {}
  int toInt() const { return std::stoi(*this); }
};
struct {
  std::map<std::string, String> args;
  int status = 0;
  bool hasArg(const char *k) { return args.count(k) > 0; }
  String arg(const char *k) { return args[k]; }
  void send(int code, const char *, const String &) { status = code; }
} server;
struct JsonWriterArduino {
  JsonWriterArduino(String &) {}
  void boolean(const char *, bool) {}
  void u32(const char *, uint32_t) {}
  void string(const char *, const char *) {}
  void finish() {}
};
bool httpBoolArg(const char *k, bool &out) {
  auto v = server.arg(k);
  if (v != "0" && v != "1") return false;
  out = (v == "1");
  return true;
}
#include "lighting/lighting_web.h"

static void sendStock273() {
  uint8_t d[8] = {0x81, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  lightingObserve(P4_BODY, LIGHTING_ID_VEHICLE_CONTROL, 8, d, 3, now);
}

static void sendStockHorn(bool pressed) {
  uint8_t d[8] = {static_cast<uint8_t>(pressed ? 0x04u : 0x00u), 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77};
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_SWITCH, 8, d, 3, now);
}

int main() {
  lightingState = {};
  sent.clear();
  // 默认关闭：未开启时长按 3 秒松手绝不鸣笛
  lightingSettingsLoad();
  assert(lightingHornPulse == false);
  now = 500;
  sendStock273();
  for (int i = 0; i <= 30; ++i) { now = 500u + static_cast<uint32_t>(i * 100); sendStockHorn(true); lightingService(); }
  now = 3700; sendStockHorn(false); lightingService();
  assert(!lightingState.hornPulse.active && sent.empty());
  lightingState = {};
  lightingHornPulse = true;
  now = 1000;
  sendStock273();
  sendStockHorn(true);
  lightingService();
  assert(!lightingState.hornPulse.active && sent.empty());

  // 按住满 2000ms 时只 arm，尚未松手不抢发 0x273
  for (int i = 1; i <= 20; ++i) {
    now = 1000u + static_cast<uint32_t>(i * 100);
    sendStockHorn(true);
    lightingService();
  }
  assert(lightingState.hornPulse.armedForRelease && !lightingState.hornPulse.active);

  // 松手瞬间立刻激活 0x3C2 MUX0 脉冲鸣笛，首拍 ON (d0 bit2 = 0x04)
  now = 3050;
  sendStockHorn(false);
  lightingService();
  assert(lightingState.hornPulse.active);
  assert(!sent.empty() && sent.back().can_id == LIGHTING_ID_VCLEFT_SWITCH);
  assert((sent.back().data[0] & LIGHTING_3C2_HORN_MASK) == LIGHTING_3C2_HORN_MASK);

  // 回显自身发出的 ON 帧绝不能误判为用户按喇叭取消
  auto echoOn = sent.back();
  now = 3060;
  lightingObserve(P4_BODY, echoOn.can_id, echoOn.can_dlc, echoOn.data, 3, now);
  assert(lightingState.hornPulse.active);

  // 100ms 后翻转为 OFF (d0 bit2 = 0x00)
  now = 3150;
  lightingService();
  assert(lightingState.hornPulse.active);
  assert((sent.back().data[0] & LIGHTING_3C2_HORN_MASK) == 0x00u);

  // 再过 120ms 翻转为 ON (d0 bit2 = 0x04)
  now = 3270;
  lightingService();
  assert(lightingState.hornPulse.active);
  assert((sent.back().data[0] & LIGHTING_3C2_HORN_MASK) == LIGHTING_3C2_HORN_MASK);

  // 模板过期（>1500ms 未收到车端 0x3C2 MUX0）时绝不再用旧模板发帧
  {
    LightingRuntime saved = lightingState;
    const uint32_t savedNow = now;
    const size_t before = sent.size();
    now = savedNow + 1600u;  // 期间没有任何车端 MUX0 帧
    lightingService();
    assert(sent.size() == before);
    lightingState = saved;
    now = savedNow;
  }

  // 再轻按一下喇叭（超过 25ms 或非回显）立即取消并发送释放帧 (d0 bit2 = 0x00)
  now = 3310;
  sendStockHorn(true);
  lightingService();
  assert(!lightingState.hornPulse.active);
  assert((sent.back().data[0] & LIGHTING_3C2_HORN_MASK) == 0x00u);
  const size_t afterCancel = sent.size();
  now = 3350;
  sendStockHorn(false);
  lightingService();
  assert(sent.size() == afterCancel);

  // ── 诊断：帧间隔 / 按住时长 / 脉冲启停统计 ──
  {
    LightingHornDiagPure d = {};
    uint8_t a[8] = {0x00, 1, 2, 3, 4, 5, 6, 7}, b[8] = {0x04, 1, 2, 3, 4, 5, 6, 7};
    lightingHornDiagObservePure(d, false, a, 1000);
    lightingHornDiagObservePure(d, true, b, 1100);
    lightingHornDiagObservePure(d, true, b, 1300);
    lightingHornDiagObservePure(d, false, a, 3400);
    assert(d.mux0Frames == 4 && d.pressedFrames == 2);
    assert(d.minGapMs == 100 && d.maxGapMs == 2100 && d.lastGapMs == 2100);
    assert(d.pressEdges == 1 && d.releaseEdges == 1 && d.lastHoldMs == 2300 && d.maxHoldMs == 2300);
    assert(d.distinctCount == 2 && d.distinct[0][0] == 0x00 && d.distinct[1][0] == 0x04);
    lightingHornDiagStepPure(d, true, false, false);
    lightingHornDiagStepPure(d, false, false, true);
    lightingHornDiagStepPure(d, false, false, false);
    assert(d.staleResets == 1 && d.pulseStarts == 1 && d.pulseStops == 1);
  }

  // ── 复现推测的根因：车端 MUX0 帧间隔 > 600ms 时，长按 3 秒也不会启动脉冲 ──
  {
    lightingState = {};
    lightingHornDiag = {};
    lightingHornPulse = true;
    sent.clear();
    now = 50000;
    sendStock273();
    sendStockHorn(true);            // 按下
    for (int i = 1; i <= 30; ++i) { // 按住 3 秒，期间每 100ms 跑服务，但车端帧每 1000ms 才来一帧
      now = 50000u + static_cast<uint32_t>(i * 100);
      if (i % 10 == 0) sendStockHorn(true);
      lightingService();
    }
    now = 53100; sendStockHorn(false);  // 松开
    lightingService();
    assert(!lightingState.hornPulse.active);      // 现有逻辑下确实不触发
    assert(lightingHornDiag.staleResets >= 1);    // 诊断能把原因暴露出来
    assert(lightingHornDiag.pulseStarts == 0);
    assert(lightingHornDiag.maxGapMs >= 1000);
  }

  // ── 网页「测试脉冲」：跳过长按识别，2 秒脉冲后自动释放 ──
  {
    lightingState = {};
    lightingHornDiag = {};
    lightingHornPulse = false;  // 即使开关关闭，测试按钮也可用
    sent.clear();
    now = 60000;
    server.args = {{"hornPulseTest", "1"}};
    httpLightingUpdate();
    assert(server.status == 409);  // 未收到车端 MUX0 模板时拒绝
    sendStock273();
    sendStockHorn(false);
    httpLightingUpdate();
    assert(server.status == 200 && lightingState.hornPulse.active && lightingState.hornPulseTestUntilMs != 0u);
    bool sawOn = false, sawOff = false;
    for (int i = 1; i <= 19; ++i) {
      now = 60000u + static_cast<uint32_t>(i * 100);
      if (i % 2 == 0) sendStockHorn(false);  // 车端每 200ms 一帧，模板保持新鲜
      lightingService();
      assert(lightingState.hornPulse.active);
      const bool on = (sent.back().data[0] & LIGHTING_3C2_HORN_MASK) != 0u;
      sawOn = sawOn || on; sawOff = sawOff || !on;
    }
    assert(sawOn && sawOff);  // 确实在 响/停 之间切换
    now = 62010;
    sendStockHorn(false);
    lightingService();
    assert(!lightingState.hornPulse.active && lightingState.hornPulseTestUntilMs == 0u);
    assert((sent.back().data[0] & LIGHTING_3C2_HORN_MASK) == 0u);  // 释放帧
    assert(lightingHornDiag.pulseStarts == 1 && lightingHornDiag.pulseStops == 1 && lightingHornDiag.txOk > 0);
    lightingState = {};
    sent.clear();
  }

  // Web API 与 NVS 持久化测试
  server.args = {{"hornPulse", "0"}};
  httpLightingUpdate();
  assert(server.status == 200 && lightingHornPulse == false);
  lightingHornPulse = true;
  lightingSettingsLoad();
  assert(lightingHornPulse == false);

  server.args = {{"hornPulse", "1"}};
  httpLightingUpdate();
  assert(server.status == 200 && lightingHornPulse == true);
  lightingHornPulse = false;
  lightingSettingsLoad();
  assert(lightingHornPulse == true);

  // ── EAP 三模式开关 + NVS 持久化 + 重启还原 + P 档照明灯手势全链路验证 ──
  auto simulateReboot = [&]() {
    fakeEapReboot();
    lightingSettingsLoad();
  };

  // 1) 模拟旧版 NVS 里开着永久 EAP（被封车辆 + TLSSC 恢复 + chinaRestore + 免重启）
  featureCfgNvsBanned = true; featureCfgNvsRestore = true; nvsChinaRestore = true; nvsEapNrOn = true;
  simulateReboot();
  assert(lightingCurrentEapMode() == 2u);
  assert(bannedCar && tlsscRestoreEnabled && chinaRestoreEnabled && eapNrEnabled);

  // 2) 网页切「关闭 (0)」必须彻底清掉全部运行时和 NVS 持久化标志
  server.args = {{"eapMode", "0"}};
  httpLightingUpdate();
  assert(server.status == 200);
  assert(!bannedCar && !tlsscRestoreEnabled && !chinaRestoreEnabled && !eapNrEnabled);
  assert(!featureCfgNvsBanned && !featureCfgNvsRestore && !nvsChinaRestore && !nvsEapNrOn);
  assert(lightingCurrentEapMode() == 0u);
  // 模拟重启：必须保持完全关闭
  simulateReboot();
  assert(!bannedCar && !tlsscRestoreEnabled && !chinaRestoreEnabled && !eapNrEnabled);
  assert(lightingCurrentEapMode() == 0u);

  // 3) 网页切「本次临时开启 (1)」：内存立即拉起，但 NVS 保持关闭，重启自动回关闭
  const uint32_t wakesBefore = eapNrWakeCalls;
  server.args = {{"eapMode", "1"}};
  httpLightingUpdate();
  assert(server.status == 200);
  assert(bannedCar && tlsscRestoreEnabled && chinaRestoreEnabled && eapNrEnabled);
  assert(!featureCfgNvsBanned && !featureCfgNvsRestore && !nvsChinaRestore && !nvsEapNrOn);
  assert(lightingCurrentEapMode() == 1u);
  assert(eapNrWakeCalls > wakesBefore);
  simulateReboot();
  assert(!bannedCar && !tlsscRestoreEnabled && !chinaRestoreEnabled && !eapNrEnabled);
  assert(lightingCurrentEapMode() == 0u);

  // 4) 网页切「永久自动开启 (2)」：内存与 NVS 均开启，重启后保持开启
  server.args = {{"eapMode", "2"}};
  httpLightingUpdate();
  assert(server.status == 200);
  assert(bannedCar && tlsscRestoreEnabled && chinaRestoreEnabled && eapNrEnabled);
  assert(featureCfgNvsBanned && featureCfgNvsRestore && nvsChinaRestore && nvsEapNrOn);
  assert(lightingCurrentEapMode() == 2u);
  simulateReboot();
  assert(bannedCar && tlsscRestoreEnabled && chinaRestoreEnabled && eapNrEnabled);
  assert(lightingCurrentEapMode() == 2u);

  // 5) 切回关闭后，测试 P 档长按主驾照明灯 3 秒切换本次临时 EAP（不写 NVS）
  server.args = {{"eapMode", "0"}};
  httpLightingUpdate();
  assert(lightingCurrentEapMode() == 0u);
  gear118Raw = 1u; // P 档
  now = 10000;
  gear118Ms = now;
  uint8_t mapPressed[8] = {0x00, 0x40, 0, 0, 0, 0, 0, 0};
  uint8_t mapReleased[8] = {0x00, 0x00, 0, 0, 0, 0, 0, 0};
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 8, mapPressed, 3, now);
  lightingService();
  assert(!bannedCar && !tlsscRestoreEnabled);
  now = 13050;
  gear118Ms = now;
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 8, mapPressed, 3, now);
  lightingService();
  assert(bannedCar && tlsscRestoreEnabled && chinaRestoreEnabled && eapNrEnabled);
  assert(!featureCfgNvsBanned && !featureCfgNvsRestore && !nvsChinaRestore && !nvsEapNrOn);
  assert(lightingCurrentEapMode() == 1u);
  // 松开再长按 3 秒关闭
  now = 13200; gear118Ms = now;
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 8, mapReleased, 3, now);
  lightingService();
  now = 13500; gear118Ms = now;
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 8, mapPressed, 3, now);
  lightingService();
  now = 16600; gear118Ms = now;
  lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_LIGHT_STATUS, 8, mapPressed, 3, now);
  lightingService();
  assert(!bannedCar && !tlsscRestoreEnabled && !chinaRestoreEnabled && !eapNrEnabled);
  assert(lightingCurrentEapMode() == 0u);

  // 6) 回归：本次临时 EAP 期间修改任何其它设置，临时态绝不能被写进 NVS，
  //    也不能把临时 EAP 顺手关掉（Gemini 版 custom.10 的 bug）。
  server.args = {{"eapMode", "1"}};
  httpLightingUpdate();
  assert(server.status == 200 && lightingCurrentEapMode() == 1u);
  {
    FeatureCfgSnapshot other = featureCfgRuntimeSnapshot();
    other.lab = true;  // 改一个无关设置并存盘
    assert(featureCfgPersistCandidate(other));
    featureCfgRuntimeRestore(other);
  }
  assert(!featureCfgNvsBanned && !featureCfgNvsRestore);       // NVS 未被污染
  assert(bannedCar && tlsscRestoreEnabled && eapNrEnabled);   // 运行态仍开着
  assert(lightingCurrentEapMode() == 1u);
  simulateReboot();
  assert(lightingCurrentEapMode() == 0u && !bannedCar && !eapNrEnabled);

  // 7) 回归：永久模式下用顶灯手势临时关闭，再改无关设置，NVS 仍保持永久开启
  server.args = {{"eapMode", "2"}};
  httpLightingUpdate();
  assert(lightingCurrentEapMode() == 2u);
  lightingApplyEapRuntime(false, now, false);
  assert(lightingCurrentEapMode() == 0u && !bannedCar);
  {
    FeatureCfgSnapshot other = featureCfgRuntimeSnapshot();
    other.lab = false;
    assert(featureCfgPersistCandidate(other));
    featureCfgRuntimeRestore(other);
  }
  assert(featureCfgNvsBanned && featureCfgNvsRestore && !bannedCar);
  // 服务模式直接操作底层开关前清除覆盖：运行态回到 NVS（永久开启）
  lightingEapOverrideClear();
  assert(eapSessionOverride == EAP_OVERRIDE_NONE);
  assert(bannedCar && tlsscRestoreEnabled && chinaRestoreEnabled && eapNrEnabled);
  assert(lightingCurrentEapMode() == 2u);
  simulateReboot();
  assert(lightingCurrentEapMode() == 2u);
  server.args = {{"eapMode", "0"}};
  httpLightingUpdate();
  assert(lightingCurrentEapMode() == 0u);

  std::cout << "test_horn_pulse_host PASSED (" << sent.size() << " frames verified + EAP modes verified)\n";
  return 0;
}
