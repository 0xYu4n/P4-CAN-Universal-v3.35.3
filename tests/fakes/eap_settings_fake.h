#pragma once
// 宿主测试用：featureCfg / service_settings / feifan_eap_norestart 的最小假实现。
// 与固件保持同一套覆盖层语义（eap_session_pure.h）：
//   featureCfgRuntimeSnapshot()  -> 覆盖期间 banned/restore 取 NVS 影子值
//   featureCfgRuntimeRestore()   -> 覆盖期间 banned/restore 保持覆盖值
// 使用前需先定义 bool writeOk。
#include "eap_session_pure.h"

volatile bool bannedCar = false;
volatile bool tlsscRestoreEnabled = false;
volatile bool chinaRestoreEnabled = false;
volatile bool eapNrEnabled = false;
volatile int8_t eapSessionOverride = EAP_OVERRIDE_NONE;
volatile bool featureCfgNvsBanned = false;
volatile bool featureCfgNvsRestore = false;
bool nvsChinaRestore = false, nvsEapNrOn = false;
uint32_t eapNrWakeCalls = 0;
uint32_t featureCfgNvsWrites = 0;

struct FeatureCfgSnapshot {
  bool banned = false;
  bool restore = false;
  bool lab = false;  // 代表「其它无关设置项」
};
bool fakeLabMenuEnabled = false;

FeatureCfgSnapshot featureCfgRuntimeSnapshot() {
  FeatureCfgSnapshot out{bannedCar, tlsscRestoreEnabled, fakeLabMenuEnabled};
  eapSnapshotMaskPure(eapSessionOverride, featureCfgNvsBanned, featureCfgNvsRestore,
                      out.banned, out.restore);
  return out;
}
bool featureCfgPersistCandidate(const FeatureCfgSnapshot &v) {
  if (!writeOk) return false;
  featureCfgNvsBanned = v.banned;
  featureCfgNvsRestore = v.banned && v.restore;
  featureCfgNvsWrites++;
  return true;
}
void featureCfgRuntimeRestore(const FeatureCfgSnapshot &v) {
  fakeLabMenuEnabled = v.lab;
  bool banned = v.banned, restore = v.restore;
  eapRuntimeApplyPure(eapSessionOverride, banned, restore);
  bannedCar = banned;
  tlsscRestoreEnabled = restore;
}
bool serviceSettingsRestoreSnapshot() { return chinaRestoreEnabled; }
bool serviceSettingsRestoreNvsSnapshot() { return nvsChinaRestore; }
void serviceSettingsSetRestoreMemoryOnly(bool enabled) { chinaRestoreEnabled = enabled; }
bool serviceSettingsSetRestore(bool enabled) {
  // 与真实实现一致：需要拿 canTxBarrierMutex（非递归），持锁调用会失败
  if (!xSemaphoreTake(canTxBarrierMutex, 100)) return false;
  xSemaphoreGive(canTxBarrierMutex);
  if (!writeOk) return false;
  nvsChinaRestore = enabled;
  chinaRestoreEnabled = enabled;
  return true;
}
bool feifanEapNrSet(bool on, const char *&note) {
  note = "applied";
  if (!writeOk) return false;
  nvsEapNrOn = on;
  eapNrEnabled = on;
  return true;
}
bool feifanEapNrNvsSnapshot() { return nvsEapNrOn; }
void feifanEapNrApplySessionState(bool enable, uint32_t) {
  eapNrEnabled = enable;
  if (enable) eapNrWakeCalls++;
}

// 模拟断电重启：运行态全部回到 NVS，覆盖层清空。
void fakeEapReboot() {
  eapSessionOverride = EAP_OVERRIDE_NONE;
  bannedCar = featureCfgNvsBanned;
  tlsscRestoreEnabled = featureCfgNvsBanned && featureCfgNvsRestore;
  chinaRestoreEnabled = nvsChinaRestore;
  eapNrEnabled = nvsEapNrOn;
}
