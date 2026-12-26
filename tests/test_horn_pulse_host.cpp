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
  // ── 按住模式：车端按住期间每 50ms 一帧带喇叭位的 MUX0，服务每 5ms 跑一次 ──
  lightingState = {};
  lightingHornPulse = true;
  sent.clear();
  now = 1000;
  sendStock273();
  auto runHeld = [&](uint32_t from, uint32_t to, bool pressed) {
    for (uint32_t t = from; t <= to; t += 5) {
      now = t;
      if (t % 50 == 0) sendStockHorn(pressed);
      lightingService();
    }
  };
  // 1) 短按（0.5 秒）：完全不接管，只有原厂喇叭
  runHeld(1000, 1500, true);
  runHeld(1505, 1700, false);
  assert(!lightingState.hornPulse.active && sent.empty());

  // 2) 按住不足 1 秒：仍不接管
  runHeld(4000, 4995, true);
  now = 4999; lightingService();
  assert(!lightingState.hornPulse.active && sent.empty());

  // 3) 按满 1 秒：在仍按住时立刻启动，首拍为「停」（发清零帧打断原厂长鸣）
  runHeld(5000, 5000, true);
  assert(lightingState.hornPulse.active);
  assert(!sent.empty() && sent.back().can_id == LIGHTING_ID_VCLEFT_SWITCH);
  assert((sent.back().data[0] & LIGHTING_3C2_HORN_MASK) == 0u);
  assert(sent.back().data[1] == 0x11 && sent.back().data[7] == 0x77);  // 其余字节沿用车端模板

  // 4) 继续按住 1.5 秒：每帧车端喇叭帧在「停」相位都被紧跟一帧清零帧；
  //    「响」相位不重复发帧（车端帧本身就在响）；不做 20ms 周期重发
  {
    size_t before = sent.size();
    uint32_t carFramesInOff = 0, offFrames = 0, onFrames = 0;
    for (uint32_t t = 5005; t <= 6500; t += 5) {
      now = t;
      const bool carFrame = (t % 50 == 0);
      const bool offPhase = lightingState.hornPulse.active && !lightingState.hornPulse.level;
      if (carFrame) { sendStockHorn(true); if (offPhase) carFramesInOff++; }
      const size_t n = sent.size();
      lightingService();
      for (size_t k = n; k < sent.size(); ++k) {
        if (sent[k].data[0] & LIGHTING_3C2_HORN_MASK) onFrames++; else offFrames++;
      }
    }
    assert(lightingState.hornPulse.active);
    assert(offFrames >= carFramesInOff);          // 停相位里每帧车端帧后都有清零帧
    assert(sent.size() - before < 80);            // 远少于 20ms 周期重发（1.5 s 约 75 帧）
    assert(onFrames > 0 && offFrames > 0);        // 确实在响 / 停之间切换
  }

  // 5) 松手：立即停止，并只发一帧释放帧，之后不再发
  now = 6550; sendStockHorn(false); lightingService();
  assert(!lightingState.hornPulse.active);
  assert((sent.back().data[0] & LIGHTING_3C2_HORN_MASK) == 0u);
  {
    const size_t afterRelease = sent.size();
    runHeld(6555, 7500, false);
    assert(sent.size() == afterRelease && !lightingState.hornPulse.active);
  }

  // 6) 松手帧若被回显过滤误吞（与我们最后的清零帧完全相同），下一帧车端松手帧仍能停下
  runHeld(8000, 10050, true);
  assert(lightingState.hornPulse.active);
  {
    // 强制处于「停」相位并刚发过清零帧
    while (lightingState.hornPulse.level) { now += 5; if (now % 50 == 0) sendStockHorn(true); lightingService(); }
    uint8_t rel[8] = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77};
    now += 3; lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_SWITCH, 8, rel, 3, now);  // 可能被当作回显
    now += 50; lightingObserve(P4_BODY, LIGHTING_ID_VCLEFT_SWITCH, 8, rel, 3, now);
    lightingService();
    assert(!lightingState.hornPulse.active);
  }

  // 7) 按住超过 10 秒：停止接管，直到松手前不再重新接管；松手后可再次触发
  runHeld(20000, 32500, true);
  assert(!lightingState.hornPulse.active && lightingState.hornPulse.maxRunLatched);
  runHeld(32505, 32700, false);
  runHeld(33000, 35100, true);
  assert(lightingState.hornPulse.active);
  runHeld(35105, 35300, false);
  assert(!lightingState.hornPulse.active);

  // 8) 车端 MUX0 断流 600ms：无法确认仍按住，立即停止（安全优先）
  runHeld(40000, 42100, true);
  assert(lightingState.hornPulse.active);
  for (uint32_t t = 42105; t <= 42800; t += 5) { now = t; lightingService(); }
  assert(!lightingState.hornPulse.active);

  // 模板过期（>1500ms 未收到车端 0x3C2 MUX0）时绝不再用旧模板发帧
  {
    const size_t before = sent.size();
    for (uint32_t t = 42805; t <= 45000; t += 5) { now = t; lightingService(); }
    assert(sent.size() == before);
  }

  // 9) 开关关闭：按住 3 秒也不接管
  lightingHornPulse = false;
  {
    const size_t before = sent.size();
    runHeld(50000, 53000, true);
    runHeld(53005, 53200, false);
    assert(!lightingState.hornPulse.active && sent.size() == before);
  }
  lightingHornPulse = true;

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

  // ── 车端 MUX0 帧间隔 > 600ms 时按住识别会被超时清零（安全优先），诊断能暴露原因 ──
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
    assert(!lightingState.hornPulse.active);
    assert(lightingHornDiag.staleResets >= 1);    // 诊断能把原因暴露出来
    assert(lightingHornDiag.pulseStarts == 0);
    assert(lightingHornDiag.maxGapMs >= 1000);
  }

  // RX can update lastMux0Ms after the service tick sampled millis().
  // A 1 ms scheduling race must neither cancel a real hold nor start it early.
  {
    lightingState = {};
    lightingHornDiag = {};
    sent.clear();
    for (uint32_t t = 56000; t <= 57000; t += 50) {
      now = t;
      gear118Ms = nagCtx.lastVehicleSpeedMs = now;
      sendStockHorn(true);
      --now;
      lightingService();
      if (t < 57000) assert(!lightingState.hornPulse.active && sent.empty());
    }
    now = 57000; lightingService();
    assert(lightingState.hornPulse.active && lightingHornDiag.staleResets == 0);
    assert(lightingHornDiag.pulseStarts == 1 && !sent.empty());
    now += 50; sendStockHorn(false); lightingService();
    assert(!lightingState.hornPulse.active);
  }
  // A long pause in the service task must not join two isolated samples.
  {
    lightingState = {};
    sent.clear();
    now = 57500; sendStockHorn(true);
    now = 59600; sendStockHorn(true); lightingService();
    assert(!lightingState.hornPulse.active && sent.empty());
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
