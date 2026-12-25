#pragma once
#include "parking_replay_guard.h"

// 开机尝试和周期补发分别记账。控制器接收入队不能证明车机收到或已应用。
// 周期补发须额外满足停车条件。诊断数据不改变原有发送保护和周期预算。

#define FEIFAN_EAP_NR_NS      "feifan"   // 与 feifan_api.h 同一个命名空间
// v3.29.3-nr2 起默认开启。换新 key 让旧版（默认关闭、NVS 里存过 eapNr=0）
// 升级后也拿到「开启」这个新默认；用户之后在页面里关闭仍会正常持久化。
#define FEIFAN_EAP_NR_KEY_ON  "eapNrOn"    // 开关本身（跨上电保持）
#define FEIFAN_EAP_NR_KEY_HEX "eapHex"     // 缓存的 0x331 载荷（hex，长度随帧）
#define FEIFAN_EAP_NR_KEY_LEN "eapHexLen"  // 缓存帧的精确 DLC（Model 3/Y 原生是 6，不是 8）

// 180s：实车实测板子上电到车机真正 start 发 0x331 之间可差到 2~3 分钟
// （11-30 19:xx：板子 CAN B 409ms 就绪，车端 0x118 车架帧 168s 才出现），
// 60s 窗口覆盖不到车机读配置那一刻，全靠「0x331 静默 6s 重开窗」兜。
#define FEIFAN_EAP_NR_WINDOW_MS       180000u  // 每次上电的补发窗口
#define FEIFAN_EAP_NR_PERIOD_MS          100u  // 稳态补发周期 = 10 Hz
#define FEIFAN_EAP_NR_WAKE_PERIOD_MS      50u  // 唤醒前 5s 高频补发 = 20 Hz（抢占车机读配置那一刻）
#define FEIFAN_EAP_NR_WAKE_FAST_MS      5000u  // 唤醒高频率持续时长
#define FEIFAN_EAP_NR_MAX_FRAMES        1800u  // 单次上电最多补发帧数（180s × 10Hz 的上限，实际会被让位压到几十帧）
#define FEIFAN_EAP_NR_STOCK_FRESH_MS    2000u  // 车自己在发「且我们的 echo 真发成功」时才让位
#define FEIFAN_EAP_NR_IDLE_REARM_MS     6000u  // 整条 CAN B 静默 >=6s 后恢复 = 睡着了又醒，重开窗
#define FEIFAN_EAP_NR_STOCK_GAP_MS      6000u  // 0x331 静默 >=6s 后恢复 = 车机重启过，重开窗

// ── 封顶续窗（v3.35.3-amen.3）──────────────────────────────────
// v3.29.3 那版「窗口活跃期也重置」的做法覆盖率最高，但会无限续命、
// 长时间占着 CAN B；我们这版反过来「窗口活跃期一律不许重开」，结果
// 车机启动比窗口晚时救不回来。折中：允许续窗，但每次唤醒周期只续
// 3 次、总时长不超过 10 分钟、两次续窗间隔不小于 30 秒。
#define FEIFAN_EAP_NR_MAX_REARMS          3u   // 每个唤醒周期最多续窗次数
#define FEIFAN_EAP_NR_REARM_MIN_GAP_MS 30000u  // 两次续窗的最小间隔（防止 epoch 抖动把预算秒耗光）
#define FEIFAN_EAP_NR_CYCLE_MAX_MS    600000u  // 每个唤醒周期补发总时长上限（10 分钟）
#define FEIFAN_EAP_NR_SLEEP_RESET_MS   60000u  // 整线静默 >=60s 视为睡着，醒来重开新周期并复位预算
#define FEIFAN_EAP_NR_RBT_CAP              6u   // 疑似车机重启事件环形缓冲条数

// ── 稀疏租约模式（v3.35.3-amen.4）──────────────────────────────
// 上面那套 180s / 1800 帧 / 固定 10 Hz 是「持续泵帧」：只要窗口开着，
// 每秒 10 帧不停发，哪怕车机早就读完配置了。实车看下来没必要 ——
// 车机只在启动那一瞬间读 0x331，读完之后总线上一秒 10 帧全是白发的，
// 还跟 CAN B 上别的东西抢发送窗口。
//
// 租约模式反过来：**按需短租**。一张租约 120 秒、只给 40 帧，而且越往后
// 越稀疏（前 5 帧 200ms 抢启动瞬间，接着 2 秒一帧，25 帧之后 5 秒一帧）。
// 40 帧摊在 120 秒里，平均 3 秒一帧，比原来省 30 倍总线占用。
//
// 真正关键的是「免费续租」：车每次自己发 0x331，如果距上一帧已经超过 2 秒，
// 说明中间断过 = 车机重新启动 / 整车重新上电，那就是必须重新铺帧的时刻。
// 这种「真帧触发的续租」不计入续窗预算，直接重开一张满额租约 —— 因为它是
// 被车的真实行为触发的，不是我们自己在泵。
//
// 两道总闸防止「车一直发帧 → 我们一直续」把总线拖死：
//   · 单次唤醒周期累计补发时长 <= 30 分钟
//   · 单次唤醒周期累计补发帧数 <= 600 帧
// 两个都到就彻底停手，等到整车睡够 60 秒进入新周期才复位。
#define FEIFAN_EAP_NR_KEY_LEASE     "eapLease"   // 稀疏租约模式开关（默认开）
#define FEIFAN_EAP_NR_LEASE_WINDOW_MS   120000u  // 一张租约的有效期
#define FEIFAN_EAP_NR_LEASE_MAX_FRAMES      40u  // 一张租约最多发几帧
#define FEIFAN_EAP_NR_LEASE_FAST_MS        200u  // 第 0~4 帧（抢车机读配置那一刻）
#define FEIFAN_EAP_NR_LEASE_MID_MS        2000u  // 第 5~24 帧
#define FEIFAN_EAP_NR_LEASE_SLOW_MS       5000u  // 第 25 帧以后
#define FEIFAN_EAP_NR_LEASE_FAST_UNTIL       5u  // < 5 帧走 200ms
#define FEIFAN_EAP_NR_LEASE_MID_UNTIL       25u  // < 25 帧走 2s，之后 5s
#define FEIFAN_EAP_NR_LEASE_RENEW_GAP_MS  2000u  // 车端 0x331 断档 >=2s = 真帧续租
#define FEIFAN_EAP_NR_LEASE_CYCLE_MS   1800000u  // 每唤醒周期补发总时长 30 分钟
#define FEIFAN_EAP_NR_LEASE_CYCLE_FRAMES    600u // 每唤醒周期补发总帧数预算
// 收帧时效（amen.4，借自上游 v3.30.4）：只能拿「刚出炉」的车端帧去改写回发。
// CAN B 一旦积压（爆闪/维护/AP 注入轮次里 RX 队列会堆），等到我们处理时那条
// 0x331 可能已经是几百毫秒前的旧状态；用它拼出来的 SELF_DRIVING 回发出去，
// 等于把过期配置塞回总线。超过这个时效就整帧丢掉，不缓存、不改写、不重开租约。
#define FEIFAN_EAP_NR_FRAME_MAX_AGE_MS     100u
#define FEIFAN_EAP_NR_BOOT_FRAMES           10u  // 开机 CAN 任务启动前最优先抢发帧数

