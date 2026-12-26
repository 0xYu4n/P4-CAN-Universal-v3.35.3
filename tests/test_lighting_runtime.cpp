#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <map>
using portMUX_TYPE=int;using esp_err_t=int;
constexpr int portMUX_INITIALIZER_UNLOCKED=0,pdTRUE=1,ESP_OK=0;
constexpr uint8_t P4_BODY=0,P4_CHASSIS=1,STALK_IDLE=0,TURN_SIGNAL_STALK=1;
#define pdMS_TO_TICKS(x) (x)
int canTxBarrierMutex=1,stateMux=0,nagCtxMux=0,blinkAMux=0;bool held=false,ready=true,passive=false,canTxAdministrativeHold=false,admission=true;
uint32_t now=100;struct{uint32_t epoch=3;}canTxBarrierState;
bool gateAPActive=true,dasAutopilotStateValid=true;uint8_t dasAutopilotState4=3,gear118Raw=4,activeTurn=0,activeTurnSignalVariant=1;
uint32_t lastDASStatusMillis=100,gear118Ms=100;
struct{bool vehicleSpeedValid=true;uint32_t lastVehicleSpeedMs=100;uint16_t vehicleSpeedRaw=1000;}nagCtx;
struct{uint8_t pendingDir=0;}blinkerTxRequestState;
void portENTER_CRITICAL(int*){}void portEXIT_CRITICAL(int*){}
int xSemaphoreTake(int,int){if(held)return 0;held=true;return 1;}void xSemaphoreGive(int){assert(held);held=false;}
uint32_t millis(){return now;}bool canUsbPassive(){return passive;}bool p4CanAllRunning(){return ready;}
uint8_t p4CanBusB(){return 1;}bool twaiNonSummonAdmissionOpen(){return admission;}
void vTaskDelay(int){}
struct CanFrame{uint32_t can_id=0;uint8_t can_dlc=0,bus=0,data[8]={};};
std::vector<CanFrame> sent;bool txSuccess=true;
int p4CanSendFrame(const CanFrame*f){assert(held);sent.push_back(*f);return txSuccess?0:-1;}
std::map<std::string,uint32_t> nvsStore;bool writeOk=true;
struct Preferences{bool begin(const char*,bool){return true;}uint32_t getUInt(const char*k,uint32_t d){auto it=nvsStore.find(k);return it==nvsStore.end()?d:it->second;}size_t putUInt(const char*k,uint32_t v){if(!writeOk)return 0;nvsStore[k]=v;return 4;}void end(){}};
// 桩：lighting_runtime.h 依赖挡位枚举与车身快照。
enum{TESLA_GEAR_INVALID=0,TESLA_GEAR_P=1,TESLA_GEAR_R=2,TESLA_GEAR_N=3,TESLA_GEAR_D=4,TESLA_GEAR_SNA=7};
struct FeifanBodySnapshot{
  bool valid102=false,valid103=false,valid2E1=false,valid25D=false,valid3F5=false,valid129=false;
  uint32_t last102Ms=0,last103Ms=0,last2E1Ms=0,last25DMs=0,last3F5Ms=0,last129Ms=0;
  bool flOpen=false,frOpen=false,rlOpen=false,rrOpen=false;
  bool frunkOpen=false,trunkOpen=false,chargePortOpen=false;
  bool mirrorsFolded=false;
  uint8_t mirrorFoldRaw=0;
  bool lowBeamOn=false,highBeamOn=false,frontFogOn=false,hazardOn=false;
  uint8_t hazardSource=0;
  bool turnLeftOn=false,turnRightOn=false;
  int16_t steeringDeciDeg=0;
};
static FeifanBodySnapshot bodyData;
static FeifanBodySnapshot feifanBodySnapshot(){return bodyData;}
#include "fakes/eap_settings_fake.h"
#include "runtime_gate_pure.h"
uint8_t replayedTurnDir=0;uint32_t replayedTurnCount=0;
#define P4_LIGHTING_REPLAY_TURN(dir, nowMs) (replayedTurnDir=(dir), replayedTurnCount++, true)
#include "lighting/lighting_runtime.h"
struct String:std::string{using std::string::string;String(std::string s):std::string(s){}int toInt()const{return std::atoi(c_str());}};
struct{std::map<std::string,String> args;int status=0;bool hasArg(const char*k){return args.count(k);}String arg(const char*k){return args[k];}void send(int code,const char*,const String&){status=code;}}server;
struct JsonWriterArduino{JsonWriterArduino(String&){}void boolean(const char*,bool){}void u32(const char*,uint32_t){}void string(const char*,const char*){}void finish(){}};
bool httpBoolArg(const char*k,bool &out){auto v=server.arg(k);if(v!="0"&&v!="1")return false;out=v=="1";return true;}
#include "lighting/lighting_web.h"
void fresh(){lastDASStatusMillis=gear118Ms=nagCtx.lastVehicleSpeedMs=now;}
void stalk(uint8_t push,uint8_t turn=0,uint8_t bus=0){uint8_t d[4]={0,0xc7,0xb0,0x31};d[1]|=push<<4;d[2]|=turn;d[0]=leftStalkChecksumPure(d,7);lightingObserve(bus,0x249,4,d,3,now);}
void dark(){uint8_t d[8]={};lightingObserve(0,0x3f5,8,d,3,now);}
void body(){uint8_t d[8]={0xf1,0x09,0x20,0xa1,0x42,0xa9,0x35,0};d[7]=teslaAdditiveChecksumPure(0x3e9,d);lightingObserve(0,0x3e9,8,d,3,now);}
void pedal(bool pressed,bool hard){uint8_t d[8]={};d[2]=pressed?2:0;d[3]=hard?81:0;lightingObserve(1,0x39d,5,d,3,now);}
void reset(){lightingState={};sent.clear();now=100;fresh();gateAPActive=true;lightingPermission=false;lightingBrakeMode=0;txSuccess=ready=true;passive=false;activeTurn=0;canTxBarrierState.epoch=3;}
int main(){
 // Permission alone never forces a beam. Body bus only; push toggles inside AP.
 reset();assert(lightingSettingsSave(true,0));body();stalk(0);lightingService();assert(sent.empty());
 stalk(2,0,1);lightingService();assert(!lightingState.run.running&&sent.empty());
 stalk(2);assert(lightingState.run.running);lightingService();assert(sent.size()==1&&sent.back().can_id==0x3e9);
 assert(sent.back().bus==0&&sent.back().data[0]==0xf1&&(sent.back().data[1]&0x18)==0x10&&(sent.back().data[3]&1)==0);
 assert(sent.back().data[7]==teslaAdditiveChecksumPure(0x3e9,sent.back().data));
 // AP holds a steady decision even when lamp feedback stays dark.
 for(int i=0;i<24;i++){
   now+=25;fresh();stalk(0);body();dark();lightingService();
   assert(lightingState.run.running&&!lightingState.train.left);
   assert(sent.back().can_id==0x3e9&&(sent.back().data[1]&0x18)==0x10);
 }
 for(const auto &f:sent)assert(f.can_id==0x3e9);
 // Second driver PUSH after echo guard stops ALL high-beam writes.
 now=1100;fresh();stalk(0);stalk(2);assert(!lightingState.run.running);auto n=sent.size();lightingService();
 // amen.16 起：停止时补一帧 0x3E9 释放帧（远光请求位清零），之后不再发帧。
 assert(sent.size()==n+1&&sent.back().can_id==0x3e9&&(sent.back().data[1]&0x18)==0);n=sent.size();lightingService();assert(sent.size()==n);
 now+=LIGHTING_AP_BEAM_PUSH_GUARD_MS;fresh();stalk(0);stalk(2);assert(lightingState.run.running);gateAPActive=false;lightingService();assert(!lightingState.run.running);
 // Stale AP and missing timestamps close the gate.
 gateAPActive=true;lastDASStatusMillis=0;assert(!lightingApSnapshot(now));lastDASStatusMillis=100;now=4000;assert(!lightingApSnapshot(now));
 // Dynamic brake: only D, pedal, >8km/h; modifies no hazard/headlight bits.
 reset();assert(lightingSettingsSave(false,1));body();pedal(true,false);lightingService();assert(sent.size()==1);
 assert(sent.back().data[0]==0xf1&&sent.back().data[1]==0x09&&sent.back().data[3]==0xa1&&(sent.back().data[2]&0x40));
 now+=20;pedal(false,false);lightingService();assert((sent.back().data[2]&0x40)==0);
 n=sent.size();now+=20;nagCtx.vehicleSpeedRaw=600;pedal(true,false);lightingService();assert(sent.size()==n);
 now+=20;pedal(false,false);lightingService();nagCtx.vehicleSpeedRaw=601;pedal(true,false);lightingService();assert(sent.size()==n+1);
 // Invalid/stale brake data cannot hold the dynamic request indefinitely.
 now+=301;fresh();lightingService();assert(!lightingState.dynamic.requested&&(sent.back().data[2]&0x40)==0);
 reset();lightingSettingsSave(false,2);body();pedal(true,false);lightingService();assert(sent.empty());pedal(true,true);lightingService();assert(!sent.empty());
 // No output when passive, held, not ready, or after recovery epoch change.
 n=sent.size();passive=true;now+=20;lightingService();assert(sent.size()==n);passive=false;ready=false;lightingService();assert(sent.size()==n);ready=true;
 canTxBarrierState.epoch++;lightingService();assert(sent.size()==n&&!lightingState.body.valid);
 // A failed release must be retried, including after AP exit.
 reset();lightingSettingsSave(true,0);body();stalk(2);lightingService();assert(lightingState.extBody3e9Sent);
 gateAPActive=false;txSuccess=false;now+=20;lightingService();assert(lightingState.extBody3e9Sent);
 txSuccess=true;now+=20;lightingService();assert(!lightingState.extBody3e9Sent);
 // Reject malformed frames and never arm the saved permission on stalkless profiles.
 reset();uint8_t bad[8]={};lightingObserve(0,0x249,3,bad,3,now);lightingObserve(0,0x249,4,bad,3,now);lightingObserve(0,0x3e9,8,bad,3,now);assert(!lightingState.stalk.valid&&!lightingState.body.valid);
 lightingSettingsSave(true,0);activeTurnSignalVariant=2;stalk(2);body();lightingService();assert(!lightingState.run.running&&sent.empty());activeTurnSignalVariant=1;
 // Stalkless: one AP keypress cannot enter the pulse gesture path, even
 // if feedback alternates and a mirrored idle stalk frame also arrives.
 reset();activeTurnSignalVariant=2;lightingSettingsSaveAll(true,0,true,0,false,false);
 lightingStalklessGesture=true;lightingDoubleFlashCount=3;body();
 auto beamKey=[](bool pressed){
   uint8_t d[8]={1,0,0,0,0,static_cast<uint8_t>(pressed?0x80:0),0,0};
   lightingObserve(P4_BODY,0x3c2,8,d,3,now);
 };
 beamKey(false);now+=10;beamKey(true);
 for(int i=0;i<24;i++){
   now+=25;fresh();stalk(0);body();beamKey(i==0);
   uint8_t lamp[8]={};lamp[4]=(i%2)?0x20:0;
   lightingObserve(P4_BODY,0x3f5,8,lamp,3,now);lightingService();
   assert(lightingState.run.running&&!lightingState.hs2.armed&&!lightingState.ext.doubleBurstEdgesLeft);
 }
 assert(!sent.empty());
 for(const auto &f:sent)assert(f.can_id==0x3e9&&(f.data[1]&0x18)==0x10);
 // Disarming strobe via 0x3C2 press must not flip s.run.running.
 lightingSetStrobeActive(true);lightingState.hs2.armedAtMs=now;
 now+=700;fresh();
 {uint8_t c2r[8]={0x01,0,0,0,0,0,0,0};lightingObserve(0,0x3c2,8,c2r,3,now);}
 {uint8_t c2p[8]={0x01,0,0,0,0,0x80,0,0};lightingObserve(0,0x3c2,8,c2p,3,now);}
 assert(!lightingState.hs2.armed&&lightingState.run.running);
 now+=1000;fresh();beamKey(false);beamKey(true);lightingService();
 assert(!lightingState.run.running&&!lightingState.hs2.armed);
 lightingStalklessGesture=false;lightingDoubleFlashCount=0;
 activeTurnSignalVariant=1;
 // AP pilot modes wait for valid AP, release on exit and never override
 // a stock request. Both mode codes are persisted across power cycles.
 auto fog=[](bool stock){
   uint8_t d[8]={0x81,0,static_cast<uint8_t>(stock?0x80:0),1,2,3,4,5};
   lightingObserve(P4_BODY,0x273,8,d,3,now);
 };
 for(uint8_t mode:{2,3}){
   reset();gateAPActive=false;lightingSettingsSaveAll(false,0,false,mode,false,false);
   fog(false);lightingService();assert(sent.empty());
   gateAPActive=true;dasAutopilotStateValid=false;lightingService();assert(sent.empty());
   dasAutopilotStateValid=true;lightingService();
   assert(sent.size()==1&&sent.back().can_id==0x273&&(sent.back().data[2]&0x80));
   now+=10;gateAPActive=false;txSuccess=false;lightingService();assert(lightingState.rearFogAsserted);
   now+=10;txSuccess=true;lightingService();
   assert(!lightingState.rearFogAsserted&&!(sent.back().data[2]&0x80));
   n=sent.size();now+=20;lightingService();assert(sent.size()==n);
   now=1100;fresh();gateAPActive=true;fog(false);lightingService();assert(lightingState.rearFogAsserted);
   now+=LIGHTING_AP_GATE_FRESH_MS+1;fog(false);lightingService();
   assert(!lightingState.rearFogAsserted&&!(sent.back().data[2]&0x80));
   now+=200;fresh();fog(true);n=sent.size();lightingService();assert(sent.size()==n);
   gateAPActive=false;lightingService();assert(sent.size()==n);
   now=6100;fresh();gateAPActive=true;fog(false);lightingService();assert(lightingState.rearFogAsserted);
   server.args={{"pilotMode","0"}};httpLightingUpdate();lightingService();
   assert(server.status==200&&!lightingState.rearFogAsserted&&!(sent.back().data[2]&0x80));
 }
 reset();gateAPActive=false;gear118Raw=TESLA_GEAR_R;
 lightingSettingsSaveAll(false,0,false,3,true,false);fog(false);lightingService();
 assert(lightingState.rearFogAsserted);gear118Raw=TESLA_GEAR_D;now+=260;lightingService();
 assert(!lightingState.rearFogAsserted);
 // Stalk strobe gesture: "two pulls, pause, two pulls" must NOT arm; only three
 // consecutive quick pulls arm, and the pull right after arming is swallowed.
 reset();gateAPActive=false;lightingSettingsSaveAll(false,0,true,0,false,false);body();stalk(0);
 now+=200;fresh();stalk(0);stalk(1);
 now+=200;fresh();stalk(0);stalk(1);
 now+=600;fresh();stalk(0);stalk(1);
 now+=200;fresh();stalk(0);stalk(1);
 assert(!lightingState.hs2.armed);
 lightingHsTriplePullResetPure(lightingState.hsGesture);
 now+=200;fresh();stalk(0);stalk(1);
 now+=200;fresh();stalk(0);stalk(1);
 now+=200;fresh();stalk(0);stalk(1);
 assert(lightingState.hs2.armed);
 now+=200;fresh();stalk(0);stalk(1);
 assert(lightingState.hs2.armed);
 lightingHs2DisarmPure(lightingState.hs2);lightingHsTriplePullResetPure(lightingState.hsGesture);lightingState.strobeReleaseNeeded=false;
 // Owner-configurable gap: at 800 ms the 2+2 pattern arms again; API validates range.
 assert(lightingHsStepSave(800));
 now+=200;fresh();stalk(0);stalk(1);
 now+=200;fresh();stalk(0);stalk(1);
 now+=600;fresh();stalk(0);stalk(1);
 assert(lightingState.hs2.armed);
 lightingHs2DisarmPure(lightingState.hs2);lightingHsTriplePullResetPure(lightingState.hsGesture);lightingState.strobeReleaseNeeded=false;
 server.args={{"hsStepMs","90"}};httpLightingUpdate();assert(server.status==400);
 server.args={{"hsStepMs","junk"}};httpLightingUpdate();assert(server.status==400);
 server.args={{"hsStepMs","600"}};httpLightingUpdate();assert(server.status==200&&lightingHsStepMs==600);
 assert(lightingHsStepSave(400));
 // ── PR #47 回归（amen.17）───────────────────────────────────────────
 // 10 Hz SCCM 自由计数器 + 70 ms 爆闪：车端待机帧的计数器会落在我们最近发出
 // 的几帧上，旧实现按字节全等把它们当回环丢掉 → 模板过期、爆闪断流、
 // prevPull 卡在 PULL。新实现按计数器分类，车端帧一帧都不能丢。
 {
  reset();gateAPActive=false;activeTurnSignalVariant=1;lightingSettingsSaveAll(false,0,true,0,false,false);body();
  uint8_t carCnt=3;
  auto sccm=[&](uint8_t dir){
   uint8_t d[4]={0,0xb0,0,0x31};
   d[1]=(uint8_t)((dir<<4)|carCnt);
   d[0]=leftStalkChecksumPure(d,carCnt);
   lightingObserve(0,0x249,4,d,3,now);
   carCnt=(uint8_t)((carCnt+1u)&15u);
  };
  // 三连拉 arm（每次拉之间有回位帧，计数器连续）。
  for(int i=0;i<3;i++){sccm(0);now+=100;fresh();sccm(1);now+=100;fresh();}
  assert(lightingState.hs2.armed);
  const uint32_t acceptedBefore=lightingState.stalkAccepted;
  const uint32_t droppedBefore=lightingState.stalkEchoDropped;
  const size_t sentBefore=sent.size();
  // 3 秒车端 10 Hz 待机流；爆闪应保持 armed 并持续翻转，不自行停。
  for(int step=0;step<300;step++){
   now+=10;fresh();
   if(step%10==9)sccm(0);
   lightingService();
  }
  int strobeFrames=0;
  for(size_t i=sentBefore;i<sent.size();i++)
   if(sent[i].can_id==0x249u&&sent[i].bus==0u)strobeFrames++;
  assert(lightingState.hs2.armed);
  assert(strobeFrames>=20);
  assert(lightingState.stalkEchoDropped==droppedBefore);
  assert(lightingState.stalkAccepted-acceptedBefore>=28);
  assert(lightingState.stalkSccmCounterValid&&lightingState.stalkSccmCounter==((carCnt+15)&15));
  // 单拉停火，随后立刻三连拉重新 arm（旧实现在这里会漏掉上升沿）。
  sccm(1);now+=100;fresh();lightingService();
  assert(!lightingState.hs2.armed);
  now+=100;fresh();lightingService();
  sccm(0);now+=100;fresh();sccm(1);now+=100;fresh();
  sccm(0);now+=100;fresh();sccm(1);now+=100;fresh();
  sccm(0);now+=100;fresh();sccm(1);
  assert(lightingState.hs2.armed);
  lightingHs2DisarmPure(lightingState.hs2);
 }
 // Persistent settings, failed saves and strict API validation.
 assert(lightingSettingsSave(true,2));lightingPermission=false;lightingBrakeMode=0;lightingSettingsLoad();assert(lightingPermission&&lightingBrakeMode==2);
 writeOk=false;assert(!lightingSettingsSave(false,0)&&lightingPermission&&lightingBrakeMode==2);writeOk=true;
 server.args={{"dynamicBrakeMode","junk"}};httpLightingUpdate();assert(server.status==400);
 server.args={{"apForcedHighBeam","0"}};httpLightingUpdate();assert(server.status==200&&!lightingPermission);
 activeTurnSignalVariant=2;server.args={{"apForcedHighBeam","1"}};httpLightingUpdate();assert(server.status==200&&lightingPermission);
 httpLightingStats();assert(server.status==200);
 // c18 migration, strict API parsing and readback after a reboot.
 reset();gateAPActive=false;gear118Raw=TESLA_GEAR_D;activeTurnSignalVariant=1;
 lightingSettingsSaveAll(false,0,false,0,false,false);
 nvsStore["lighting_ext"]=0x80000700u;lightingSettingsLoad();
 assert(lightingHornPulse&&lightingReverseHazard&&!lightingDoorHazard&&!lightingTurnHazardMode);
 for(const char* bad:{"-1","3","1x",""}){
   server.args={{"turnHazardMode",bad}};httpLightingUpdate();assert(server.status==400);
 }
 server.args={{"doorHazard","yes"}};httpLightingUpdate();assert(server.status==400);
 server.args={{"doorHazard","1"},{"turnHazardMode","1"}};writeOk=false;httpLightingUpdate();
 assert(server.status==503&&!lightingDoorHazard&&!lightingTurnHazardMode);
 writeOk=true;httpLightingUpdate();assert(server.status==200);
 lightingDoorHazard=false;lightingTurnHazardMode=0;lightingSettingsLoad();
 assert(lightingDoorHazard&&lightingTurnHazardMode==1&&lightingHornPulse&&lightingReverseHazard);
 auto tick=[](uint32_t delta){
   now+=delta;fresh();bodyData.last102Ms=bodyData.last103Ms=bodyData.last3F5Ms=now;
   body();lightingService();return lightingState.autoHazardActive;
 };
 bodyData.valid102=bodyData.valid103=bodyData.valid3F5=true;
 bodyData.trunkOpen=bodyData.frunkOpen=bodyData.chargePortOpen=true;
 assert(!tick(100));
 bodyData.flOpen=true;assert(tick(100)&&!sent.empty());
 assert((sent.back().data[0]&LIGHTING_3E9_HAZARD_CLEAR_MASK)==LIGHTING_3E9_HAZARD_ON_SET);
 bodyData.rrOpen=true;bodyData.flOpen=false;assert(tick(100));
 stalk(0,2);assert(!tick(100));assert((sent.back().data[0]&LIGHTING_3E9_HAZARD_CLEAR_MASK)==0);
 assert(!tick(2000)); // mode 1 keeps this door event cancelled
 gear118Raw=TESLA_GEAR_R;assert(tick(50)); // independent new reverse event
 gear118Raw=TESLA_GEAR_D;assert(!tick(300));
 bodyData.rrOpen=false;assert(!tick(50));bodyData.rlOpen=true;assert(tick(50));
 now+=1001;fresh();body();lightingService();assert(!lightingState.autoHazardActive);
 server.args={{"turnHazardMode","2"}};httpLightingUpdate();assert(server.status==200);
 bodyData.rlOpen=false;bodyData.frOpen=true;assert(tick(100));
 activeTurnSignalVariant=2;
 uint8_t key[8]={1,0,0,0x80,0,0,0,0};
 lightingObserve(P4_BODY,0x3c2,8,key,3,now);assert(!tick(50));
 assert(!tick(350));assert(!tick(400)); // dark blink interval
 bodyData.turnRightOn=true;assert(!tick(100));bodyData.turnRightOn=false;
 assert(!tick(100));assert(!tick(400));bodyData.valid3F5=false;assert(!tick(1400));
 bodyData.valid3F5=true;assert(!tick(50));assert(!tick(400));assert(!tick(400));
 assert(!tick(399));assert(tick(1));
 activeTurn=1;assert(!tick(100));bodyData.frOpen=false;assert(!tick(100));
 activeTurn=0;assert(!tick(1500)); // no restore after all doors close
 gear118Raw=TESLA_GEAR_R;assert(tick(100));activeTurn=1;assert(!tick(100));
 gear118Raw=TESLA_GEAR_D;assert(!tick(350));activeTurn=0;assert(!tick(1500));
 nagCtx.vehicleSpeedRaw=1000;lightingHardBrakeHazard=true;activeTurn=1;pedal(true,true);assert(tick(100));
 // Preserve a nonzero stock request when sending the module's release.
 reset();lightingHardBrakeHazard=false;bodyData.frOpen=true;assert(tick(100));
 uint8_t stock[8]={0xf9,0x09,0x20,0xa1,0x42,0xa9,0x35,0};
 stock[7]=teslaAdditiveChecksumPure(0x3e9,stock);now+=100;
 lightingObserve(P4_BODY,0x3e9,8,stock,3,now);activeTurn=1;lightingService();
 assert(!lightingState.autoHazardActive&&sent.back().data[0]==0xf9);
 LightingHazardPriority h;
 assert(lightingHazardStepPure(h,1,0,true,false,0)==1);
 assert(!lightingHazardStepPure(h,1,2,true,false,0xfffffe00u));
 for(unsigned i=0;i<1200;i+=400)assert(!lightingHazardStepPure(h,1,2,false,true,0xffffff00u+i));
 assert(lightingHazardStepPure(h,1,2,false,true,0xffffff00u+1200)==1);

 // 双闪中按下方向盘左转按键（被 VCFRONT 吞掉）→ 连续发送 0x3E9 释放帧并在双闪熄灭后自动补发左转向灯
 reset();replayedTurnDir=0;replayedTurnCount=0;
 lightingDoorHazard=true;lightingTurnHazardMode=2;activeTurnSignalVariant=2;
 bodyData.frOpen=true;bodyData.hazardOn=true;bodyData.valid3F5=true;
 assert(tick(100));
 uint8_t leftKey[8]={1,0,0,0x80,0,0,0,0};
 lightingObserve(P4_BODY,0x3c2,8,leftKey,3,now);
 assert(!tick(20)); // 立即停发双闪并开始 0x3E9=0 释放窗口
 assert((sent.back().data[0]&LIGHTING_3E9_HAZARD_CLEAR_MASK)==0u);
 const size_t relStart=sent.size();
 assert(!tick(40)); // 释放窗口内继续发 0x3E9=0
 assert(sent.size()>relStart&&(sent.back().data[0]&LIGHTING_3E9_HAZARD_CLEAR_MASK)==0u);
 bodyData.hazardOn=false; // 车端确认双闪已灭，但转向灯未亮（被双闪吞掉了）
 assert(!tick(150)); // 满 180ms 后自动补发左转向灯，且模式 2 不会误恢复双闪
 assert(replayedTurnCount==1u&&replayedTurnDir==1u);

 // 原车手动双闪（0x3F5 hazardSource==1）中按下右转按键：
 // 1) 跟帧单发唯一 1 帧 0x3C2 MUX0 Byte0 Bit3 (0x08) 关手动双闪（绝不反复开关）
 // 2) 若 260ms 后仍未灭则自动重试 1 次；熄灭后自动补发右转向灯 (dir=2)
 // 3) 模式 2 下转向灯熄灭 1200ms 后再跟帧单发 1 帧 0x3C2 0x08 恢复手动双闪
 reset();replayedTurnDir=0;replayedTurnCount=0;
 lightingDoorHazard=false;lightingReverseHazard=false;lightingTurnHazardMode=2;activeTurnSignalVariant=2;
 bodyData.hazardOn=true;bodyData.hazardSource=1;bodyData.valid3F5=true;
 uint8_t mux0[8]={0x00,0,0,0,0,0,0,0};
 lightingObserve(P4_BODY,0x3c2,8,mux0,3,now);
 uint8_t rightKey[8]={1,0,0,0,0,0x20,0,0};
 lightingObserve(P4_BODY,0x3c2,8,rightKey,3,now);
 const size_t beforeToggle=sent.size();
 assert(!tick(10)); // 紧跟原车 0x3C2 发出唯一 1 帧 0x08
 assert(sent.size()==beforeToggle+1u&&sent.back().can_id==0x3c2&&(sent.back().data[0]&LIGHTING_3C2_HAZARD_BTN_MASK)==LIGHTING_3C2_HAZARD_BTN_MASK);
 // 20ms/40ms 后绝不再连发第二帧（防止被原车 0x00 切成两次按键！）
 assert(!tick(20));assert(sent.size()==beforeToggle+1u);
 lightingObserve(P4_BODY,0x3c2,8,mux0,3,now);
 assert(!tick(40));assert(sent.size()==beforeToggle+1u);
 // 若 260ms 后双闪仍亮着，自动跟帧重试唯一 1 次
 assert(!tick(210));
 lightingObserve(P4_BODY,0x3c2,8,mux0,3,now);
 assert(!tick(10));
 assert(sent.size()==beforeToggle+2u&&sent.back().can_id==0x3c2&&(sent.back().data[0]&LIGHTING_3C2_HAZARD_BTN_MASK)==LIGHTING_3C2_HAZARD_BTN_MASK);
 bodyData.hazardOn=false;bodyData.hazardSource=0; // 原车手动双闪已关
 assert(!tick(40)); // 自动补发右转向灯
 assert(replayedTurnCount==1u&&replayedTurnDir==2u&&lightingState.turnReplayCount==1u);
 // 转向灯闪完熄灭，连续空闲 1200ms 后自动跟帧单发 1 帧 0x3C2 0x08 恢复原车手动双闪
 bodyData.turnRightOn=true;assert(!tick(400));
 bodyData.turnRightOn=false;
 for(int i=0;i<4;i++){assert(!tick(400));}
 // 满 1200ms 空闲后等待下一帧原车 0x3C2 MUX0，然后紧跟单发唯一 1 帧 0x08 恢复手动双闪
 lightingObserve(P4_BODY,0x3c2,8,mux0,3,now);
 assert(!tick(10));
 assert(sent.size()==beforeToggle+3u&&sent.back().can_id==0x3c2&&(sent.back().data[0]&LIGHTING_3C2_HAZARD_BTN_MASK)==LIGHTING_3C2_HAZARD_BTN_MASK);
}
