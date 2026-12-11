// 滚轮换挡安全判定宿主单测：g++ -std=c++17 -I . tests/test_scroll_gear_host.cpp
#include <cassert>
#include <cstdint>
#include <iostream>

#include "scroll_gear_pure.h"

static ScrollGearInputsPure readyIn(uint8_t req, uint8_t gear, uint32_t now) {
  ScrollGearInputsPure in = {};
  in.upDEnabled = true;
  in.downREnabled = true;
  in.req = req;
  in.reqMs = now - 50u;
  in.gear = gear;
  in.gearMs = now - 20u;
  in.speedValid = true;
  in.speedCentiKph = 0;
  in.speedMs = now - 20u;
  in.driverBrake = SCROLL_GEAR_BRAKE_APPLIED;
  in.brakeMs = now - 20u;
  in.apStateValid = true;
  in.apManual = true;
  return in;
}

static uint8_t decide(const ScrollGearInputsPure &in, uint32_t now, uint8_t &target) {
  return scrollGearDecidePure(in, now, target);
}

int main() {
  const uint32_t now = 100000u;
  uint8_t t = 0;

  // ── 允许：静止 + 踩刹车 + 数据新鲜 ──
  assert(decide(readyIn(SCROLL_GEAR_REQ_D, 1u, now), now, t) == SCROLL_GEAR_OK && t == SCROLL_GEAR_TARGET_D); // P->D
  assert(decide(readyIn(SCROLL_GEAR_REQ_D, 2u, now), now, t) == SCROLL_GEAR_OK && t == SCROLL_GEAR_TARGET_D); // R->D
  assert(decide(readyIn(SCROLL_GEAR_REQ_D, 3u, now), now, t) == SCROLL_GEAR_OK && t == SCROLL_GEAR_TARGET_D); // N->D
  assert(decide(readyIn(SCROLL_GEAR_REQ_R, 1u, now), now, t) == SCROLL_GEAR_OK && t == SCROLL_GEAR_TARGET_R); // P->R
  assert(decide(readyIn(SCROLL_GEAR_REQ_R, 4u, now), now, t) == SCROLL_GEAR_OK && t == SCROLL_GEAR_TARGET_R); // D->R
  assert(decide(readyIn(SCROLL_GEAR_REQ_R, 3u, now), now, t) == SCROLL_GEAR_OK && t == SCROLL_GEAR_TARGET_R); // N->R

  // ── 未踩刹车：一律拒绝（包括 D 挡停车调音量时向下滚）──
  for (uint8_t brake : {0u, 1u, 3u}) {
    auto in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.driverBrake = brake;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_NO_BRAKE && t == SCROLL_GEAR_TARGET_NONE);
  }

  // ── 车速非 0：一律拒绝（旧版 ≤ 8 km/h 即可换挡）──
  for (int32_t v : {9, -9, 100, 500, 800, -300}) {
    auto in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.speedCentiKph = v;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_MOVING);
  }
  {
    auto in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.speedCentiKph = 8;  // 1 个 LSB 抖动视为静止
    assert(decide(in, now, t) == SCROLL_GEAR_OK);
  }

  // ── 数据过期：车速 / 挡位 / 刹车任一路过期都拒绝（旧版缓存无时间戳）──
  {
    auto in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.speedMs = now - SCROLL_GEAR_FRESH_MS - 1u;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_SPEED_STALE);
    in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.speedMs = 0u;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_SPEED_STALE);
    in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.speedValid = false;  // 0x257 SNA
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_SPEED_STALE);
    in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.gearMs = now - SCROLL_GEAR_FRESH_MS - 1u;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_GEAR_STALE);
    in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.gear = 0u;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_GEAR_STALE);
    in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.brakeMs = now - SCROLL_GEAR_FRESH_MS - 1u;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_BRAKE_STALE);
    in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.brakeMs = 0u;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_BRAKE_STALE);
  }

  // ── 旧的滚轮动作不得在之后踩刹车时延迟生效 ──
  {
    auto in = readyIn(SCROLL_GEAR_REQ_D, 1u, now);
    in.reqMs = now - SCROLL_GEAR_REQ_TTL_MS - 1u;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_REQ_STALE);
  }

  // ── AP 接管时拒绝；DAS 状态未知时不阻断（刹车 + 零速已是硬条件）──
  {
    auto in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.apManual = false;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_AP_ACTIVE);
    in.apStateValid = false;
    assert(decide(in, now, t) == SCROLL_GEAR_OK);
  }

  // ── 方向开关独立 ──
  {
    auto in = readyIn(SCROLL_GEAR_REQ_R, 4u, now);
    in.downREnabled = false;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_DISABLED);
    in = readyIn(SCROLL_GEAR_REQ_D, 1u, now);
    in.upDEnabled = false;
    assert(decide(in, now, t) == SCROLL_GEAR_BLOCK_DISABLED);
  }

  // ── 已在目标挡位 / 无请求 ──
  assert(decide(readyIn(SCROLL_GEAR_REQ_D, 4u, now), now, t) == SCROLL_GEAR_BLOCK_SAME_GEAR);
  assert(decide(readyIn(SCROLL_GEAR_REQ_R, 2u, now), now, t) == SCROLL_GEAR_BLOCK_SAME_GEAR);
  assert(decide(readyIn(SCROLL_GEAR_REQ_NONE, 1u, now), now, t) == SCROLL_GEAR_BLOCK_NO_REQ);

  // ── millis() 回绕 ──
  {
    const uint32_t wrapNow = 30u;
    auto in = readyIn(SCROLL_GEAR_REQ_D, 1u, wrapNow);  // 时间戳在回绕前
    assert(decide(in, wrapNow, t) == SCROLL_GEAR_OK);
  }

  std::cout << "test_scroll_gear_host PASSED\n";
  return 0;
}
