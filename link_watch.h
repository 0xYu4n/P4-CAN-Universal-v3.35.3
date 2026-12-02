#pragma once
// ═══════════════════════════════════════════════════════════════════════════
// 链路心跳看门狗（amen.6 + 事件日志）
// ═══════════════════════════════════════════════════════════════════════════
//
// 替代 amen.5 的 UI 断流判据。上一版用 0x353 静默 >=2 s 推断「UI 重启」，
// 实测两次屏幕黑屏期间 0x353 一帧没丢（时效始终 0.13 / 1.06 s），前提不成立。
// 所以同时盯四条候选心跳，各自记「最大间隔 / 最近一次间隔 / 掉线次数」：
//   · 0x353 UI_status            中控状态帧（A/B 双路同内容）
//   · 0x3F8 UI_driverAssistControl  UI 侧驾驶辅助控制帧（CAN B）
//   · 0x3FD UI_autopilotControl   UI 侧自动驾驶控制帧（CAN B）
//   · 0x399 DAS_status            DAS/AP 状态帧（Party CAN A）
//   · 0x249 SCCM_stalk            转向灯杆状态（只在 CAN B，判「板子卡了」还是「车停发」）
//
// 0x249 是判别项：CAN B 上还有没有别的帧在走。若 0x3F8/0x3FD 断而 0x249 不断，
// 是车端 UI 停发；若 0x249 一起断，是我们的 can2 接收任务卡住，与车机无关。
//
// 掉线计数阈值 1 s（0x3F8 周期就在 1 s 上下，会有假计数，看最大间隔列）。
// 事件日志阈值 3 s：任一条线间隔 >=3 s 就记一条，含恢复时刻、时长、同时掉线的
// 其它线，保留最近 8 条。黑屏不用凭记忆对时间，事后翻记录即可。
//
// 只在 RAM 计数，不写 NVS；上电清零，可用 /api/diag/link-watch/reset 手动清。
// ═══════════════════════════════════════════════════════════════════════════

#define LINK_WATCH_MIN_MS 1000u
#define LINK_WATCH_EVENT_MIN_MS 3000u
#define LINK_WATCH_COUNT 5u
#define LINK_WATCH_EVENT_CAP 8u

struct LinkWatchRec {
  uint16_t id;
  const char *name;
  uint32_t firstMs;    // 本上电第一次看到该 ID
  uint32_t lastMs;     // 最近一帧
  uint32_t maxGapMs;   // 最大间隔
  uint32_t lastGapMs;  // 最近一次被判为掉线的间隔
  uint32_t drops;      // 掉线次数（间隔 >= LINK_WATCH_MIN_MS）
  uint32_t frames;     // 帧数
};

struct LinkWatchEvent {
  uint32_t atMs;    // 该帧回来的时刻（上电后毫秒）
  uint32_t gapMs;   // 这次静默实际时长
  uint8_t mask;     // bit i = 第 i 条线此刻也已静默 >=3 s（含触发线自己）
  uint8_t trigger;  // 触发本条记录的线序号
};

static LinkWatchRec linkWatch[LINK_WATCH_COUNT] = {
    {0x353, "UI_status", 0, 0, 0, 0, 0, 0},
    {0x3F8, "UI_driverAssist", 0, 0, 0, 0, 0, 0},
    {0x3FD, "UI_autopilot", 0, 0, 0, 0, 0, 0},
    {0x399, "DAS_status", 0, 0, 0, 0, 0, 0},
    {0x249, "SCCM_stalk", 0, 0, 0, 0, 0, 0},
};

static LinkWatchEvent linkWatchEvents[LINK_WATCH_EVENT_CAP] = {};
static uint8_t linkWatchEventHead = 0;   // 下一条写入位置
static uint8_t linkWatchEventCount = 0;  // 已记录条数（上限 CAP）

static inline void linkWatchPushEvent(uint32_t atMs, uint32_t gapMs, uint8_t mask, uint8_t trigger) {
  LinkWatchEvent &e = linkWatchEvents[linkWatchEventHead];
  e.atMs = atMs;
  e.gapMs = gapMs;
  e.mask = mask;
  e.trigger = trigger;
  linkWatchEventHead = (uint8_t)((linkWatchEventHead + 1u) % LINK_WATCH_EVENT_CAP);
  if (linkWatchEventCount < LINK_WATCH_EVENT_CAP) linkWatchEventCount++;
}