// ── 疑似车机重启事件日志（v3.35.3-amen.3）──────────────────────
// 判别「黑屏是补帧没赶上，还是车机自己在应用配置」的关键证据：
// 记下每次 0x331 静默 >=6s 的起止、静默结束瞬间的补发状态，
// 以及「最后一次补发距静默结束多久」。
struct EapNrRebootRec {
  uint32_t atMs;        // 0x331 重新出现的时刻（上电后毫秒）
  uint32_t gapMs;       // 这次静默持续多久
  uint16_t burst;       // 静默结束时的本轮补发帧数
  uint32_t replayOk;    // 静默结束时的累计补发成功数
  uint32_t lastTxAgoMs; // 最后一次补发距静默结束的毫秒数（0xFFFFFFFF=从未补发）
  uint8_t  windowOpen;  // 静默结束时窗口是否还开着
};

static volatile bool eapNrEnabled = true;       // 开关（NVS 持久化，默认开启）
static volatile bool eapNrEnabledNvs = true;    // NVS 影子值：EAP 临时覆盖结束时据此恢复运行态
static uint8_t eapNrFrame[8] = {};              // 缓存的那条 0x331（已补丁）
static volatile uint8_t eapNrFrameLen = 0;
static volatile bool eapNrFrameValid = false;
static volatile bool eapNrPersisted = false;    // 本轮上电是否已写过 NVS
static volatile uint32_t eapNrStockRx = 0;      // 收到的车端 0x331 帧数
static volatile uint32_t eapNrStockMs = 0;      // 最近一次车端 0x331 的时刻
static volatile uint32_t eapNrReplayOk = 0;
static volatile uint32_t eapNrReplayFail = 0;
static volatile uint32_t eapNrReplayBusy = 0;   // TX 屏障锁被别的注入占用（让位，非真失败）
static volatile uint32_t eapNrReplaySkip = 0;   // 因门控/缺数据跳过的周期数
static volatile uint32_t eapNrLastReplayMs = 0;
static volatile int16_t eapNrLastErr = 0;   // esp_err_t 高字节非零（如 TIMEOUT=0x107），int8_t 会截断
static volatile uint32_t eapNrArmedMs = 0;      // 窗口起点（CAN B 首次就绪）
static volatile uint16_t eapNrBurst = 0;        // 本轮已补发帧数
// ── 唤醒重开窗 / 让位判定用的状态 ─────────────────────────────
// 这三个是「休眠唤醒后车机重启」这个病的直接药：光靠一次上电窗口不够，
// 车每次睡醒都是一次新的「车机启动读配置」，必须重新开窗。
static volatile uint32_t eapNrEpochSeen = 0;      // 上轮看到的 recovery epoch
static volatile uint32_t eapNrWakeCountSeen = 0;  // 上轮看到的 CAN B 唤醒计数
static volatile bool eapNrIdleLatched = false;    // 总线已进入长时间静默（等它恢复再开窗）
static volatile bool eapNrLastEchoOk = true;      // 上一次读改重发是否真的发出去了
static volatile uint32_t eapNrWakeRearms = 0;     // 因唤醒重开窗的次数（诊断用）
static volatile uint32_t eapNrGateRetryMs = 0;    // 上次「闸门未开」的时刻（节流重试，别刷假失败）
// ── 封顶续窗 / 重启事件日志的运行时状态（amen.3）──────────────
static volatile uint32_t eapNrRearms = 0;         // 本唤醒周期已续窗次数
static volatile uint32_t eapNrCycleStartMs = 0;   // 本唤醒周期第一次开窗的时刻
static volatile uint32_t eapNrRebootEvents = 0;   // 疑似车机重启（0x331 静默 >=6s 后恢复）次数
static EapNrRebootRec eapNrRbtLog[FEIFAN_EAP_NR_RBT_CAP] = {};
static volatile uint8_t eapNrRbtHead = 0;         // 环形缓冲写指针
// ── 稀疏租约模式的运行时状态（amen.4）────────────────────────
static volatile bool eapNrLeaseEnabled = true;    // 租约模式开关（NVS 持久化，默认开）
static volatile uint32_t eapNrLeaseRenew = 0;     // 真帧触发的免费续租次数（不占续窗预算）
static volatile uint32_t eapNrCycleFrames = 0;    // 本唤醒周期累计补发帧数（600 帧总闸）
static volatile uint32_t eapNrEchoStale = 0;      // 因收帧超时（>100ms）丢弃的次数
static volatile uint32_t eapNrBootOk = 0;         // 开机抢发成功帧数
static volatile uint32_t eapNrBootFail = 0;       // 开机抢发失败帧数
static volatile bool eapNrBootPrimeDone = false;
// Written in setup before the HTTP service starts.
static const char *eapNrBootResult = "not-run";
static uint32_t eapNrBootCheckMs = 0;
static volatile uint32_t eapNrLastQuietGapMs = 0;
// Independent of replay accounting, which can clear eapNrStockMs on wake.
static volatile uint32_t eapNrLastVehicleMs = 0;
static TaskHandle_t eapNrTaskHandle = nullptr;
static portMUX_TYPE eapNrStateMux = portMUX_INITIALIZER_UNLOCKED;

static inline void feifanEapNrNotifyWake() {
  TaskHandle_t h = eapNrTaskHandle;
  if (h) xTaskNotifyGive(h);
}

