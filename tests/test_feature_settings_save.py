"""Exercise the two feature HTTP handlers with independent write failures."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

web = (Path(__file__).resolve().parents[1] / "web_api.h").read_text()
start = web.index("static bool httpSaveFeatureRestore(")
end = web.index("\n}", web.index("static void httpFeatureTlsscRestore()")) + 2
source = r'''
#include <cassert>
#include <cstring>
struct FeatureCfgSnapshot { bool banned, restore; };
static FeatureCfgSnapshot runtime, stored;
static bool bannedCar, request, serviceValue, failService;
static int failWrite, writes, publishes;
static struct {
  int status;
  const char* body;
  void send(int code, const char*, const char* json) { status=code; body=json; }
} server;
static bool httpBoolArg(const char*, bool &out) { out=request; return true; }
static FeatureCfgSnapshot featureCfgRuntimeSnapshot() { return runtime; }
static bool featureCfgPersistCandidate(FeatureCfgSnapshot next) {
  if (++writes==failWrite) return false;
  stored=next;
  return true;
}
static bool serviceSettingsSetRestore(bool on) {
  if (failService) return false;
  serviceValue=on;
  return true;
}
static void featureCfgRuntimeRestore(FeatureCfgSnapshot next) { ++publishes; runtime=next; }
static const char* v3FeaturePolicyJson() { return "{}"; }
inline void lightingEapOverrideClear() {}
inline unsigned millis() { return 1; }
inline void feifanEapNrApplySessionState(bool, unsigned) {}
''' + web[start:end] + r'''
static void reset() {
  server={}; runtime=stored={true,true}; serviceValue=bannedCar=true;
  request=failService=false; writes=publishes=failWrite=0;
}
int main() {
  using Handler = void (*)();
  Handler handlers[] = {httpFeatureBanned, httpFeatureTlsscRestore};
  for (auto handler: handlers) {
    reset(); failService=true; handler();
    assert(server.status==503 && publishes==0 && stored.banned && stored.restore && serviceValue);
    reset(); failWrite=1; handler();
    assert(server.status==500 && publishes==0 && writes==1 && serviceValue);
    reset(); failService=true; failWrite=2; handler();
    assert(server.status==500 && publishes==0 && strstr(server.body,"rollback"));
    reset(); handler();
    assert(server.status==200 && publishes==1 && !runtime.restore && !stored.restore && !serviceValue);
    assert(runtime.banned==(handler==httpFeatureTlsscRestore));
  }
  reset(); request=true; bannedCar=false; httpFeatureTlsscRestore();
  assert(server.status==409 && writes==0);
  reset(); request=true; stored.restore=runtime.restore=serviceValue=false;
  failService=true; httpFeatureTlsscRestore();
  assert(server.status==503 && !stored.restore && !runtime.restore && !serviceValue);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / 'settings.cpp'
    path.write_text(source)
    binary = path.with_suffix('')
    subprocess.run(shlex.split(os.environ.get('CXX','g++')) +
                   ['-std=c++17','-Wall','-Wextra','-Werror',str(path),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
