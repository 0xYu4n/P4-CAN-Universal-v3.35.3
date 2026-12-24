// Exercise the actual HTTP-facing state and service loop with in-memory CAN.
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include "lighting/lighting_reference_pure.h"
using portMUX_TYPE=int;
using esp_err_t=int;
constexpr int portMUX_INITIALIZER_UNLOCKED=0,ESP_OK=0,ESP_ERR_TIMEOUT=1,
              ESP_ERR_INVALID_ARG=2,ESP_ERR_INVALID_STATE=3,ESP_FAIL=-1;
constexpr uint8_t P4_BODY=0,TESLA_GEAR_P=1;
#define pdMS_TO_TICKS(x) (x)
uint32_t now=1000,gear118Ms=now,lastDASStatusMillis=now,driverMonitoringApEnteredMs=0;
uint8_t gear118Raw=4,dasAutopilotState4=0;
int stateMux=0,tx=0;
bool gateParked=false,gateAPActive=false,dasAutopilotStateValid=true;
bool vehicleProfileSetupMode=false,vehicleProfileNvsError=false,twaiReady=true;
bool p4MasterKill=false,canTxAdministrativeHold=false,passive=false;
void portENTER_CRITICAL(int*){}
void portEXIT_CRITICAL(int*){}
uint32_t millis(){return now;}
void vTaskDelay(int){}
bool canUsbPassive(){return passive;}
uint8_t p4CanBusB(){return 1;}
const char *esp_err_to_name(int){return "failed";}
uint8_t driverMonitoringDelaySanitizePure(int32_t v){return uint8_t(v);}
uint32_t driverMonitoringDelayRemainingMsPure(uint8_t,bool,uint32_t,uint32_t){return 0;}
struct CanFrame {uint32_t can_id;uint8_t bus,can_dlc,data[8];};
struct twai_message_t {uint32_t identifier;bool extd,rtr;uint8_t data_length_code,data[8];};
int p4CanSendFrame(const CanFrame*){++tx;return ESP_OK;}
int p4CanSendB(const twai_message_t*,int){++tx;return ESP_OK;}
struct Preferences {
  bool begin(const char*,bool){return true;}
  bool getBool(const char*,bool b){return b;}
  uint8_t getUChar(const char*,uint8_t v){return v;}
  int putBool(const char*,bool){return 1;}
  int putUChar(const char*,uint8_t){return 1;}
  void end(){}
};
struct String: std::string {
  using std::string::string;
  using std::string::operator+=;
  String& operator+=(unsigned long n){append(std::to_string(n));return *this;}
  String& operator+=(long n){append(std::to_string(n));return *this;}
};
#include "away_park.h"

static void blocked(const char *why){
  const char *error=nullptr;
  const int before=tx;
  assert(!awayParkBegin(error)&&!strcmp(error,why)&&tx==before);
  const auto json=awayParkStatsJson();
  assert(json.find("\"ready\":false")!=String::npos&&json.find(why)!=String::npos);
}
int main(){
  blocked("disabled");
  assert(awayParkSetEnabled(true));
  now+=5;assert(awayParkSetEnabled(true)&&awayParkEnabledAtMs==1000);
  blocked("no fresh 0x293");
  uint8_t data[8]={};
  awayParkObserveFrame(0,0x293,8,data,now); // invalid checksum
  data[7]=ui293ChecksumPure(data);
  awayParkObserveFrame(2,0x293,8,data,now); // unrelated bus
  blocked("no fresh 0x293");
  awayParkObserveFrame(0,0x293,8,data,now);
  passive=true;blocked("passive");passive=false;
  p4MasterKill=true;blocked("master-off");p4MasterKill=false;
  canTxAdministrativeHold=true;blocked("tx-hold");canTxAdministrativeHold=false;
  gear118Raw=TESLA_GEAR_P;blocked("parked");gear118Raw=4;
  gear118Ms=0;blocked("waiting-gear");gear118Ms=now;
  lastDASStatusMillis=now-801;blocked("waiting-das");lastDASStatusMillis=now;
  now+=501;blocked("no fresh 0x293");
  awayParkObserveFrame(1,0x293,8,data,now);
  const char *error=nullptr;
  assert(awayParkStatsJson().find("\"ready\":true")!=String::npos);
  assert(awayParkBegin(error)&&tx==1);blocked("not-armed");
  lastDASStatusMillis=0;assert(awayParkAbort(error)&&tx==2);
  assert(awayParkSetEnabled(true));now+=120000;blocked("expired");
  awayParkServiceTick();assert(!awayParkEnabled);
  // A zero delay must never leave occupancy replay running in P or on lost gear.
  seatOccHoldEnabled=true;seatOccHoldDelaySec=0;
  auto sample=[&](){awayParkObserveFrame(1,0x30a,8,data,now);awayParkServiceTick();};
  gear118Ms=now;sample();assert(seatOccHoldActive&&tx==3);
  now+=100;gear118Raw=TESLA_GEAR_P;sample();
  assert(!seatOccHoldActive&&!awayPark30aValid&&tx==3);
  assert(awayParkSetEnabled(true));now+=100;sample();
  assert(!awayParkSimActive&&!seatOccHoldActive&&tx==3);
  gear118Raw=4;gateParked=true;now+=100;sample();assert(tx==3);
  gateParked=false;now+=801;sample();assert(tx==3);
  gear118Ms=now;awayParkServiceTick();assert(tx==3);
  assert(AwayParkGate::allowOccupancyReplay(false,UINT32_MAX-200,50));
}