// 由 CAN B RX 路径调用：当总线从 >=6s 静默中恢复收到首帧时，即时唤醒独立任务抢占补发。
static inline void feifanEapNrObserveBusActivity(uint32_t previous, uint32_t now) {
  const uint32_t gap = parkingLongGapMs(previous, now);
  if (gap) eapNrLastQuietGapMs = gap;
  if (eapNrIdleLatched) {
    feifanEapNrNotifyWake();
  }
}

// ── NVS ───────────────────────────────────────────────────────
static void feifanEapNrLoad() {
  Preferences p;
  if (!p.begin(FEIFAN_EAP_NR_NS, true)) return;
  eapNrEnabled = p.getBool(FEIFAN_EAP_NR_KEY_ON, true);
  eapNrEnabledNvs = eapNrEnabled;
  // 旧版节奏仍可读取，实际发送受同一停车上限限制。
  eapNrLeaseEnabled = p.getBool(FEIFAN_EAP_NR_KEY_LEASE, true);
  String hex = p.getString(FEIFAN_EAP_NR_KEY_HEX, "");
  const bool hasLenKey = p.isKey(FEIFAN_EAP_NR_KEY_LEN);
  const uint8_t savedLen = (uint8_t)p.getUChar(FEIFAN_EAP_NR_KEY_LEN, 0u);
  p.end();

  if (hex.length() >= 2 && hex.length() <= 16 && (hex.length() % 2) == 0) {
    uint8_t byteCount = (uint8_t)(hex.length() / 2);
    bool ok = true;
    for (uint8_t i = 0; i < byteCount; i++) {
      const char hi = hex[i * 2], lo = hex[i * 2 + 1];
      auto nib = [](char c) -> int8_t {
        if (c >= '0' && c <= '9') return (int8_t)(c - '0');
        if (c >= 'a' && c <= 'f') return (int8_t)(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return (int8_t)(c - 'A' + 10);
        return -1;
      };
      const int8_t a = nib(hi), b = nib(lo);
      if (a < 0 || b < 0) { ok = false; break; }
      eapNrFrame[i] = (uint8_t)((a << 4) | b);
    }
    if (ok) {
      if (savedLen >= 1u && savedLen <= byteCount) {
        byteCount = savedLen;               // 按保存时的精确 DLC 截断
      } else if (!hasLenKey && byteCount == 8u &&
                 eapNrFrame[6] == 0u && eapNrFrame[7] == 0u) {
        // 旧版没有长度键，还把 Model 3/Y 原生的 6 字节帧补 0 存成 8 字节。
        // 8 字节 DLC 的 0x331 会被车机在冷启动时整帧丢弃 —— 自动纠正回 6。
        byteCount = 6u;
      }
      eapNrFrameLen = byteCount;
      eapNrFrameValid = true;
    }
  }
  eapNrPersisted = eapNrFrameValid;  // 已从 NVS 读回，本轮不必再写同一条
  // 唤醒检测的基线：以上电那一刻的计数为准，之后任何变化都算一次「新的启动」。
  eapNrEpochSeen = 0;
  eapNrWakeCountSeen = canRecoveryWakeCount;
  eapNrIdleLatched = false;
  eapNrLastEchoOk = true;
  eapNrRearms = 0;
  eapNrCycleStartMs = 0;
  eapNrRebootEvents = 0;
  eapNrRbtHead = 0;
  eapNrLeaseRenew = 0;
  eapNrCycleFrames = 0;
}

// 每个上电周期最多写一次：0x331 的计数器每帧都变，逐帧落盘会把 flash 写废。
static void feifanEapNrPersistFrame() {
  if (eapNrPersisted || !eapNrFrameValid) return;
  if (eapNrFrameLen == 0u || eapNrFrameLen > 8u) return;
  char hex[17];
  const uint8_t len = eapNrFrameLen;      // 只写实际长度，不补 0 到 8 字节
  for (uint8_t i = 0; i < len; i++)
    snprintf(hex + i * 2, 3, "%02X", eapNrFrame[i]);
  hex[len * 2] = '\0';
  Preferences p;
  if (!p.begin(FEIFAN_EAP_NR_NS, false)) return;
  const size_t n = p.putString(FEIFAN_EAP_NR_KEY_HEX, hex);
  const size_t nl = p.putUChar(FEIFAN_EAP_NR_KEY_LEN, len);
  p.end();
  if (n > 0 && nl > 0) eapNrPersisted = true;
}

// ── 开关写入：落 NVS，重启后仍然是用户选的状态 ────────────────
// 这是「更多功能」里唯一一个跨上电保持的项 —— 它的全部意义就是
// 「以后每轮上电都不用人再点一次」，所以必须持久化。
static bool feifanEapNrSet(bool on, const char *&note) {
  note = "applied";
  Preferences p;
  if (!p.begin(FEIFAN_EAP_NR_NS, false)) {
    note = "nvs-open-failed";
    return false;
  }
  const size_t n = p.putBool(FEIFAN_EAP_NR_KEY_ON, on);
  p.end();
  if (n == 0) {
    note = "nvs-write-failed";
    return false;
  }
  eapNrEnabledNvs = on;
  portENTER_CRITICAL(&eapNrStateMux);
  eapNrEnabled = on;
  eapNrArmedMs = 0;
  eapNrBurst = 0;
  eapNrStockMs = 0;
  eapNrLastReplayMs = 0;
  eapNrRearms = 0;          // 手动开关算新周期：续窗预算复位
  eapNrCycleStartMs = 0;
  eapNrLeaseRenew = 0;
  eapNrCycleFrames = 0;
  eapNrLastEchoOk = false;   // 刚开窗：先交给补发，等 echo 真成功才让位
  portEXIT_CRITICAL(&eapNrStateMux);
  // 打开时重新开窗：用户在车上刚点开，应该立刻开始补发，而不是等下一轮上电。
  // 若本轮已经观察过 0x331（缓存里有 RAM 副本），顺手补一次 NVS，下次上电即可用。
  if (on && eapNrFrameValid && !eapNrPersisted) feifanEapNrPersistFrame();
  if (on) feifanEapNrNotifyWake();
  return true;
}

// ── 会话级内存态启停：不写 NVS，供临时 EAP 模式与立即停发使用 ────
static void feifanEapNrApplySessionState(bool enable, uint32_t now) {
  portENTER_CRITICAL(&eapNrStateMux);
  eapNrEnabled = enable;
  if (enable) {
    eapNrArmedMs = now ? now : 1u;
    eapNrBurst = 0;
    eapNrLastReplayMs = 0;
    eapNrGateRetryMs = 0;
    eapNrRearms = 0;
    eapNrCycleStartMs = eapNrArmedMs;
    eapNrLeaseRenew = 0;
    eapNrCycleFrames = 0;
    eapNrLastEchoOk = false;
  } else {
    eapNrArmedMs = 0;
    eapNrBurst = 0;
    eapNrLastReplayMs = 0;
    eapNrGateRetryMs = 0;
  }
  portEXIT_CRITICAL(&eapNrStateMux);
  if (enable) feifanEapNrNotifyWake();
}

static bool feifanEapNrNvsSnapshot() {
  return eapNrEnabledNvs;
}

static ParkingReplayGuard parkingReplaySnapshot(uint32_t now) {
  uint8_t raw = TESLA_GEAR_INVALID;
  portENTER_CRITICAL(&stateMux);
  const bool freshGear = r79FreshGearRawLocked(now, raw);
  const ParkingReplayGuard guard = {
      freshGear, gateParked && raw == TESLA_GEAR_P,
      dasAutopilotStateValid && lastDASStatusMillis != 0u &&
          now - lastDASStatusMillis <= R79_AP_DAS_FRESH_MS,
      gateAPActive, gateSummoning || r79RemoteStartupEvidenceLocked(now),
      eapNrLastVehicleMs};
  portEXIT_CRITICAL(&stateMux);
  return guard;
}

// Do not ask lighting or seat tasks to yield when parked replay is blocked.
static bool feifanEapNrPriorityYield(uint32_t now) {
  if (!eapNrEnabled || !bannedCar || !tlsscRestoreEnabled || !eapNrFrameValid) return false;
  const uint32_t armed = eapNrArmedMs;
  if (armed == 0u || eapNrBurst >= 10u) return false;
  if (parkingReplaySnapshot(now).block(now, FEIFAN_EAP_NR_STOCK_FRESH_MS)) return false;
  return (uint32_t)(now - armed) < FEIFAN_EAP_NR_WAKE_FAST_MS;
}

// ── 租约模式开关：同样落 NVS，切回来立刻生效 ──────────────────
// 只切节奏和窗口，不动开关本体、不动缓存帧。切换时把窗口状态清零，
// 让新节奏从一张干净的新租约开始，不继承旧模式剩下的 burst。
static bool feifanEapNrSetLease(bool on, const char *&note) {
  note = "applied";
  Preferences p;
  if (!p.begin(FEIFAN_EAP_NR_NS, false)) {
    note = "nvs-open-failed";
    return false;
  }
  const size_t n = p.putBool(FEIFAN_EAP_NR_KEY_LEASE, on);
  p.end();
  if (n == 0) {
    note = "nvs-write-failed";
    return false;
  }
  eapNrLeaseEnabled = on;
  eapNrArmedMs = 0;
  eapNrBurst = 0;
  eapNrLastReplayMs = 0;
  eapNrStockMs = 0;
  eapNrGateRetryMs = 0;
  eapNrLastEchoOk = false;
  eapNrLeaseRenew = 0;
  eapNrCycleFrames = 0;
  return true;
}

// One startup check under the normal controller readiness rules.
static void feifanEapNrBootPrime() {
  if (eapNrBootPrimeDone) return;
  eapNrBootPrimeDone = true;
  eapNrBootCheckMs = (uint32_t)millis() - bootTime;
  if (!eapNrEnabled) { eapNrBootResult = "disabled"; return; }
  if (!eapNrFrameValid) { eapNrBootResult = "no-cache"; return; }
  if (!bannedCar || !tlsscRestoreEnabled) { eapNrBootResult = "inactive"; return; }
  if (activeProfileIsYl() || !activeCanBIsChassis()) { eapNrBootResult = "profile"; return; }
  if (!twaiReady || canTxAdministrativeHold || canUsbPassive() || p4MasterKill) {
    eapNrBootResult = "blocked";
    return;
  }
  if (!p4CanAllRunning()) { eapNrBootResult = "can-not-ready"; return; }
  eapNrBootResult = "no-cache";
  uint8_t frameLen = 0;
  uint8_t frameData[8] = {};
  portENTER_CRITICAL(&eapNrStateMux);
  frameLen = (eapNrFrameLen >= 1u && eapNrFrameLen <= 8u) ? eapNrFrameLen : 0u;
  if (frameLen > 0u) memcpy(frameData, eapNrFrame, frameLen);
  portEXIT_CRITICAL(&eapNrStateMux);
  if (frameLen == 0u) return;

  twai_message_t out = {};
  out.identifier = 0x331u;
  out.extd = 0;
  out.rtr = 0;
  out.data_length_code = frameLen;
  memcpy(out.data, frameData, frameLen);

  uint8_t sent = 0;
  for (uint8_t i = 0; i < FEIFAN_EAP_NR_BOOT_FRAMES; i++) {
    const esp_err_t err = p4CanSendB(&out, 0);
    eapNrLastErr = (int16_t)err;
    if (err == ESP_OK) {
      eapNrBootOk++;
      sent++;
    } else {
      eapNrBootFail++;
      break;
    }
  }
  eapNrBootResult = eapNrBootFail ? (sent ? "partial" : "failed") : "queued";
  if (sent > 0) {
    const uint32_t now = (uint32_t)millis();
    const uint32_t ts = now ? now : 1u;
    portENTER_CRITICAL(&eapNrStateMux);
    if (eapNrArmedMs == 0u) eapNrArmedMs = ts;
    if (eapNrCycleStartMs == 0u) eapNrCycleStartMs = ts;
    eapNrLastReplayMs = ts;
    eapNrBurst += sent;
    eapNrCycleFrames += sent;
    portEXIT_CRITICAL(&eapNrStateMux);
  }
}

// ── 疑似车机重启事件入环（amen.3）────────────────────────────
static void feifanEapNrPushReboot(uint32_t now, uint32_t gapMs) {
  EapNrRebootRec &r = eapNrRbtLog[eapNrRbtHead % FEIFAN_EAP_NR_RBT_CAP];
  r.atMs = now;
  r.gapMs = gapMs;
  r.burst = eapNrBurst;
  r.replayOk = eapNrReplayOk;
  r.lastTxAgoMs = eapNrLastReplayMs ? (uint32_t)(now - eapNrLastReplayMs) : 0xFFFFFFFFu;
  r.windowOpen = (uint8_t)((eapNrArmedMs != 0u &&
                            (uint32_t)(now - eapNrArmedMs) <= FEIFAN_EAP_NR_WINDOW_MS) ? 1u : 0u);
  eapNrRbtHead = (uint8_t)((eapNrRbtHead + 1u) % FEIFAN_EAP_NR_RBT_CAP);
  if (eapNrRebootEvents != 0xFFFFFFFFu) eapNrRebootEvents++;
}

// ── 车端 0x331 观察：记录「车确实在自己发」，并缓存补丁后的载荷 ──
// 由 can_runtime.h 的 CAN B 分发表调用（紧跟在 doInjectTlsscRestore 之后）。
// 注意：开关关着也要缓存（只写 RAM）。否则用户第一次打开时会因为「还没有
// 缓存帧」而白等一轮上电；关着时缓存不发任何帧，没有副作用。
static void feifanEapNrObserve331(const twai_message_t &f) {
  if (f.extd || f.rtr || f.data_length_code < 1) return;
  // Model Y L 的 0x331 字段语义未核实：不缓存、不落盘、不补发（与上游一致）。
  if (activeProfileIsYl()) return;
  const uint32_t now = (uint32_t)millis();
  uint8_t patched[8] = {};
  const uint8_t n = f.data_length_code > 8 ? 8 : f.data_length_code;
  for (uint8_t i = 0; i < n; i++) patched[i] = f.data[i];
  patched[0] = (uint8_t)((patched[0] & 0xC0U) | 0x1BU);

  bool needPersist = false;
  bool wakeNow = false;
  portENTER_CRITICAL(&eapNrStateMux);
  eapNrLastVehicleMs = now ? now : 1u;
  eapNrStockRx++;
  const uint32_t prevStockMs = eapNrStockMs;
  eapNrStockMs = now ? now : 1u;
  // Signal gaps are observations, not confirmed vehicle computer resets.
  if (eapNrEnabled && prevStockMs != 0u) {
    const uint32_t gap = (uint32_t)(now - prevStockMs);
    if (eapNrLeaseEnabled && gap >= FEIFAN_EAP_NR_LEASE_RENEW_GAP_MS) {
      if (gap > FEIFAN_EAP_NR_STOCK_GAP_MS) feifanEapNrPushReboot(now, gap);
      eapNrArmedMs = now ? now : 1u;
      eapNrBurst = 0;
      eapNrLastReplayMs = 0;
      eapNrGateRetryMs = 0;
      if (eapNrCycleStartMs == 0u) eapNrCycleStartMs = now ? now : 1u;
      if (eapNrLeaseRenew != 0xFFFFFFFFu) eapNrLeaseRenew++;
      wakeNow = true;
    } else if (!eapNrLeaseEnabled && gap > FEIFAN_EAP_NR_STOCK_GAP_MS) {
      feifanEapNrPushReboot(now, gap);
      eapNrArmedMs = now ? now : 1u;
      eapNrBurst = 0;
      eapNrLastReplayMs = 0;
      if (eapNrCycleStartMs == 0u) eapNrCycleStartMs = now ? now : 1u;
      if (eapNrWakeRearms != 0xFFFFFFFFu) eapNrWakeRearms++;
      wakeNow = true;
    }
  }
  bool changed = (eapNrFrameLen != n) || !eapNrFrameValid;
  for (uint8_t i = 0; i < n && !changed; i++)
    if (eapNrFrame[i] != patched[i]) changed = true;
  if (changed) {
    for (uint8_t i = 0; i < n; i++) eapNrFrame[i] = patched[i];
    eapNrFrameLen = n;
    eapNrFrameValid = true;
    needPersist = eapNrEnabled;
  }
  portEXIT_CRITICAL(&eapNrStateMux);
  if (needPersist) feifanEapNrPersistFrame();
  if (wakeNow) feifanEapNrNotifyWake();
}

// ── 0x331 读改重发：TLSSC 恢复本体 ────────────────────────────
// 由 can_runtime.h 的 CAN B 分发表 case 0x331 调用。
// 上游语义（flipper-tesla-fsd / doInjectTlsscRestore）：车发一帧 0x331，
// 保留 byte0 高 2 位、把低 6 位强制成 0x1B（SELF_DRIVING 层级），再补发一份。
// 这是「TLSSC 恢复」真正起作用的那一半；上面的 NVS 缓存 + 上电窗口补发
// 只是让车机不必手动重启的加速器，不能替代它。
static volatile uint32_t eapNrRestoreTxOk = 0;
static volatile uint32_t eapNrRestoreTxFail = 0;
static volatile uint32_t eapNrRestoreSkip = 0;   // 准入未开 / 车端已是目标值

static uint8_t fsdHideGradeFor331();
static void feifanEapNrHandle331(const twai_message_t &f, uint32_t receivedMs) {
  // 收帧时效闸（借自上游 v3.30.4 的 100ms 规则）：超过 100ms 说明这帧在 RX
  // 队列里躺过了，它的 DAS 状态可能已经变了。这种帧既不能拿去改写回发，
  // 也不能写进缓存（否则下次上电铺的是过期配置），更不能触发免费续租。
  if (receivedMs != 0u &&
      (uint32_t)((uint32_t)millis() - receivedMs) > FEIFAN_EAP_NR_FRAME_MAX_AGE_MS) {
    eapNrEchoStale++;
    return;
  }
  // 记账 + 缓存（含 NVS），与两个前置开关无关，只写 RAM。
  feifanEapNrObserve331(f);

  if (!bannedCar || !tlsscRestoreEnabled) return;
  if (f.extd || f.rtr || f.data_length_code < 1) return;
  // 与上游一致：只对 Standard 3/Y 生效，Model Y L 的 0x331 字段语义未核实。
  if (activeProfileIsYl()) return;

  const uint8_t patched0 = (uint8_t)((f.data[0] & 0xC0U) | fsdHideGradeFor331());
  if (patched0 == f.data[0]) { eapNrLastEchoOk = true; return; }  // 车端本来就是 SELF_DRIVING

  // 只要求 CAN_TX_FRESH_VH，不等 CAN3/PARTY。
  // 唤醒时 PARTY 起得最慢；若要求「两路都新鲜」，这条 echo 在关键的那几十秒
  // 会全部被闸门挡掉，于是总线上一条 SELF_DRIVING 的 0x331 都没有。
  // 另外不再用 twaiNonSummonAdmissionOpen() 挡它：0x331 与召唤互不相干，
  // 那属于「非召唤拥塞丢弃」，上游 v3.35.3.3 已明确取消。
  twai_message_t out = f;
  out.flags = 0;
  out.data[0] = patched0;
  const esp_err_t err = canTxTwaiTransmitWithMask(
      &out, canTxEpochSnapshot(), CAN_TX_FRESH_VH);
  serviceSettingsRecordRestoreTx(err == ESP_OK);
  if (err == ESP_OK) {
    eapNrRestoreTxOk++;
    eapNrLastEchoOk = true;
  } else {
    eapNrRestoreTxFail++;
    eapNrLastEchoOk = false;   // echo 没真发出去：即时唤醒独立任务接管补发，绝不空等
    feifanEapNrNotifyWake();
  }
}

// ── 重开窗判定：epoch 变化 / 总线唤醒计数增加 / 静默结束 ───────
// 车每次睡醒都是一次「车机重新读配置」，窗口必须重开；否则只有上电那
// 60 秒有效，之后车机再启动就没人管了。
static void feifanEapNrMaybeRearm(uint32_t now) {
  bool rearm = false;

  const uint32_t epochNow = canTxEpochSnapshot();
  if (epochNow != 0u && epochNow != eapNrEpochSeen) {
    eapNrEpochSeen = epochNow;
    rearm = true;
  }
  const uint32_t wakeNow = canRecoveryWakeCount;
  if (wakeNow != eapNrWakeCountSeen) {
    eapNrWakeCountSeen = wakeNow;
    rearm = true;
  }
  // 静默锁存：进入静默只置位，「静默→恢复」这个跳变才消费一次。
  // 这样长时间静默不会反复重开窗，只有真正醒来的那一下算数。
  const uint32_t lastB = (uint32_t)lastCanBFrameMs;
  uint32_t busGap = 0;   // 距最后一帧 CAN B 的毫秒数（用于判定「整车睡过」）
  if (lastB != 0u) {
    busGap = (uint32_t)(now - lastB);
    if (busGap > FEIFAN_EAP_NR_IDLE_REARM_MS) {
      eapNrIdleLatched = true;
    } else if (eapNrIdleLatched) {
      eapNrIdleLatched = false;
      rearm = true;
    }
  }
  if (!rearm) return;

  portENTER_CRITICAL(&eapNrStateMux);
  // 整线静默 >=60s = 整车真睡过。醒来是全新一轮：续窗预算和周期起点复位。
  if (busGap >= FEIFAN_EAP_NR_SLEEP_RESET_MS) {
    eapNrRearms = 0;
    eapNrCycleStartMs = 0;
    eapNrCycleFrames = 0;    // 新周期：600 帧预算复位
  }

  const uint32_t windowMs = eapNrLeaseEnabled ? FEIFAN_EAP_NR_LEASE_WINDOW_MS
                                              : FEIFAN_EAP_NR_WINDOW_MS;
  const uint32_t maxFrames = eapNrLeaseEnabled ? FEIFAN_EAP_NR_LEASE_MAX_FRAMES
                                               : FEIFAN_EAP_NR_MAX_FRAMES;
  const uint32_t cycleMs = eapNrLeaseEnabled ? FEIFAN_EAP_NR_LEASE_CYCLE_MS
                                             : FEIFAN_EAP_NR_CYCLE_MAX_MS;
  const bool windowActive = eapNrArmedMs != 0u &&
      (uint32_t)(now - eapNrArmedMs) <= windowMs &&
      eapNrBurst < maxFrames;
  const bool cycleOk = (eapNrCycleStartMs == 0u) ||
      (uint32_t)(now - eapNrCycleStartMs) <= cycleMs;

  if (!cycleOk || (!eapNrLeaseEnabled && eapNrRearms >= FEIFAN_EAP_NR_MAX_REARMS)) {
    portEXIT_CRITICAL(&eapNrStateMux);
    return;
  }
  if (windowActive && eapNrArmedMs != 0u &&
      (uint32_t)(now - eapNrArmedMs) < FEIFAN_EAP_NR_REARM_MIN_GAP_MS) {
    portEXIT_CRITICAL(&eapNrStateMux);
    return;
  }

  const bool wasArmed = (eapNrArmedMs != 0u);   // 上电首次开窗不占续窗预算
  eapNrArmedMs = now ? now : 1u;
  if (eapNrCycleStartMs == 0u) eapNrCycleStartMs = eapNrArmedMs;
  if (wasArmed) eapNrRearms++;
  eapNrBurst = 0;
  eapNrLastReplayMs = 0;
  eapNrGateRetryMs = 0;
  // 新窗口刚开，还没证明 echo 发得出去：先让补发接管。
  eapNrStockMs = 0;
  eapNrLastEchoOk = false;
  if (eapNrWakeRearms != 0xFFFFFFFFu) eapNrWakeRearms++;
  portEXIT_CRITICAL(&eapNrStateMux);
}

// ── 周期性补发：由独立任务调用 ─────────────────
static void feifanEapNrTick() {
  const uint32_t now = (uint32_t)millis();
  feifanEapNrMaybeRearm(now);

  if (!eapNrEnabled) return;
  // 只对被封禁车 + 已开 TLSSC 恢复的场合有意义；少一个都不动手。
  if (!bannedCar || !tlsscRestoreEnabled) return;
  if (!activeCanBIsChassis()) return;
  if (!twaiReady || canTxAdministrativeHold || canUsbPassive()) return;
  // 闸门未开时首帧未发前每 15ms 快速探测抢跑，发出首帧后回退 100ms 节流。
  const uint32_t gateRetryMs = (eapNrBurst == 0u) ? 15u : 100u;
  if (eapNrGateRetryMs && (uint32_t)(now - eapNrGateRetryMs) < gateRetryMs) return;

  // Apply the same conservative ceiling to both stored settings without
  // shortening the legacy scheduler's rearm interval.
  const uint32_t windowMs = FEIFAN_EAP_NR_LEASE_WINDOW_MS;
  const uint32_t maxFrames = FEIFAN_EAP_NR_LEASE_MAX_FRAMES;
  const uint32_t cycleMs = eapNrLeaseEnabled ? FEIFAN_EAP_NR_LEASE_CYCLE_MS
                                             : FEIFAN_EAP_NR_CYCLE_MAX_MS;
  if (eapNrArmedMs == 0) eapNrArmedMs = now ? now : 1u;
  if ((uint32_t)(now - eapNrArmedMs) > windowMs) return;
  if (eapNrBurst >= maxFrames) return;
  // 两道总闸（只对租约模式生效，老模式保留原来的 10 分钟周期闸）：
  // 单次唤醒周期累计补发时长和帧数都封顶，防止「车一直发帧 → 我们一直续」。
  if (eapNrCycleStartMs != 0u &&
      (uint32_t)(now - eapNrCycleStartMs) > cycleMs) return;
  if (eapNrLeaseEnabled &&
      eapNrCycleFrames >= FEIFAN_EAP_NR_LEASE_CYCLE_FRAMES) return;
  if (!eapNrFrameValid) { eapNrReplaySkip++; return; }

  // Only restrict already scheduled periodic traffic. Do not reset the
  // previous deadlines or budgets when the car returns to Park.
  if (parkingReplaySnapshot(now).block(now, FEIFAN_EAP_NR_STOCK_FRESH_MS)) return;

  // 租约模式：按已发帧数走稀疏节奏（200ms → 2s → 5s），不再固定 10 Hz。
  // 老模式：唤醒后前 5 秒 20 Hz 抢占，之后回到 10 Hz。
  uint32_t period;
  if (eapNrLeaseEnabled) {
    period = (eapNrBurst < FEIFAN_EAP_NR_LEASE_FAST_UNTIL) ? FEIFAN_EAP_NR_LEASE_FAST_MS
           : (eapNrBurst < FEIFAN_EAP_NR_LEASE_MID_UNTIL)  ? FEIFAN_EAP_NR_LEASE_MID_MS
                                                          : FEIFAN_EAP_NR_LEASE_SLOW_MS;
  } else {
    period = ((uint32_t)(now - eapNrArmedMs) < FEIFAN_EAP_NR_WAKE_FAST_MS)
                 ? FEIFAN_EAP_NR_WAKE_PERIOD_MS
                 : FEIFAN_EAP_NR_PERIOD_MS;
  }
  if (eapNrLastReplayMs && (uint32_t)(now - eapNrLastReplayMs) < period) return;

  twai_message_t out = {};
  out.identifier = 0x331;
  out.extd = 0;
  out.rtr = 0;
  out.data_length_code = eapNrFrameLen;
  for (uint8_t i = 0; i < eapNrFrameLen; i++) out.data[i] = eapNrFrame[i];

  const esp_err_t err = canTxTwaiTransmitWithMask(
      &out, canTxEpochSnapshot(), CAN_TX_FRESH_VH);
  eapNrLastErr = (int16_t)err;
  if (err == ESP_ERR_TIMEOUT) {
    // TX 屏障锁被别的注入短暂占用（爆闪/AP/维护等），本周期让位。
    // 这不是「帧发不出去」：不推进节流时间戳、不计入 burst，下个周期自然重试。
    eapNrReplayBusy++;
    return;
  }
  if (err == ESP_ERR_INVALID_STATE) {
    // 闸门没开，典型是车还在睡、CAN_TX_FRESH_VH 未满足。
    // 这绝不是「帧发不出去」：不能计进 fail，更不能消耗 burst。
    eapNrReplaySkip++;
    eapNrGateRetryMs = now ? now : 1u;
    return;
  }
  eapNrLastReplayMs = now ? now : 1u;
  portENTER_CRITICAL(&eapNrStateMux);
  eapNrBurst++;
  if (eapNrCycleFrames != 0xFFFFFFFFu) eapNrCycleFrames++;
  portEXIT_CRITICAL(&eapNrStateMux);
  if (err == ESP_OK) eapNrReplayOk++;
  else eapNrReplayFail++;
}

// 独立 FreeRTOS 任务：平时休眠，收到唤醒通知/echo失败/用户切换时即时抢占补发
static void feifanEapNrTask(void *) {
  eapNrTaskHandle = xTaskGetCurrentTaskHandle();
  for (;;) {
    feifanEapNrTick();
    const bool fastWake = eapNrLeaseEnabled
                              ? (eapNrBurst < FEIFAN_EAP_NR_LEASE_FAST_UNTIL)
                              : (eapNrArmedMs != 0u &&
                                 (uint32_t)((uint32_t)millis() - eapNrArmedMs) < FEIFAN_EAP_NR_WAKE_FAST_MS);
    const uint32_t waitMs = fastWake ? 50u : 100u;
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(waitMs));
  }
}

