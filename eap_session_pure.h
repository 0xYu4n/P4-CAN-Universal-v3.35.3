#pragma once
// ─────────────────────────────────────────────────────────────
// EAP 会话覆盖层（纯逻辑，零 Arduino 依赖，可宿主单测）
//
// EAP 实际是否生效由 4 个底层标志共同决定：
//   bannedCar / tlsscRestoreEnabled（features/cfg3282）、
//   chinaRestoreEnabled（features/chinaRestore）、eapNrEnabled（feifan_eap_nr/on）。
//
// 「本次临时」与「顶灯手势」只改运行态，不写 NVS。为此引入覆盖层：
//   EAP_OVERRIDE_NONE (-1)：运行态 = NVS
//   EAP_OVERRIDE_OFF  ( 0)：本次强制关
//   EAP_OVERRIDE_ON   ( 1)：本次强制开
// 覆盖生效时：
//   - 任何走 featureCfgRuntimeSnapshot() 的存盘都写回 NVS 原值，临时态绝不泄漏进 NVS；
//   - 任何走 featureCfgRuntimeRestore() 的设置变更都保持覆盖值，临时 EAP 不会被顺手关掉。
// ─────────────────────────────────────────────────────────────
#include <stdint.h>

static constexpr int8_t EAP_OVERRIDE_NONE = -1;
static constexpr int8_t EAP_OVERRIDE_OFF = 0;
static constexpr int8_t EAP_OVERRIDE_ON = 1;

static constexpr uint8_t EAP_MODE_OFF = 0u;        // 关闭（纯原厂）
static constexpr uint8_t EAP_MODE_SESSION = 1u;    // 本次临时（不写 NVS）
static constexpr uint8_t EAP_MODE_PERSISTENT = 2u; // 每次上电自动（NVS）

static inline bool eapOverrideActivePure(int8_t ov) {
  return ov == EAP_OVERRIDE_OFF || ov == EAP_OVERRIDE_ON;
}

// 存盘快照：覆盖生效时用 NVS 原值替换运行态，防止临时态被写进 NVS。
static inline void eapSnapshotMaskPure(int8_t ov, bool nvsBanned, bool nvsRestore,
                                       bool &banned, bool &restore) {
  if (!eapOverrideActivePure(ov)) return;
  banned = nvsBanned;
  restore = nvsRestore;
}

// 运行态恢复：覆盖生效时保持覆盖值，防止其它设置变更把临时 EAP 关掉/打开。
static inline void eapRuntimeApplyPure(int8_t ov, bool &banned, bool &restore) {
  if (!eapOverrideActivePure(ov)) return;
  banned = (ov == EAP_OVERRIDE_ON);
  restore = (ov == EAP_OVERRIDE_ON);
}

// 与 0x331 echo / 免重启补发的前提保持一致。
static inline bool eapActivePure(bool banned, bool tlsscRestore, bool chinaRestore) {
  return banned && (tlsscRestore || chinaRestore);
}

static inline uint8_t eapModeDerivePure(bool runtimeActive, bool nvsPersisted) {
  if (!runtimeActive) return EAP_MODE_OFF;
  return nvsPersisted ? EAP_MODE_PERSISTENT : EAP_MODE_SESSION;
}
