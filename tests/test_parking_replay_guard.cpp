// Host-only fakes: no driver is linked. Every attempted write fails the test.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
struct String : std::string {
  using std::string::string;
  String(unsigned long x):std::string(std::to_string(x)){}
  String(unsigned x):std::string(std::to_string(x)){}
  String(int x):std::string(std::to_string(x)){}
};
struct Preferences {
  bool begin(const char*,bool){return false;}
  void end(){}
  bool getBool(const char*,bool b){return b;}
  bool isKey(const char*){return false;}
  uint8_t getUChar(const char*,uint8_t v){return v;}
  String getString(const char*,const char *s){return s;}
  int putString(const char*,const char*){return 0;}
  int putUChar(const char*,uint8_t){return 0;}
  int putBool(const char*,bool){return 0;}
};
using TaskHandle_t=void*;
using portMUX_TYPE=int;
using esp_err_t=int;
constexpr int portMUX_INITIALIZER_UNLOCKED=0,ESP_OK=0,ESP_ERR_TIMEOUT=0x107,ESP_ERR_INVALID_STATE=0x103;
constexpr uint8_t TESLA_GEAR_INVALID=0,TESLA_GEAR_P=1,CAN_TX_FRESH_VH=2;
constexpr uint32_t R79_AP_DAS_FRESH_MS=3000;
struct twai_message_t {uint32_t identifier;uint8_t flags,extd,rtr,data_length_code,data[8];};
int stateMux=0;
void portENTER_CRITICAL(int*){}
void portEXIT_CRITICAL(int*){}
void xTaskNotifyGive(TaskHandle_t){}
TaskHandle_t xTaskGetCurrentTaskHandle(){return nullptr;}
void ulTaskNotifyTake(bool,uint32_t){}
constexpr bool pdTRUE=true;
uint32_t pdMS_TO_TICKS(uint32_t v){return v;}
uint32_t now=10000,bootTime=100,canRecoveryWakeCount=0,lastCanBFrameMs=0,lastDASStatusMillis=now;
bool gearValid=true,gateParked=true,gateAPActive=false,gateSummoning=false,remote=false;
bool dasAutopilotStateValid=true,twaiReady=true,canTxAdministrativeHold=false,p4MasterKill=false;
bool bannedCar=true,tlsscRestoreEnabled=true;
uint8_t gear=TESLA_GEAR_P;
uint32_t millis(){return now;}
int esp_reset_reason(){return 0;}
const char *resetReasonName(int){return "POWERON";}
bool r79FreshGearRawLocked(uint32_t,uint8_t& raw){raw=gear;return gearValid;}
bool r79RemoteStartupEvidenceLocked(uint32_t){return remote;}
bool activeProfileIsYl(){return false;}
bool activeCanBIsChassis(){return true;}
bool canUsbPassive(){return false;}
bool p4CanAllRunning(){return false;}
uint32_t canTxEpochSnapshot(){return 1;}
void serviceSettingsRecordRestoreTx(bool){}
static uint8_t fsdHideGradeFor331(){return 0;}
int p4CanSendB(const twai_message_t*,int){assert(false);return -1;}
int canTxTwaiTransmitWithMask(const twai_message_t*,uint32_t,uint8_t){assert(false);return -1;}
#include "feifan_eap_norestart.h"

static void blocked(const char *reason){
  const auto g=parkingReplaySnapshot(now);
  const char *block=g.block(now,FEIFAN_EAP_NR_STOCK_FRESH_MS);
  assert(block&&strcmp(block,reason)==0);
  assert(!feifanEapNrPriorityYield(now));
  feifanEapNrTick();
  assert(eapNrBurst==0&&eapNrCycleFrames==0);
}
int main(){
  eapNrFrameValid=true;
  feifanEapNrBootPrime();
  assert(!strcmp(eapNrBootResult,"can-not-ready"));
  assert(eapNrBootCheckMs==9900&&eapNrBootOk==0&&eapNrBootFail==0);
  eapNrEpochSeen=1;eapNrArmedMs=now-100;
  for(bool lease:{true,false}){
    eapNrLeaseEnabled=lease;
    gearValid=false;blocked("gear-unknown");gearValid=true;
    gear=4;blocked("not-parked");gear=TESLA_GEAR_P;
    gateParked=false;blocked("not-parked");gateParked=true;
    gateAPActive=true;blocked("assist-active");gateAPActive=false;
    gateSummoning=true;blocked("summoning");gateSummoning=false;
    remote=true;blocked("summoning");remote=false;
    dasAutopilotStateValid=false;blocked("assist-unknown");dasAutopilotStateValid=true;
    lastDASStatusMillis=now-3001;blocked("assist-unknown");lastDASStatusMillis=now;
    eapNrLastEchoOk=false;eapNrStockMs=0;
    eapNrLastVehicleMs=now+1;blocked("vehicle-active");
    eapNrLastVehicleMs=now-1999;blocked("vehicle-active");
    eapNrLastVehicleMs=0;
    eapNrBurst=40;feifanEapNrTick();assert(eapNrBurst==40);
    eapNrBurst=0;eapNrArmedMs=now-120001u;feifanEapNrTick();
    assert(eapNrBurst==0);
    eapNrArmedMs=now-100;
    const auto status=feifanEapNrConfigJson();
    assert(status.find("\"maxFrames\":40,")!=String::npos);
    assert(status.find("\"windowMs\":120000,")!=String::npos);
  }
  assert(!parkingReplaySnapshot(now).block(now,2000));
  assert(parkingLongGapMs(0,90000)==0&&parkingLongGapMs(1,60000)==0);
  assert(parkingLongGapMs(1,60001)==60000);
  assert(parkingLongGapMs(UINT32_MAX-49999,40000)==90000);
  feifanEapNrObserveBusActivity(100,90100);
  feifanEapNrObserveBusActivity(90100,90101);
  assert(eapNrLastQuietGapMs==90000);
  gateParked=false;
  const String report=feifanEapNrConfigJson();
  assert(report.find("\"bootResult\":\"can-not-ready\"")!=String::npos);
  assert(report.find("\"parkBlock\":\"not-parked\"")!=String::npos);
  puts(report.c_str());
}