static String feifanEapNrConfigJson() {
  String j = "{";
  const uint32_t sampledAt = (uint32_t)millis();
  const char *parkBlock = parkingReplaySnapshot(sampledAt).block(
      sampledAt, FEIFAN_EAP_NR_STOCK_FRESH_MS);
  j += "\"bootResult\":\""; j += eapNrBootResult;
  j += "\",\"bootCheckMs\":"; j += String((unsigned long)eapNrBootCheckMs);
  j += ",\"bootOk\":"; j += String((unsigned long)eapNrBootOk);
  j += ",\"bootFail\":"; j += String((unsigned long)eapNrBootFail);
  j += ",\"moduleUptimeS\":"; j += String((unsigned long)((sampledAt - bootTime) / 1000u));
  j += ",\"moduleReset\":\""; j += resetReasonName(esp_reset_reason());
  j += "\",\"lastQuietGapMs\":"; j += String((unsigned long)eapNrLastQuietGapMs);
  j += ",\"parkBlock\":\""; j += parkBlock ? parkBlock : ""; j += "\",";
  j += "\"enabled\":"; j += eapNrEnabled ? "true" : "false";
  j += ",\"prereq\":";  // 页面据此提示「还要开哪两个开关」
  j += (bannedCar && tlsscRestoreEnabled) ? "true" : "false";
  j += ",\"banned\":"; j += bannedCar ? "true" : "false";
  j += ",\"restore\":"; j += tlsscRestoreEnabled ? "true" : "false";
  j += ",\"cacheValid\":"; j += eapNrFrameValid ? "true" : "false";
  j += ",\"cacheLen\":"; j += String((unsigned)eapNrFrameLen);
  j += ",\"cacheHex\":\"";
  if (eapNrFrameValid) {
    for (uint8_t i = 0; i < eapNrFrameLen; i++) {
      char b[3];
      snprintf(b, sizeof(b), "%02X", eapNrFrame[i]);
      j += b;
    }
  }
  j += "\",\"stockRx\":"; j += String((unsigned long)eapNrStockRx);
  j += ",\"restoreTxOk\":"; j += String((unsigned long)eapNrRestoreTxOk);
  j += ",\"restoreTxFail\":"; j += String((unsigned long)eapNrRestoreTxFail);
  j += ",\"restoreSkip\":"; j += String((unsigned long)eapNrRestoreSkip);
  j += ",\"stockMs\":"; j += String((unsigned long)eapNrStockMs);
  j += ",\"replayOk\":"; j += String((unsigned long)eapNrReplayOk);
  j += ",\"replayFail\":"; j += String((unsigned long)eapNrReplayFail);
  j += ",\"replayBusy\":"; j += String((unsigned long)eapNrReplayBusy);
  j += ",\"replaySkip\":"; j += String((unsigned long)eapNrReplaySkip);
  j += ",\"echoStale\":"; j += String((unsigned long)eapNrEchoStale);
  j += ",\"burst\":"; j += String((unsigned)eapNrBurst);
  j += ",\"lastMs\":"; j += String((unsigned long)eapNrLastReplayMs);
  j += ",\"lastErr\":"; j += String((int)eapNrLastErr);
  j += ",\"lastErrName\":\"";
  // 0x107 = ESP_ERR_TIMEOUT（锁忙，已单列 busy）；0x103 = INVALID_STATE；
  // 0x10B = ESP_FAIL。页面直接显示名字，不再只给一个截断的数字。
  switch ((uint16_t)eapNrLastErr) {
    case 0: j += "OK"; break;
    case 0x107: j += "TX-busy"; break;
    case 0x103: j += "gate-closed"; break;
    case 0x10B: j += "send-failed"; break;
    default: j += "other"; break;
  }
  j += "\",\"profileOk\":"; j += (activeCanBIsChassis() && !activeProfileIsYl()) ? "true" : "false";
  j += ",\"lastEchoOk\":"; j += eapNrLastEchoOk ? "true" : "false";
  j += ",\"wakeRearms\":"; j += String((unsigned long)eapNrWakeRearms);
  // Report the effective ceiling, including for legacy configurations.
  {
    const uint32_t nowMs = (uint32_t)millis();
    const uint32_t winMs = FEIFAN_EAP_NR_LEASE_WINDOW_MS;
    const uint32_t maxFr = FEIFAN_EAP_NR_LEASE_MAX_FRAMES;
    uint32_t left = 0;
    if (eapNrArmedMs != 0u &&
        (uint32_t)(nowMs - eapNrArmedMs) <= winMs)
      left = (winMs - (uint32_t)(nowMs - eapNrArmedMs)) / 1000u;
    j += ",\"windowLeft\":"; j += String((unsigned long)left);
    j += ",\"windowMs\":"; j += String((unsigned long)winMs);
    j += ",\"maxFrames\":"; j += String((unsigned)maxFr);
  }
  // ── 稀疏租约模式（amen.4）───────────────────────────────────
  j += ",\"lease\":"; j += eapNrLeaseEnabled ? "true" : "false";
  j += ",\"leaseRenew\":"; j += String((unsigned long)eapNrLeaseRenew);
  j += ",\"leaseCycleFrames\":"; j += String((unsigned long)eapNrCycleFrames);
  j += ",\"leaseCycleFramesMax\":"; j += String((unsigned)FEIFAN_EAP_NR_LEASE_CYCLE_FRAMES);
  // ── 封顶续窗与重启事件日志（amen.3）──────────────────────────
  j += ",\"rearms\":"; j += String((unsigned long)eapNrRearms);
  j += ",\"maxRearms\":"; j += String((unsigned long)FEIFAN_EAP_NR_MAX_REARMS);
  {
    const uint32_t nowMs = (uint32_t)millis();
    const uint32_t cycMs = eapNrLeaseEnabled ? FEIFAN_EAP_NR_LEASE_CYCLE_MS
                                             : FEIFAN_EAP_NR_CYCLE_MAX_MS;
    uint32_t cycleLeft = 0;
    if (eapNrCycleStartMs != 0u) {
      const uint32_t used = (uint32_t)(nowMs - eapNrCycleStartMs);
      if (used <= cycMs) cycleLeft = (cycMs - used) / 1000u;
    }
    j += ",\"cycleLeft\":"; j += String((unsigned long)cycleLeft);
  }
  j += ",\"rebootEvents\":"; j += String((unsigned long)eapNrRebootEvents);
  j += ",\"rebootLog\":[";
  {
    const uint8_t cap = (uint8_t)FEIFAN_EAP_NR_RBT_CAP;
    const uint8_t count = (eapNrRebootEvents < (uint32_t)cap)
                              ? (uint8_t)eapNrRebootEvents : cap;
    for (uint8_t k = 0; k < count; k++) {   // 最新一条在前
      const uint8_t idx = (uint8_t)((eapNrRbtHead + cap - 1u - k) % cap);
      const EapNrRebootRec &r = eapNrRbtLog[idx];
      if (k) j += ",";
      j += "{\"t\":"; j += String((unsigned long)r.atMs);
      j += ",\"gapMs\":"; j += String((unsigned long)r.gapMs);
      j += ",\"burst\":"; j += String((unsigned)r.burst);
      j += ",\"replayOk\":"; j += String((unsigned long)r.replayOk);
      j += ",\"lastTxAgoMs\":"; j += String((unsigned long)r.lastTxAgoMs);
      j += ",\"windowOpen\":"; j += r.windowOpen ? "true" : "false";
      j += "}";
    }
  }
  j += "]";
  j += ",\"epoch\":\""; j += canTxEpochSnapshot() ? "live" : "boot";
  j += "\"}";
  return j;
}
