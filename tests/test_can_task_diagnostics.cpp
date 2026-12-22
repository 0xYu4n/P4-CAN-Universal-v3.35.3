#include <cassert>
#include "can_task_diagnostics_pure.h"

int main() {
  // A never-started task must still time out, even when the clock wraps.
  assert(canTaskHeartbeatTimedOutPure(0, 0, 500));
  const uint32_t stamp = canTaskHeartbeatStampPure(0);
  assert(!canTaskHeartbeatTimedOutPure(UINT32_MAX, stamp, 500));
  assert(!canTaskHeartbeatTimedOutPure(0, stamp, 500));
  assert(!canTaskHeartbeatTimedOutPure(100, stamp, 500));
  assert(canTaskHeartbeatTimedOutPure(502, stamp, 500));
  assert(!canTaskHeartbeatTimedOutPure(100, UINT32_MAX - 399u, 500));
  assert(canTaskHeartbeatTimedOutPure(101, UINT32_MAX - 399u, 500));

  CanTaskLiveDiagnosticsPure d = {};
  assert(canTaskDiagnosticsSnapshotPure(d, 0, 0, 0).heartbeatAgeMs == UINT32_MAX);
  d.heartbeatCount = UINT32_MAX - 1u;
  d.lastHeartbeatMs = UINT32_MAX - 3u;
  canTaskDiagnosticsPulsePure(d, UINT32_MAX);
  canTaskDiagnosticsHeartbeatPure(d, 0, 0);
  assert(d.heartbeatCount == UINT32_MAX && d.maxHeartbeatGapMs == 3);
  assert(canTaskDiagnosticsSnapshotPure(d, 12, 0, 0).heartbeatAgeMs == 12);
  canTaskDiagnosticsPulsePure(d, 17);
  assert(d.heartbeatCount == UINT32_MAX && d.maxHeartbeatGapMs == 17);
  assert(canRxOverflowTotalPure(15, 26) == 41);
  assert(canRxOverflowTotalPure(UINT32_MAX, 1) == UINT32_MAX);
  assert(canRxOverflowTotalPure(2, UINT32_MAX) == UINT32_MAX);
}