// 逐帧调用（CAN 接收任务里，一次遍历四条，成本可忽略）。
static inline void linkWatchObserve(uint16_t id, uint32_t now) {
  for (uint8_t i = 0; i < LINK_WATCH_COUNT; i++) {
    if (linkWatch[i].id != id) continue;
    LinkWatchRec &r = linkWatch[i];
    if (r.lastMs != 0u) {
      const uint32_t gap = (uint32_t)(now - r.lastMs);
      if (gap >= LINK_WATCH_MIN_MS) {
        r.drops++;
        r.lastGapMs = gap;
      }
      if (gap > r.maxGapMs) r.maxGapMs = gap;
      if (gap >= LINK_WATCH_EVENT_MIN_MS) {
        // 记事件时顺手看其它线：此刻仍静默 >=3 s 的，算同一次事件里一起掉的。
        uint8_t mask = (uint8_t)(1u << i);
        for (uint8_t j = 0; j < LINK_WATCH_COUNT; j++) {
          if (j == i || linkWatch[j].lastMs == 0u) continue;
          if ((uint32_t)(now - linkWatch[j].lastMs) >= LINK_WATCH_EVENT_MIN_MS)
            mask |= (uint8_t)(1u << j);
        }
        linkWatchPushEvent(now, gap, mask, i);
      }
    } else {
      r.firstMs = now;
    }
    r.lastMs = now;
    r.frames++;
    return;
  }
}

static inline void linkWatchClear() {
  for (uint8_t i = 0; i < LINK_WATCH_COUNT; i++) {
    linkWatch[i].firstMs = 0;
    linkWatch[i].lastMs = 0;
    linkWatch[i].maxGapMs = 0;
    linkWatch[i].lastGapMs = 0;
    linkWatch[i].drops = 0;
    linkWatch[i].frames = 0;
  }
  linkWatchEventHead = 0;
  linkWatchEventCount = 0;
}

// GET /api/diag/link-watch
static String linkWatchStatusJson() {
  const uint32_t now = (uint32_t)millis();
  String j = "{";
  j += "\"ok\":true";
  j += ",\"thresholdMs\":"; j += String((unsigned long)LINK_WATCH_MIN_MS);
  j += ",\"eventMinMs\":"; j += String((unsigned long)LINK_WATCH_EVENT_MIN_MS);
  j += ",\"upSec\":"; j += String((unsigned long)(now / 1000UL));
  j += ",\"lines\":[";
  for (uint8_t i = 0; i < LINK_WATCH_COUNT; i++) {
    const LinkWatchRec &r = linkWatch[i];
    if (i) j += ",";
    j += "{\"id\":\"0x"; j += String(r.id, HEX); j += "\"";
    j += ",\"name\":\""; j += r.name; j += "\"";
    j += ",\"firstMs\":";
    j += r.firstMs ? String((unsigned long)r.firstMs) : String("null");
    j += ",\"ageMs\":";
    j += r.lastMs ? String((unsigned long)(now - r.lastMs)) : String("null");
    j += ",\"maxGapMs\":"; j += String((unsigned long)r.maxGapMs);
    j += ",\"lastGapMs\":"; j += String((unsigned long)r.lastGapMs);
    j += ",\"drops\":"; j += String((unsigned long)r.drops);
    j += ",\"frames\":"; j += String((unsigned long)r.frames);
    j += "}";
  }
  j += "],\"events\":[";
  // 最新在前
  for (uint8_t k = 0; k < linkWatchEventCount; k++) {
    const uint8_t idx = (uint8_t)((linkWatchEventHead + LINK_WATCH_EVENT_CAP - 1u - k) % LINK_WATCH_EVENT_CAP);
    const LinkWatchEvent &e = linkWatchEvents[idx];
    if (k) j += ",";
    j += "{\"upSec\":"; j += String((unsigned long)(e.atMs / 1000UL));
    j += ",\"gapMs\":"; j += String((unsigned long)e.gapMs);
    j += ",\"trigger\":\""; j += linkWatch[e.trigger].name; j += "\"";
    j += ",\"lines\":[";
    bool firstLine = true;
    for (uint8_t i = 0; i < LINK_WATCH_COUNT; i++) {
      if (!(e.mask & (uint8_t)(1u << i))) continue;
      if (!firstLine) j += ",";
      j += "\""; j += linkWatch[i].name; j += "\"";
      firstLine = false;
    }
    j += "]}";
  }
  j += "]}";
  return j;
}
