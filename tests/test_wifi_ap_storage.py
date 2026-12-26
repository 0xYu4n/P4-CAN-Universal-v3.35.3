"""Fault-inject storage errors in the actual hotspot save and rename code."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
web = (root / 'web_api.h').read_text()
storage = web[web.index('static bool wifiApTextHasControl'):web.index('static bool wifiApStartOnce')]
apply = web[web.index('static void httpWifiApply()'):web.index('  const bool changed = (ssid != wifiApActiveSsid)')]
source = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
using String = std::string;
using nvs_handle_t = int;
using esp_err_t = int;
constexpr int NVS_READONLY=1, ESP_OK=0, ESP_ERR_NVS_NOT_FOUND=1;
static bool readFail=false, writeFail=false, legacy=false;
static std::vector<unsigned char> blob;
static void wifiApBuildDefaultSsid(String &s) { s="fallback"; }
static int nvs_open(const char*, int, int*) { return legacy ? ESP_OK : ESP_ERR_NVS_NOT_FOUND; }
static int nvs_get_str(int, const char* key, char* buf, size_t* n) {
  const char* v = strcmp(key,"ssid")==0 ? "old-ap" : "old-pass";
  assert(strlen(v)<*n);
  strcpy(buf,v);
  return ESP_OK;
}
static void nvs_close(int) {}
static bool nvsCheckedReadBlob(const char*,const char*,void* data,size_t len,bool& found) {
  found=!blob.empty();
  if(readFail || (found && len!=blob.size())) return false;
  if(found) memcpy(data,blob.data(),len);
  return true;
}
static bool nvsCheckedWriteBlob(const char*,const char*,const void* data,size_t len) {
  if(writeFail) return false;
  const auto *ptr=static_cast<const unsigned char*>(data);
  blob.assign(ptr,ptr+len);
  return true;
}
static String wifiApJsonEscape(const String& s) { return s; }
struct {
  int error=0;
  bool hasArg(String key) { return key=="ssid"; }
  String arg(String) { return "renamed"; }
  void send(int code,const char*,String) { error=code; }
} server;
''' + storage + apply + r'''
}
int main() {
  String s,p;
  assert(wifiApLoadConfig(s,p) && s=="fallback" && p=="12345678");
  legacy=true;
  assert(wifiApLoadConfig(s,p) && s=="old-ap" && p=="old-pass");
  writeFail=true;
  assert(!wifiApPersistConfig("new-ap","new-pass"));
  assert(wifiApLoadConfig(s,p) && s=="old-ap" && p=="old-pass");
  writeFail=false;
  assert(wifiApPersistConfig("new-ap","new-pass"));
  httpWifiApply();
  assert(!server.error && wifiApLoadConfig(s,p) && s=="renamed" && p=="new-pass");
  const auto before=blob;
  readFail=true;
  httpWifiApply();
  assert(server.error==500 && blob==before);
  readFail=false;
  writeFail=true;
  assert(!wifiApPersistConfig("fail-ap","fail-pass") && blob==before);
  writeFail=false;
  assert(wifiApPersistConfig(String(32,'s'),String(63,'p')));
  assert(wifiApLoadConfig(s,p) && s==String(32,'s') && p==String(63,'p'));
  blob[32]='x';
  assert(!wifiApLoadConfig(s,p));
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / 'wifi.cpp'
    path.write_text(source)
    binary = path.with_suffix('')
    subprocess.run(shlex.split(os.environ.get('CXX','g++')) +
                   ['-std=c++17','-Wall','-Wextra','-Werror',str(path),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
