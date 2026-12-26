#pragma once
#include "lighting_reference_pure.h"
#include "hazard_priority_pure.h"
#include "../auto_blinker_pure.h"
#include "../tesla_can_fields_pure.h"

#ifndef P4_TLSSC_NR_PRIORITY_YIELD
#define P4_TLSSC_NR_PRIORITY_YIELD(nowMs) (false)
#endif
#ifndef P4_LIGHTING_BODY_TX_SUPPORTED
#define P4_LIGHTING_BODY_TX_SUPPORTED() (true)
#endif
#ifndef P4_LIGHTING_REPLAY_TURN
#define P4_LIGHTING_REPLAY_TURN(dir, nowMs) (false)
#endif

// Lighting & Rear Fog Pilot features on BODY (and CHASSIS brake/status RX).
struct LightingTemplate {
  bool valid=false, sent=false;
  uint32_t ms=0, sentMs=0;
  uint8_t data[8]={}, last[8]={}, counter=0, dlc=8;
};
struct LightingRuntime {
  uint32_t epoch=0;
  LightingTemplate stalk, body, vcCtrl, vcleftMux1, vcleftMux0;
  bool vcCtrlBodySeen=false;
  LightingAp1RunPure run={};
  LightingAp1PushPure train={};
  LightingDynHighPure dynamic={};
  LightingHs2Pure hs2={};
  LightingHsTriplePullPure hsGesture={};
  LightingHornFlashPure horn={};
  LightingHornPulsePure hornPulse={};
  LightingMapLightEapPure mapEap={};   // 左侧顶灯：本次临时 EAP（同时承载双闪确认）
  LightingMapLightEapPure mapEapR={};  // 右侧顶灯：每次上电自动 EAP
  LightingBrakeSignalPure brake[2]={};
  bool brakeSeen[2]={}; uint32_t brakeMs[2]={};
  uint8_t prevPush=0, prevPull=0, beam5=0, beamD4=0, beam6=3;
  uint32_t carPushMs=0, beam5Ms=0, beam6Ms=0;
  bool dynSent=false, horn3e9Sent=false, autoHazardSent=false, autoHazardActive=false;
  uint32_t revHazardHoldUntilMs=0, hardBrakeHazardUntilMs=0;
  uint32_t hazardReleaseStartMs=0, hazardReleaseUntilMs=0;
  LightingHazardPriority hazardPriority={};
  uint32_t turnInputMs=0;
  uint8_t turnInputDir=0; // 0=none, 1=left, 2=right
  uint8_t pendingTurnReplayDir=0;
  uint32_t pendingTurnReplayAtMs=0, pendingTurnReplayExpireMs=0;
  // 原车手动双闪（0x3F5 hazardSource==1）：通过 0x3C2 MUX0 Byte0 Bit3 (0x08) 跟帧单发模拟按车顶双闪按钮
  uint8_t hazardBtnShotsLeft=0, hazardBtnRetriesLeft=0;
  bool hazardBtnFollowPending=false;
  uint32_t hazardBtnRetryAtMs=0, lastHazardBtnToggleMs=0;
  bool manualHazardWaitingRestore=false, manualHazardClearing=false;
  uint32_t manualHazardClearSinceMs=0, manualHazardLastIdleMs=0;
  uint32_t hazardBtnToggleCount=0, turnReplayCount=0;
  bool strobeReleaseNeeded=false, lastStrobePullSent=false;
  bool lastHornPullSent=false;
  uint8_t rearFogBurstEdges=0;
  bool rearFogBurstLevel=false, rearFogAsserted=false, rearFogContinuousActive=false;
  bool rearFogLampOn=false;
  uint32_t rearFogLampMs=0, lastRearFogEdgeMs=0, lastRearFogAttempt=0;
  uint32_t rearFogRevHoldUntilMs=0, rearFogLastUiZeroMs=0;
  bool rearFogWeAsserted=false, rearFogLevelHold=false, rearFogUiZeroPending=false;
  uint8_t rearFogTurnOffTries=0;
  // Follow-frame single-shot: set when a fresh, non-echo stock 0x273 arrives from
  // BODY. The main tick consumes it once and mirrors the frame with one bit
  // changed, instead of re-sending a stale template on a free-running timer.
  bool rearFogFollowPending=false;
  uint32_t rearFogFollowMs=0;
  LightingExtGesturePure ext={};
  bool beamButtonDown=false;  // independent of the optional gesture recognizer
  bool apGestureGuard=false;
  LightingCorneringPure cornering={};
  bool extBody3e9Sent=false, extStalk249Sent=false, vcleft3c2Sent=false, lastExtPullSent=false, lastBodyStrobePullSent=false, lastVcleftPullSent=false;
  bool vcleftMux0Sent=false, lastVcleftMux0Level=false, vcleftMux0EchoPending=false;
  bool corneringFollowPending=false, corneringAsserted=false;
  bool frontFogStrobeAsserted=false, frontFogStrobeSent=false;
  uint32_t lastBodyAttempt=0, lastStalkAttempt=0, lastVcleftAttempt=0, lastVcleftMux0Attempt=0, strobeConflicts=0;
  bool hornFollowPending=false;    // 脉冲「停」相位：车端刚发了一帧带喇叭位的 MUX0，需立刻补发清零帧
  uint32_t hornPulseTestUntilMs=0; // 网页「测试脉冲」：跳过长按识别直接脉冲 2 秒
  uint8_t stalkEchoRing[6][4]={};
  uint32_t stalkEchoMs[6]={};
  uint8_t stalkEchoHead=0;
  // ── SCCM 计数器分类 / 回环判定（amen.17，借自 t2can PR #47）──────────
  uint8_t stalkSccmCounter=0;        // 最近一次确认来自车端的 0x249 计数器
  bool stalkSccmCounterValid=false;
  bool lastStalkSentIdle=false;      // 我方最后一帧 0x249 是否不带指令
  uint32_t stalkAccepted=0;          // 通过过滤的 0x249 帧数（车端 + 无害待机帧）
  uint32_t stalkEchoDropped=0;       // 被判为回环丢弃的 0x249 帧数
  uint32_t stalkStaleSkips=0;        // 爆闪因模板过期暂停发送的 tick 数
};
static portMUX_TYPE lightingSettingsMux=portMUX_INITIALIZER_UNLOCKED;
static LightingRuntime lightingState;
static bool lightingPermission=false;
static uint8_t lightingBrakeMode=0;
static bool lightingStrobeGesture=false;
static uint16_t lightingHsStepMs=(uint16_t)LIGHTING_HS_STEP_DEFAULT_MS; // 相邻拉/按最大间隔，网页可设
static uint8_t lightingPilotMode=0; // 0=off, 1=20x burst/gesture, 2=1Hz pilot pulse, 3=steady pilot
static bool lightingReverseRearFog=false;
static bool lightingHornFlash=false;
static bool lightingStalklessGesture=false;
static uint8_t lightingDoubleFlashCount=0; // 0=off, 2/3/5/7
static bool lightingLowBeamFollowStrobe=false;
static bool lightingFrontFogFollowStrobe=false;
static bool lightingCorneringFog=false;
static bool lightingFrontFogManual=false;
static bool lightingHornPulse=false; // 默认关闭，开启后按满 1 秒开始脉冲
// 脉冲喇叭实车诊断：独立于 lightingState，不随 CAN epoch 重置，开机后累计。
static LightingHornDiagPure lightingHornDiag={};
static bool lightingReverseHazard=false;
static bool lightingHardBrakeHazard=false;
static bool lightingDoorHazard=false;
static uint8_t lightingTurnHazardMode=0;
static uint32_t lightingTxOk=0,lightingTxFail=0;

static bool lightingApSnapshot(uint32_t now) {
  portENTER_CRITICAL(&stateMux);
  const bool ap=gateAPActive, valid=dasAutopilotStateValid;
  const uint8_t state=dasAutopilotState4;
  const uint32_t ms=lastDASStatusMillis;
  portEXIT_CRITICAL(&stateMux);
  // No reference harness exception: missing DAS data always closes the gate.
  return valid && ms!=0u && lightingApGateActivePure(ap,valid,state,ms,now);
}
static void lightingSettingsLoad(){
  Preferences p;uint32_t raw=0, ext=0, hsStep=LIGHTING_HS_STEP_DEFAULT_MS;
  if(p.begin("features",true)){raw=p.getUInt("lighting",0);ext=p.getUInt("lighting_ext",0);hsStep=p.getUInt("hsStepMs",LIGHTING_HS_STEP_DEFAULT_MS);p.end();}
  lightingHsStepMs=(uint16_t)lightingHsStepSanitizePure(hsStep);
  if((raw&~0x3FFu)==0u&&(raw&0x100u)&&((raw>>1)&3u)<=2u){
    lightingPermission=(raw&1u)!=0;
    lightingBrakeMode=(raw>>1)&3u;
    lightingStrobeGesture=(raw&0x08u)!=0;
    const uint8_t pm=(uint8_t)(((raw>>4)&3u)|((raw&0x200u)?4u:0u));
    lightingPilotMode=(pm<=4u)?pm:0u;
    lightingReverseRearFog=(raw&0x40u)!=0;
    lightingHornFlash=(raw&0x80u)!=0;
  }
  if((ext&0x80000000u)!=0u){
    lightingStalklessGesture=(ext&0x01u)!=0u;
    lightingDoubleFlashCount=lightingDoubleFlashSanitizePure((uint8_t)((ext>>1)&0x07u));
    lightingLowBeamFollowStrobe=(ext&0x10u)!=0u;
    lightingCorneringFog=(ext&0x20u)!=0u;
    lightingFrontFogFollowStrobe=(ext&0x40u)!=0u;
    lightingFrontFogManual=(ext&0x80u)!=0u;
    lightingHornPulse=((ext&0x200u)!=0u)&&((ext&0x100u)!=0u);
    lightingReverseHazard=(ext&0x400u)!=0u;
    lightingHardBrakeHazard=(ext&0x800u)!=0u;
    lightingDoorHazard=(ext&0x1000u)!=0u;
    const uint8_t turnMode=(ext>>13)&3u;
    lightingTurnHazardMode=turnMode<=2u?turnMode:0u;
  }
}
static bool lightingExtSettingsSave(bool stalklessGesture,uint8_t doubleFlashCount,bool lowBeamFollow,bool corneringFog,bool frontFogFollow,bool frontFogManual,bool hornPulse,bool reverseHazard,bool hardBrakeHazard,bool doorHazard,uint8_t turnHazardMode){
  if(turnHazardMode>2u)return false;
  doubleFlashCount=lightingDoubleFlashSanitizePure(doubleFlashCount);
  if(!canTxBarrierMutex||xSemaphoreTake(canTxBarrierMutex,pdMS_TO_TICKS(100))!=pdTRUE)return false;
  Preferences p;bool saved=false;
  const uint32_t value=0x80000000u|(stalklessGesture?0x01u:0u)|(uint32_t(doubleFlashCount)<<1)|(lowBeamFollow?0x10u:0u)|(corneringFog?0x20u:0u)|(frontFogFollow?0x40u:0u)|(frontFogManual?0x80u:0u)|(hornPulse?0x100u:0u)|0x200u|(reverseHazard?0x400u:0u)|(hardBrakeHazard?0x800u:0u)|
      (doorHazard?0x1000u:0u)|(uint32_t(turnHazardMode)<<13);
  if(p.begin("features",false)){
    saved=p.putUInt("lighting_ext",value)==sizeof(uint32_t)&&p.getUInt("lighting_ext",0)==value;
    p.end();
  }
  if(saved){
    portENTER_CRITICAL(&lightingSettingsMux);
    if(!stalklessGesture&&doubleFlashCount==0u){
      const bool release=lightingState.extStalk249Sent||lightingState.ext.releaseNeeded;
      lightingExtGestureResetPure(lightingState.ext);
      lightingState.ext.releaseNeeded=release;
    }
    if(!corneringFog&&lightingCorneringFog&&!frontFogManual){lightingCorneringResetPure(lightingState.cornering);}
    if(!hornPulse&&lightingHornPulse){
      lightingState.hornPulseTestUntilMs=0u;
      if(lightingState.hornPulse.active||lightingState.vcleftMux0Sent)lightingState.hornPulse.releaseNeeded=true;
      lightingState.hornPulse.active=false;lightingState.hornPulse.level=false;lightingState.hornPulse.pressStartMs=0u;
    }
    lightingStalklessGesture=stalklessGesture;
    lightingDoubleFlashCount=doubleFlashCount;
    lightingLowBeamFollowStrobe=lowBeamFollow;
    lightingCorneringFog=corneringFog;
    lightingFrontFogFollowStrobe=frontFogFollow;
    lightingFrontFogManual=frontFogManual;
    lightingHornPulse=hornPulse;
    lightingReverseHazard=reverseHazard;
    lightingHardBrakeHazard=hardBrakeHazard;
    lightingDoorHazard=doorHazard;
    if(lightingTurnHazardMode!=turnHazardMode)lightingState.hazardPriority={};
    lightingTurnHazardMode=turnHazardMode;
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
  xSemaphoreGive(canTxBarrierMutex);return saved;
}
static bool lightingHsStepSave(uint32_t ms){
  ms=lightingHsStepSanitizePure(ms);
  if(!canTxBarrierMutex||xSemaphoreTake(canTxBarrierMutex,pdMS_TO_TICKS(100))!=pdTRUE)return false;
  Preferences p;bool saved=false;
  if(p.begin("features",false)){
    saved=p.putUInt("hsStepMs",ms)==sizeof(uint32_t)&&p.getUInt("hsStepMs",0)==ms;
    p.end();
  }
  if(saved){
    portENTER_CRITICAL(&lightingSettingsMux);
    if(ms!=lightingHsStepMs)lightingHsTriplePullResetPure(lightingState.hsGesture);
    lightingHsStepMs=(uint16_t)ms;
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
  xSemaphoreGive(canTxBarrierMutex);return saved;
}
static bool lightingSettingsSaveAll(bool permission,uint8_t brakeMode,bool strobeGesture,uint8_t pilotMode,bool reverseRearFog,bool hornFlash){
  if(brakeMode>2u||pilotMode>4u||!canTxBarrierMutex||xSemaphoreTake(canTxBarrierMutex,pdMS_TO_TICKS(100))!=pdTRUE)return false;
  Preferences p;bool saved=false;
  if(p.begin("features",false)){
    const uint32_t value=0x100u|(permission?1u:0u)|(uint32_t(brakeMode)<<1)|(strobeGesture?0x08u:0u)|(uint32_t(pilotMode&3u)<<4)|((pilotMode&4u)?0x200u:0u)|(reverseRearFog?0x40u:0u)|(hornFlash?0x80u:0u);
    saved=p.putUInt("lighting",value)==sizeof(uint32_t)&&p.getUInt("lighting",0)==value;
    p.end();
  }
  if(saved){
    portENTER_CRITICAL(&lightingSettingsMux);
    if(permission!=lightingPermission||!permission){lightingState.run={};lightingState.train={};}
    if(brakeMode!=lightingBrakeMode)lightingDynHighResetPure(lightingState.dynamic);
    if(!strobeGesture&&lightingStrobeGesture)lightingHsTriplePullResetPure(lightingState.hsGesture);
    if(pilotMode!=lightingPilotMode){
      if(pilotMode!=1u){lightingState.rearFogBurstEdges=0;lightingState.rearFogBurstLevel=false;}
      if(pilotMode!=4u){lightingState.rearFogContinuousActive=false;}
    }
    if(!hornFlash&&lightingHornFlash){
      if(lightingState.horn.active&&lightingState.horn.pull)lightingState.horn.releaseNeeded=true;
      lightingState.horn.active=false;lightingState.horn.pull=false;lightingState.horn.burstEdgesLeft=0u;
    }
    lightingPermission=permission;
    lightingBrakeMode=brakeMode;
    lightingStrobeGesture=strobeGesture;
    lightingPilotMode=pilotMode;
    lightingReverseRearFog=reverseRearFog;
    lightingHornFlash=hornFlash;
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
  xSemaphoreGive(canTxBarrierMutex);return saved;
}
static bool lightingSettingsSaveFull(bool permission,uint8_t brakeMode,bool strobeGesture,uint8_t pilotMode,bool reverseRearFog){
  portENTER_CRITICAL(&lightingSettingsMux);
  const bool hornFlash=lightingHornFlash;
  portEXIT_CRITICAL(&lightingSettingsMux);
  return lightingSettingsSaveAll(permission,brakeMode,strobeGesture,pilotMode,reverseRearFog,hornFlash);
}
static bool lightingSettingsSaveEx(bool permission,uint8_t brakeMode,bool strobeGesture,uint8_t pilotMode){
  portENTER_CRITICAL(&lightingSettingsMux);
  const bool revFog=lightingReverseRearFog;
  portEXIT_CRITICAL(&lightingSettingsMux);
  return lightingSettingsSaveFull(permission,brakeMode,strobeGesture,pilotMode,revFog);
}
static bool lightingSettingsSave(bool permission,uint8_t brakeMode){
  portENTER_CRITICAL(&lightingSettingsMux);
  const bool strobeGesture=lightingStrobeGesture;
  const uint8_t pilotMode=lightingPilotMode;
  portEXIT_CRITICAL(&lightingSettingsMux);
  return lightingSettingsSaveEx(permission,brakeMode,strobeGesture,pilotMode);
}
static bool lightingSetStrobeActive(bool active){
  if(!P4_LIGHTING_BODY_TX_SUPPORTED())return false;
  const uint32_t now=millis();
  portENTER_CRITICAL(&lightingSettingsMux);
  if(active){
    lightingHs2ArmPure(lightingState.hs2,now);
    lightingState.strobeReleaseNeeded=false;
  }else{
    if(lightingState.hs2.armed&&lightingState.hs2.pull)lightingState.strobeReleaseNeeded=true;
    lightingHs2DisarmPure(lightingState.hs2);
  }
  portEXIT_CRITICAL(&lightingSettingsMux);
  return true;
}
static bool lightingTriggerRearFogBurst(){
  if(!P4_LIGHTING_BODY_TX_SUPPORTED())return false;
  portENTER_CRITICAL(&lightingSettingsMux);
  if(lightingPilotMode==4u){
    lightingState.rearFogContinuousActive=!lightingState.rearFogContinuousActive;
    lightingState.rearFogBurstLevel=false;
    lightingState.lastRearFogEdgeMs=0u;
  }else{
    lightingState.rearFogBurstEdges=LIGHTING_REAR_FOG_FLASHES*2u;
    lightingState.rearFogBurstLevel=false;
    lightingState.lastRearFogEdgeMs=0u;
  }
  portEXIT_CRITICAL(&lightingSettingsMux);
  return true;
}
// 网页「测试脉冲」：跳过长按识别，直接按 100ms 响 / 120ms 停 脉冲 2 秒。
// 返回 0=已开始，-1=当前车型 BODY 只听，-2=尚未收到车端 0x3C2 MUX0 模板。
static int lightingTriggerHornPulseTest(){
  if(!P4_LIGHTING_BODY_TX_SUPPORTED())return -1;
  const uint32_t now=millis();
  const uint32_t stamp=now?now:1u;
  portENTER_CRITICAL(&lightingSettingsMux);
  if(!lightingState.vcleftMux0.valid||!lightingAgeOkPure(now,lightingState.vcleftMux0.ms,1500u)){
    portEXIT_CRITICAL(&lightingSettingsMux);return -2;
  }
  auto &hp=lightingState.hornPulse;
  hp.active=true;hp.level=true;hp.releaseNeeded=false;
  hp.activeStartMs=stamp;hp.lastEdgeMs=stamp;
  const uint32_t until=now+LIGHTING_HORN_PULSE_TEST_MS;
  lightingState.hornPulseTestUntilMs=until?until:1u;
  portEXIT_CRITICAL(&lightingSettingsMux);
  return 0;
}
// ── EAP 三挡模式（关闭 / 本次临时 / 每次上电）────────────────────
// 运行态是否生效：与 0x331 echo / 免重启补发的前提一致。
static bool lightingEapActiveNow(){
  return eapActivePure(bannedCar,tlsscRestoreEnabled,serviceSettingsRestoreSnapshot());
}
// NVS 中是否为「每次上电自动」。
static bool lightingEapPersistedNow(){
  return eapActivePure(featureCfgNvsBanned,featureCfgNvsRestore,serviceSettingsRestoreNvsSnapshot());
}
static uint8_t lightingCurrentEapMode(){
  return eapModeDerivePure(lightingEapActiveNow(),lightingEapPersistedNow());
}
// 本次临时开/关：只改运行态 + 打上覆盖标记，绝不写 NVS。
static void lightingApplyEapRuntime(bool enable, uint32_t now, bool ackHazard){
  eapSessionOverride=enable?EAP_OVERRIDE_ON:EAP_OVERRIDE_OFF;
  bannedCar=enable;
  tlsscRestoreEnabled=enable;
  serviceSettingsSetRestoreMemoryOnly(enable);
  feifanEapNrApplySessionState(enable,now);
  if(ackHazard){
    portENTER_CRITICAL(&lightingSettingsMux);
    lightingMapLightEapStartAckPure(lightingState.mapEap,enable,now);
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
}
// 结束临时覆盖：运行态全部回到 NVS 值。服务模式里直接改底层开关前调用。
static void lightingEapOverrideClear(){
  if(!eapOverrideActivePure(eapSessionOverride))return;
  eapSessionOverride=EAP_OVERRIDE_NONE;
  bannedCar=featureCfgNvsBanned;
  tlsscRestoreEnabled=featureCfgNvsRestore;
  serviceSettingsSetRestoreMemoryOnly(serviceSettingsRestoreNvsSnapshot());
  feifanEapNrApplySessionState(feifanEapNrNvsSnapshot(),millis());
}
static bool lightingSetTempEap(bool enable){
  lightingApplyEapRuntime(enable,millis(),true);
  return true;
}
static bool lightingSetEapMode(uint8_t mode,bool ackHazard=true){
  if(mode>EAP_MODE_PERSISTENT)return false;
  const uint32_t now=millis();
  const bool wantPersist=(mode==EAP_MODE_PERSISTENT);
  // 先写 NVS（快照在覆盖期间自动取 NVS 原值，只改 banned/restore 两项）。
  FeatureCfgSnapshot next=featureCfgRuntimeSnapshot();
  FeatureCfgSnapshot prev=next;
  prev.banned=featureCfgNvsBanned;
  prev.restore=featureCfgNvsRestore;
  const bool prevChina=serviceSettingsRestoreNvsSnapshot();
  next.banned=wantPersist;
  next.restore=wantPersist;
  if(!featureCfgPersistCandidate(next))return false;
  // 后续任一步失败：把已写入的 NVS 回滚，避免「banned/restore 已开、0x331 免重启未开」的半开状态
  if(!serviceSettingsSetRestore(wantPersist)){featureCfgPersistCandidate(prev);return false;}
  const char *nrNote=nullptr;
  if(!feifanEapNrSet(wantPersist,nrNote)){featureCfgPersistCandidate(prev);serviceSettingsSetRestore(prevChina);return false;}
  if(mode==EAP_MODE_SESSION){
    // NVS 已全部写为关闭；运行态由覆盖层临时打开，断电即恢复关闭。
    lightingApplyEapRuntime(true,now,ackHazard);
    return true;
  }
  eapSessionOverride=EAP_OVERRIDE_NONE;
  featureCfgRuntimeRestore(next);
  if(!wantPersist)feifanEapNrApplySessionState(false,now);
  if(wantPersist&&ackHazard){
    portENTER_CRITICAL(&lightingSettingsMux);
    lightingMapLightEapStartAckPure(lightingState.mapEap,true,now);
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
  return true;
}
// AP uses the stock switch for steady beam control. Do not carry a partial
// double/triple press or a latched strobe across an AP transition.
static void lightingSyncApGestures(LightingRuntime &s,bool ap){
  if(s.apGestureGuard==ap)return;
  s.apGestureGuard=ap;
  lightingHsTriplePullResetPure(s.hsGesture);
  if(s.hs2.armed&&s.hs2.pull)s.strobeReleaseNeeded=true;
  lightingHs2DisarmPure(s.hs2);
  const bool release=s.ext.releaseNeeded||s.extStalk249Sent;
  lightingExtGestureResetPure(s.ext);
  s.ext.releaseNeeded=release;
  s.ext.prevPressed=s.ext.pressed=(activeTurnSignalVariant==TURN_SIGNAL_STALK)
    ?s.prevPull==LIGHTING_249_HIGH_BEAM_PULL:s.beamButtonDown;
}
static void lightingObserve(uint8_t bus,uint32_t id,uint8_t dlc,const uint8_t *data,uint32_t epoch,uint32_t ms){
  if(!data||dlc>8u||id>0x7ffu||epoch==0u)return;
  const bool ap=lightingApSnapshot(ms);
  portENTER_CRITICAL(&lightingSettingsMux);
  if(lightingState.epoch!=epoch){lightingState=LightingRuntime{};lightingState.epoch=epoch;}
  auto &s=lightingState;
  if(bus==P4_CHASSIS&&((id==0x145u&&dlc==8u)||(id==0x39du&&dlc==5u))){
    const uint8_t i=id==0x145u?0u:1u;
    s.brake[i]=i==0?lightingDecodeBrake145Pure(data,dlc):lightingDecodeBrake39DPure(data,dlc);s.brakeMs[i]=ms;s.brakeSeen[i]=true;
  }
  if((bus==P4_BODY||bus==P4_CHASSIS)&&id==LIGHTING_ID_REAR_FOG_LAMP&&dlc>=2u){
    // 0x3E3 d1[1:0] VCRIGHT_rearFogLightStatus: 0=OFF, 1=ON, 2=FAULT, 3=SNA
    const bool nowOn=(data[LIGHTING_3E3_D1]&0x03u)==1u;
    if(s.rearFogLampMs!=0u&&s.rearFogLampOn&&!nowOn&&
       s.rearFogLastUiZeroMs!=0u&&lightingAgeOkPure(ms,s.rearFogLastUiZeroMs,600u)&&
       (!s.vcCtrl.sent||!lightingAgeOkPure(ms,s.vcCtrl.sentMs,250u))&&
       (lightingPilotMode==3u||s.rearFogRevHoldUntilMs!=0u)){
      // 收到原厂 0x273=0 后灯立即熄灭，说明本车型为电平保持型，切至持续保持
      s.rearFogLevelHold=true;
    }
    s.rearFogLampOn=nowOn;
    s.rearFogLampMs=ms?ms:1u;
  }
  if(id==LIGHTING_ID_VEHICLE_CONTROL&&dlc>=3u&&dlc<=8u){
    const bool fromBody=(bus==P4_BODY);
    if(fromBody||(!s.vcCtrlBodySeen&&!s.vcCtrl.valid)){
      const bool echo=s.vcCtrl.sent&&lightingAgeOkPure(ms,s.vcCtrl.sentMs,119u)&&memcmp(data,s.vcCtrl.last,dlc)==0;
      if(!echo){
        s.vcCtrl.valid=true;
        s.vcCtrl.ms=ms;
        s.vcCtrl.dlc=dlc;
        if(fromBody)s.vcCtrlBodySeen=true;
        memset(s.vcCtrl.data,0,8);
        memcpy(s.vcCtrl.data,data,dlc);
        // Only the authoritative BODY copy arms the follow-frame shot. A CHASSIS
        // mirror must never re-arm it, otherwise the injector feeds itself.
        if(fromBody){
          s.rearFogFollowPending=true;
          s.rearFogFollowMs=ms?ms:1u;
          s.corneringFollowPending=true;
        }
        if((data[LIGHTING_273_D0]&LIGHTING_273_FRONT_FOG_MASK)==0u){
          s.cornering.lastUiZeroMs=ms?ms:1u;
        }
        if((data[LIGHTING_273_D2]&LIGHTING_273_REAR_FOG_MASK)==0u){
          s.rearFogLastUiZeroMs=ms?ms:1u;
          if(s.rearFogLevelHold&&(lightingPilotMode==3u||s.rearFogRevHoldUntilMs!=0u)){
            s.rearFogUiZeroPending=true;
          }
        }
      }
    }
  }
  if(bus==P4_BODY){
    if(id==0x3f5u&&dlc>=6u){
      s.beam5=lightingHighBeamControlStatePure(data);s.beamD4=data[4];s.beam5Ms=ms;
      const bool frontFogOnNow=(data[5]&0x03u)==1u;
      if(s.cornering.lampMs!=0u&&s.cornering.lampOn&&!frontFogOnNow&&
         s.cornering.lastUiZeroMs!=0u&&lightingAgeOkPure(ms,s.cornering.lastUiZeroMs,600u)&&
         (!s.vcCtrl.sent||!lightingAgeOkPure(ms,s.vcCtrl.sentMs,250u))&&
         s.cornering.active){
        s.cornering.levelHold=true;
      }
      s.cornering.lampOn=frontFogOnNow;
      s.cornering.lampMs=ms?ms:1u;
    }
    if(id==0x3f6u&&dlc>=1u){s.beam6=lightingHighBeamLeftStatusPure(data);s.beam6Ms=ms;}
    if(id==LIGHTING_ID_VCLEFT_LIGHT_STATUS&&dlc>=2u){
      lightingMapLightEapObservePure(s.mapEap,lightingDecodeFlMapLightPressedPure(data,dlc),ms);
      lightingMapLightEapObservePure(s.mapEapR,lightingDecodeFrMapLightPressedPure(data,dlc),ms);
    }
    if(id==LIGHTING_ID_VCLEFT_SWITCH&&dlc==8u){
      if(P4_LIGHTING_BODY_TX_SUPPORTED()){
        bool hornMux0=false;
        const bool hornPressed=lightingVcleftHornPressedPure(data,dlc,hornMux0);
        const bool vcMux0Echo=hornMux0&&s.vcleftMux0EchoPending&&lightingAgeOkPure(ms,s.vcleftMux0.sentMs,25u)&&
            memcmp(data,s.vcleftMux0.last,8)==0;
        if(vcMux0Echo){
          s.vcleftMux0EchoPending=false;
          lightingHornDiag.echoFrames++;
        }else if(hornMux0){
          s.vcleftMux0.valid=true;s.vcleftMux0.ms=ms;s.vcleftMux0.dlc=8;memcpy(s.vcleftMux0.data,data,8);
          if(s.hazardBtnShotsLeft>0u)s.hazardBtnFollowPending=true;
          lightingHornDiagObservePure(lightingHornDiag,hornPressed,data,ms);
          lightingHornFlashObservePure(s.horn,lightingHornFlash,hornPressed,true,ms);
          lightingHornPulseObservePure(s.hornPulse,lightingHornPulse||s.hornPulseTestUntilMs!=0u,hornPressed,true,ms);
          if(s.hornPulse.active&&!s.hornPulse.level&&hornPressed)s.hornFollowPending=true;
        }
        bool hbMux1=false;
        const bool hbPressedRaw=lightingVcleftHighBeamBtnPure(data,dlc,hbMux1);
        const bool vcEcho=hbMux1&&s.vcleftMux1.sent&&lightingAgeOkPure(ms,s.vcleftMux1.sentMs,199u)&&
            memcmp(data,s.vcleftMux1.last,8)==0;
        if(hbMux1&&!vcEcho){
          // VCLEFT MUX1 switch value 2 is pressed; ignore SNA and OFF.
          const uint8_t lBtn=vcleftLeftButtonPure(data), rBtn=vcleftRightButtonPure(data);
          if(lBtn==2u||rBtn==2u){
            s.turnInputMs=ms?ms:1u;
            s.turnInputDir=(lBtn==2u)?1u:2u;
          }
        }
        if(hbMux1&&!vcEcho&&activeTurnSignalVariant!=TURN_SIGNAL_STALK){
          s.vcleftMux1.valid=true;s.vcleftMux1.ms=ms;s.vcleftMux1.dlc=8;memcpy(s.vcleftMux1.data,data,8);
          lightingSyncApGestures(s,ap);
          const bool edge=hbPressedRaw&&!s.beamButtonDown;
          s.beamButtonDown=hbPressedRaw;
          if(ap){
            if(edge&&s.hs2.armed){
              if(s.hs2.pull)s.strobeReleaseNeeded=true;
              lightingHs2DisarmPure(s.hs2);
            }else if(edge&&lightingPermission){
              lightingAp1RunStepPure(s.run,true,true,true,ms);
            }
          }else{
            lightingExtGestureFeedPure(s.ext,lightingStalklessGesture,lightingDoubleFlashCount,hbPressedRaw,ms);
            if(lightingStrobeGesture){
              const int8_t act=lightingHsGestureFeedPure(s.hsGesture,ms,edge,s.hs2.armed,s.hs2.armedAtMs,lightingHsStepMs);
              if(act==LIGHTING_HS_ACTION_ARM){
                lightingHs2ArmAtPure(s.hs2,ms);
                s.strobeReleaseNeeded=false;
              }else if(act==LIGHTING_HS_ACTION_DISARM){
                if(s.hs2.pull)s.strobeReleaseNeeded=true;
                lightingHs2DisarmPure(s.hs2);
              }
            }
          }
        }
        if(lightingPilotMode==1u){
          if(lightingRearFogGesturePure(data,true)){
            if(s.rearFogBurstEdges==0u){
              s.rearFogBurstEdges=LIGHTING_REAR_FOG_FLASHES*2u;
              s.rearFogBurstLevel=false;
              s.lastRearFogEdgeMs=0u;
            }
          }else if(lightingRearFogCancelGesturePure(data,true)){
            if(s.rearFogBurstEdges>0u){
              s.rearFogBurstEdges=0u;
              s.rearFogBurstLevel=false;
              s.lastRearFogEdgeMs=0u;
            }
          }
        }else if(lightingPilotMode==4u){
          if(lightingRearFogGesturePure(data,true)){
            if(!s.rearFogContinuousActive){
              s.rearFogContinuousActive=true;
              s.rearFogBurstLevel=false;
              s.lastRearFogEdgeMs=0u;
            }
          }else if(lightingRearFogCancelGesturePure(data,true)){
            if(s.rearFogContinuousActive){
              s.rearFogContinuousActive=false;
              s.rearFogBurstLevel=false;
              s.lastRearFogEdgeMs=0u;
            }
          }
        }
      }
    }
    if((id==0x249u&&dlc==4u)||(id==0x3e9u&&dlc==8u)){
      auto &t=id==0x249u?s.stalk:s.body;
      const bool stalk=id==0x249u;
      bool echo=false;
      bool carCounter=false;
      bool ringHit=false;
      uint8_t counter=0;
      if(stalk){
        counter=(uint8_t)(data[1]&15u);
        const bool idleDir=lighting249CarriesNoCommandPure(data);
        for(uint8_t ei=0;ei<6u;++ei){
          if(s.stalkEchoMs[ei]!=0u&&lightingAgeOkPure(ms,s.stalkEchoMs[ei],699u)&&memcmp(data,s.stalkEchoRing[ei],4)==0){
            ringHit=true;break;
          }
        }
        // After a full stalk-template lifetime without TX a new, sequential
        // PULL can match an old strobe in the ring. Keep the PUSH guard intact.
        const bool freshPull=((data[1]>>4)&3u)==LIGHTING_249_HIGH_BEAM_PULL&&
            !lightingAgeOkPure(ms,t.sentMs,300u)&&lightingAgeOkPure(ms,t.ms,300u);
        carCounter=lighting249IsCarCounterPure(counter,s.stalkSccmCounterValid,s.stalkSccmCounter)&&(idleDir||freshPull);
        if(!carCounter){
          // 我方最后一帧若是待机帧，它与车端待机帧逐字节同形且不携带任何指令：
          // 当成回环丢掉只会让模板过期（爆闪断流）并把 prevPull 卡在 PULL 上
          // （下一次拉拨杆不成上升沿，手势少计一次）。这种帧一律放行。
          const bool idleExempt=s.lastStalkSentIdle&&idleDir;
          if(!idleExempt&&ringHit)echo=true;
        }
        if(echo)s.stalkEchoDropped++;
      }else{
        echo=t.sent&&lightingAgeOkPure(ms,t.sentMs,199u)&&memcmp(data,t.last,6)==0;
      }
      const bool checksum=stalk?data[0]==leftStalkChecksumPure(data,data[1]&15u):data[7]==teslaAdditiveChecksumPure(0x3e9u,data);
      if(!echo&&checksum){
        t.valid=true;t.ms=ms;memcpy(t.data,data,dlc);
        if(stalk){
          s.stalkAccepted++;
          const uint8_t turn=data[2]&15u;
          if(turn==2u||turn==4u){s.turnInputMs=ms?ms:1u;s.turnInputDir=1u;}
          else if(turn==6u||turn==8u){s.turnInputMs=ms?ms:1u;s.turnInputDir=2u;}
          // 计数器基线只跟随「不是我方回环」的帧：首帧建立、车端跳计数时的
          // 自愈都靠这一条，否则基线一旦落后就再也认不出车端帧。
          if(!ringHit||carCounter){s.stalkSccmCounter=counter;s.stalkSccmCounterValid=true;}
        }
        if(!stalk||(s.train.left==0&&!s.hs2.armed&&!s.strobeReleaseNeeded))t.counter=stalk?(data[1]&15u):(data[6]>>4);
        if(stalk){
          const uint8_t dir=(data[1]>>4)&3u;
          const bool quiet=!t.sent||!lightingAgeOkPure(ms,t.sentMs,LIGHTING_AP1_TX_QUIET_MS-1u);
          if(activeTurnSignalVariant==TURN_SIGNAL_STALK){
            lightingSyncApGestures(s,ap);
            lightingAp1RunStepPure(s.run,lightingPermission&&ap,dir==2u&&s.prevPush!=2u,quiet,ms);
          }
          s.prevPush=dir;if(dir==2u&&quiet)s.carPushMs=ms;
          if(!ap&&P4_LIGHTING_BODY_TX_SUPPORTED()&&activeTurnSignalVariant==TURN_SIGNAL_STALK&&quiet){
            lightingExtGestureFeedPure(s.ext,lightingStalklessGesture,lightingDoubleFlashCount,dir==LIGHTING_249_HIGH_BEAM_PULL,ms);
          }
          if(!ap&&P4_LIGHTING_BODY_TX_SUPPORTED()&&lightingStrobeGesture&&activeTurnSignalVariant==TURN_SIGNAL_STALK){
            const bool pullEdge=(dir==LIGHTING_249_HIGH_BEAM_PULL&&s.prevPull!=LIGHTING_249_HIGH_BEAM_PULL);
            const int8_t act=lightingHsGestureFeedPure(s.hsGesture,ms,pullEdge,s.hs2.armed,s.hs2.armedAtMs,lightingHsStepMs);
            if(act==LIGHTING_HS_ACTION_ARM){
              lightingHs2ArmAtPure(s.hs2,ms);
              s.strobeReleaseNeeded=false;
            }else if(act==LIGHTING_HS_ACTION_DISARM){
              if(s.hs2.pull)s.strobeReleaseNeeded=true;
              lightingHs2DisarmPure(s.hs2);
            }
          }
          s.prevPull=dir;
        }
      }
    }
  }
  portEXIT_CRITICAL(&lightingSettingsMux);
}
static void lightingService(){
  const uint32_t now=millis();
  // 最高优先级保护：当 TLSSC 免重启窗口需要抢占发送 0x331 时，灯光任务立即让出总线屏障锁。
  if(P4_TLSSC_NR_PRIORITY_YIELD(now))return;
  if(!canTxBarrierMutex||xSemaphoreTake(canTxBarrierMutex,0)!=pdTRUE)return;
  const uint32_t epoch=canTxBarrierState.epoch;
  const bool bodyTxAllowed=P4_LIGHTING_BODY_TX_SUPPORTED();
  const bool transport=bodyTxAllowed&&!canTxAdministrativeHold&&!canUsbPassive()&&p4CanAllRunning()&&epoch!=0u&&(P4_BODY!=p4CanBusB()||twaiNonSummonAdmissionOpen());
  const bool ap=lightingApSnapshot(now);
  portENTER_CRITICAL(&stateMux);
  const uint8_t gear=gear118Raw;const uint32_t gearMs=gear118Ms;
  portEXIT_CRITICAL(&stateMux);
  portENTER_CRITICAL(&nagCtxMux);
  const bool speedValid=nagCtx.vehicleSpeedValid&&lightingAgeOkPure(now,nagCtx.lastVehicleSpeedMs,500u);
  const int32_t speed=nagPartySpeedKphX100Pure(nagCtx.vehicleSpeedRaw);
  portEXIT_CRITICAL(&nagCtxMux);
  portENTER_CRITICAL(&blinkAMux);
  const bool blinkerBusy=activeTurn!=STALK_IDLE||blinkerTxRequestState.pendingDir!=0u;
  portEXIT_CRITICAL(&blinkAMux);
  const FeifanBodySnapshot bodySnap=feifanBodySnapshot();
  CanFrame stalkOut={};stalkOut.bus=P4_BODY;bool sendStalk=false;
  enum StalkTxTarget:uint8_t{STALK_NONE=0,STALK_AP1,STALK_STROBE,STALK_STROBE_REL,STALK_HORN,STALK_HORN_REL,STALK_EXT,STALK_EXT_REL} stalkTarget=STALK_NONE;
  CanFrame bodyOut={};bodyOut.bus=P4_BODY;bool sendBody=false;
  CanFrame vcleftOut={};vcleftOut.bus=P4_BODY;bool sendVcleft=false;
  bool vcleftNextSent=false,vcleftNextPull=false;
  CanFrame vcleftMux0Out={};vcleftMux0Out.bus=P4_BODY;bool sendVcleftMux0=false;
  bool vcleftMux0NextSent=false,vcleftMux0NextLevel=false,vcleftMux0RelStep=false;
  bool vcleftMux0HazardStep=false;
  CanFrame fogOut={};fogOut.bus=P4_BODY;bool sendFog=false;
  uint8_t stalkCounter=0,bodyCounter=0;
  bool requested=false,autoHazardWant=false,wantRearFogOn=false,isBurstEdge=false,horn3e9Next=false,fogHoldOffStep=false;
  bool extBodyNext=false,wantFrontFogOn=false,touchFrontFog=false,cornerHoldOffStep=false;
  bool frontFogStrobeStep=false,frontFogStrobeRelease=false,touchRearFog=false;
  bool toggleTempEapReq=false,toggleTempEapTarget=false,togglePersistEapReq=false;
  uint8_t replayTurnDir=0;
  portENTER_CRITICAL(&lightingSettingsMux);
  auto &s=lightingState;
  if(s.epoch!=epoch){s=LightingRuntime{};s.epoch=epoch;}
  if(!transport){
    s.run={};s.train={};s.dynamic={};s.dynSent=false;s.horn3e9Sent=false;
    s.hazardPriority={};s.turnInputMs=0u;s.turnInputDir=0u;
    s.pendingTurnReplayDir=0u;s.pendingTurnReplayAtMs=0u;s.pendingTurnReplayExpireMs=0u;
    s.hazardBtnShotsLeft=0u;s.hazardBtnRetriesLeft=0u;s.hazardBtnFollowPending=false;
    s.hazardBtnRetryAtMs=0u;s.lastHazardBtnToggleMs=0u;
    s.manualHazardWaitingRestore=false;s.manualHazardClearing=false;
    s.manualHazardClearSinceMs=0u;s.manualHazardLastIdleMs=0u;
    s.autoHazardSent=false;s.autoHazardActive=false;s.revHazardHoldUntilMs=0u;s.hardBrakeHazardUntilMs=0u;
    s.hazardReleaseStartMs=0u;s.hazardReleaseUntilMs=0u;
    s.extBody3e9Sent=false;s.extStalk249Sent=false;s.vcleft3c2Sent=false;s.lastVcleftPullSent=false;
    s.vcleftMux0Sent=false;s.lastVcleftMux0Level=false;s.vcleftMux0EchoPending=false;s.hornFollowPending=false;
    lightingHs2ResetPure(s.hs2);s.strobeReleaseNeeded=false;
    lightingHornFlashResetPure(s.horn);
    lightingHornPulseResetPure(s.hornPulse);
    lightingMapLightEapResetPure(s.mapEap);
    lightingMapLightEapResetPure(s.mapEapR);
    lightingExtGestureResetPure(s.ext);
    lightingCorneringResetPure(s.cornering);s.corneringFollowPending=false;s.corneringAsserted=false;
    s.frontFogStrobeAsserted=false;s.frontFogStrobeSent=false;
    s.rearFogBurstEdges=0u;s.rearFogBurstLevel=false;s.rearFogContinuousActive=false;s.rearFogAsserted=false;
    s.rearFogWeAsserted=false;s.rearFogRevHoldUntilMs=0u;s.rearFogUiZeroPending=false;
    s.rearFogTurnOffTries=0u;
  } else {
    lightingSyncApGestures(s,ap);
    lightingAp1RunStepPure(s.run,lightingPermission&&ap,false,true,now);
    lightingExtGestureStepPure(s.ext,lightingStalklessGesture,now);
    const bool beam=(lightingPermission&&ap&&s.run.running)||s.ext.latchedHighBeam;
    const bool hornPullLevel=lightingHornFlashStepPure(s.horn,lightingHornFlash,now);
    const bool hornActiveNow=s.horn.active;
    const bool isStalkCar=(activeTurnSignalVariant==TURN_SIGNAL_STALK);
    const bool extHoldStrobe=s.ext.holdStrobeActive;
    const bool extDoubleBurst=s.ext.doubleBurstEdgesLeft>0u;
    const bool ext249Active=isStalkCar&&(extHoldStrobe||extDoubleBurst);
    const bool hornOwns249=isStalkCar&&(hornActiveNow||s.horn.releaseNeeded);
    // 单周期仅推进一次 HS2 爆闪相位，确保 0x249 / 0x3E9 / 0x3C2 / 0x273 完全同相，避免交替闪烁
    const bool hs2Level=s.hs2.armed?lightingHs2LevelPure(s.hs2,now):false;
    LightingBrakeSignalPure a={},b={};
    if(s.brakeSeen[0]&&lightingAgeOkPure(now,s.brakeMs[0],300u))a=s.brake[0];
    if(s.brakeSeen[1]&&lightingAgeOkPure(now,s.brakeMs[1],300u))b=s.brake[1];
    const auto brake=lightingMergeBrakePure(a,b);
    const bool driveFresh=gearMs!=0u&&lightingAgeOkPure(now,gearMs,500u)&&speedValid;
    lightingDynHighStepPure(s.dynamic,driveFresh?lightingBrakeMode:0u,brake.brake,brake.hard,gear,driveFresh?speed:0);
    requested=s.dynamic.requested;
    // 倒车/急刹自动双闪（0x3E9 d0 bits 3..2）
    const bool revHazardRaw=lightingReverseHazard&&gearMs!=0u&&lightingAgeOkPure(now,gearMs,1000u)&&gear==TESLA_GEAR_R;
    if(revHazardRaw){
      const uint32_t hold=now+250u;
      s.revHazardHoldUntilMs=hold?hold:1u;
    }else if(s.revHazardHoldUntilMs!=0u&&(int32_t)(now-s.revHazardHoldUntilMs)>=0){
      s.revHazardHoldUntilMs=0u;
    }
    const bool hardBrakeTrigger=lightingHardBrakeHazard&&driveFresh&&gear==TESLA_GEAR_D&&brake.hard&&speed>=LIGHTING_HARD_BRAKE_HAZARD_MIN_KPH_X100;
    if(hardBrakeTrigger){
      const uint32_t hold=now+LIGHTING_HARD_BRAKE_HAZARD_HOLD_MS;
      s.hardBrakeHazardUntilMs=hold?hold:1u;
    }else if(s.hardBrakeHazardUntilMs!=0u&&(!lightingHardBrakeHazard||(!brake.hard&&(int32_t)(now-s.hardBrakeHazardUntilMs)>=0))){
      s.hardBrakeHazardUntilMs=0u;
    }
    // P 挡长按主驾照明灯 3 秒切换本次临时 EAP（不写 NVS）+ 双闪确认脉冲
    const bool isParkNow=(gearMs!=0u&&lightingAgeOkPure(now,gearMs,1000u)&&gear==LIGHTING_GEAR_P);
    if(lightingMapLightEapStepPure(s.mapEap,isParkNow,now)){
      toggleTempEapReq=true;
      toggleTempEapTarget=!lightingEapActiveNow();
      lightingMapLightEapStartAckPure(s.mapEap,toggleTempEapTarget,now);
    }
    // P 挡长按副驾（右侧）照明灯 3 秒切换「每次上电自动」EAP（写 NVS，在临界区外执行）
    if(lightingMapLightEapStepPure(s.mapEapR,isParkNow,now))togglePersistEapReq=true;
    const bool eapAckHazard=lightingMapLightEapAckStepPure(s.mapEap,now);
    const bool doorOpen=lightingDoorHazard&&(
        (bodySnap.valid102&&lightingAgeOkPure(now,bodySnap.last102Ms,1000u)&&(bodySnap.flOpen||bodySnap.rlOpen))||
        (bodySnap.valid103&&lightingAgeOkPure(now,bodySnap.last103Ms,1000u)&&(bodySnap.frOpen||bodySnap.rrOpen)));
    const uint8_t sources=(doorOpen?LIGHTING_HAZARD_DOOR:0u)|
        ((lightingReverseHazard&&s.revHazardHoldUntilMs!=0u)?LIGHTING_HAZARD_REVERSE:0u);
    const bool lampsFresh=bodySnap.valid3F5&&lightingAgeOkPure(now,bodySnap.last3F5Ms,500u);
    const bool singleTurn=lampsFresh&&!bodySnap.hazardOn&&(bodySnap.turnLeftOn!=bodySnap.turnRightOn);
    const bool turnInputFresh=s.turnInputMs!=0u&&lightingAgeOkPure(now,s.turnInputMs,300u);
    const bool turn=singleTurn||blinkerBusy||turnInputFresh;
    const bool hazardReleasingNow=(s.hazardReleaseUntilMs!=0u&&(int32_t)(now-s.hazardReleaseUntilMs)<0);
    const bool idle=lampsFresh&&!bodySnap.hazardOn&&!bodySnap.turnLeftOn&&!bodySnap.turnRightOn&&
        !hazardReleasingNow&&s.pendingTurnReplayDir==0u;
    const bool prevAutoHazard=s.autoHazardActive;
    const bool normalHazard=lightingHazardStepPure(s.hazardPriority,sources,lightingTurnHazardMode,turn,idle,now)!=0u;
    const bool emergency=lightingHardBrakeHazard&&s.hardBrakeHazardUntilMs!=0u;
    autoHazardWant=normalHazard||emergency||eapAckHazard;
    if(autoHazardWant){
      s.hazardReleaseStartMs=0u;
      s.hazardReleaseUntilMs=0u;
      s.pendingTurnReplayDir=0u;
    }else if(prevAutoHazard||s.autoHazardSent){
      // 双闪从 ON -> OFF 时连发 ~220ms 释放帧（0x3E9 d0 bits3..2 = 0），确保 VCFRONT 可靠退出双闪
      if(s.hazardReleaseUntilMs==0u){
        s.hazardReleaseStartMs=now?now:1u;
        const uint32_t until=now+220u;
        s.hazardReleaseUntilMs=until?until:1u;
      }
      // 若本次取消由转向灯输入触发且车端因双闪开启吞掉了按键，待双闪释放后自动补发一次该方向转向灯
      if((lightingTurnHazardMode==1u||lightingTurnHazardMode==2u)&&
         turnInputFresh&&s.turnInputDir!=0u&&!singleTurn&&s.pendingTurnReplayDir==0u){
        s.pendingTurnReplayDir=s.turnInputDir;
        const uint32_t at=now+180u;
        const uint32_t exp=now+600u;
        s.pendingTurnReplayAtMs=at?at:1u;
        s.pendingTurnReplayExpireMs=exp?exp:1u;
      }
    }
    if(!autoHazardWant&&s.hazardReleaseUntilMs!=0u){
      const bool minReleaseDone=s.hazardReleaseStartMs!=0u&&(uint32_t)(now-s.hazardReleaseStartMs)>=80u;
      if((int32_t)(now-s.hazardReleaseUntilMs)>=0||(minReleaseDone&&lampsFresh&&!bodySnap.hazardOn)){
        s.hazardReleaseStartMs=0u;
        s.hazardReleaseUntilMs=0u;
      }
    }
    // 原车手动双闪（0x3F5 hazardSource==1）：打转向时跟帧单发 1 帧 0x3C2 MUX0 (0x08) 关双闪，
    // 紧贴原车 0x3C2 帧发出、由下一个原车 0x00 帧自然结束，只产生唯一一次干净单边沿（绝不反复开关）；
    // 若 260ms 后仍未熄灭则最多自动重试 1 次。双闪熄灭后自动补发用户按下的转向灯。
    const bool manualHazardActiveNow=lampsFresh&&bodySnap.hazardOn&&bodySnap.hazardSource==LIGHTING_3F5_HAZARD_BUTTON;
    const bool hazardBtnBusy=(s.hazardBtnShotsLeft>0u);
    const bool hazardBtnCooldown=(s.lastHazardBtnToggleMs!=0u&&(uint32_t)(now-s.lastHazardBtnToggleMs)<600u);
    if((lightingTurnHazardMode==1u||lightingTurnHazardMode==2u)&&!autoHazardWant&&manualHazardActiveNow&&
       turnInputFresh&&s.turnInputDir!=0u&&!singleTurn&&!hazardBtnBusy&&!hazardBtnCooldown){
      s.hazardBtnShotsLeft=1u;
      s.hazardBtnRetriesLeft=1u;
      s.hazardBtnFollowPending=(s.vcleftMux0.valid&&(uint32_t)(now-s.vcleftMux0.ms)<=15u);
      const uint32_t retryAt=now+260u;
      s.hazardBtnRetryAtMs=retryAt?retryAt:1u;
      s.lastHazardBtnToggleMs=now?now:1u;
      s.pendingTurnReplayDir=s.turnInputDir;
      const uint32_t at=now+120u;
      const uint32_t exp=now+850u;
      s.pendingTurnReplayAtMs=at?at:1u;
      s.pendingTurnReplayExpireMs=exp?exp:1u;
      if(lightingTurnHazardMode==2u){
        s.manualHazardWaitingRestore=true;
        s.manualHazardClearing=false;
      }else{
        s.manualHazardWaitingRestore=false;
        s.manualHazardClearing=false;
      }
    }
    // 关闭手动双闪重试检查：已熄灭则立刻清零重试；若 260ms 后仍亮着且还有重试额度则再跟帧补发 1 帧
    if(s.hazardBtnRetriesLeft>0u){
      if(!manualHazardActiveNow){
        s.hazardBtnRetriesLeft=0u;
        s.hazardBtnRetryAtMs=0u;
      }else if(s.hazardBtnShotsLeft==0u&&s.hazardBtnRetryAtMs!=0u&&(int32_t)(now-s.hazardBtnRetryAtMs)>=0){
        s.hazardBtnRetriesLeft--;
        s.hazardBtnRetryAtMs=0u;
        s.hazardBtnShotsLeft=1u;
        s.hazardBtnFollowPending=(s.vcleftMux0.valid&&(uint32_t)(now-s.vcleftMux0.ms)<=15u);
        s.lastHazardBtnToggleMs=now?now:1u;
      }
    }
    if(s.pendingTurnReplayDir!=0u){
      const bool hazardBtnDone=(s.hazardBtnShotsLeft==0u);
      if(singleTurn||(s.pendingTurnReplayExpireMs!=0u&&(int32_t)(now-s.pendingTurnReplayExpireMs)>=0)){
        s.pendingTurnReplayDir=0u;
      }else if(!autoHazardWant&&s.hazardReleaseUntilMs==0u&&hazardBtnDone&&
               (!lampsFresh||!bodySnap.hazardOn)&&
               (int32_t)(now-s.pendingTurnReplayAtMs)>=0){
        replayTurnDir=s.pendingTurnReplayDir;
        s.pendingTurnReplayDir=0u;
        s.turnReplayCount++;
        // 延长输入保活，防止模式 2 在补发转向灯尚未回报 0x3F5 的 100ms 间隙内误恢复双闪
        s.turnInputMs=now?now:1u;
      }
    }
    // 模式 2 手动双闪自动恢复：转向灯彻底熄灭满 1200ms 后再跟帧单发 1 帧双闪键恢复
    if(s.manualHazardWaitingRestore){
      if(lightingTurnHazardMode!=2u){
        s.manualHazardWaitingRestore=false;s.manualHazardClearing=false;
      }else if(s.hazardBtnShotsLeft==0u&&s.hazardBtnRetriesLeft==0u&&s.pendingTurnReplayDir==0u&&!hazardBtnCooldown){
        if(manualHazardActiveNow){
          // 车主已自行按回双闪，退出等待
          s.manualHazardWaitingRestore=false;s.manualHazardClearing=false;
        }else if(turn){
          s.manualHazardClearing=false;
        }else{
          const bool manualIdle=lampsFresh&&!bodySnap.hazardOn&&!bodySnap.turnLeftOn&&!bodySnap.turnRightOn;
          if(!manualIdle){
            s.manualHazardClearing=false;
          }else if(!s.manualHazardClearing||(uint32_t)(now-s.manualHazardLastIdleMs)>500u){
            s.manualHazardClearing=true;
            s.manualHazardClearSinceMs=now;
          }else if((uint32_t)(now-s.manualHazardClearSinceMs)>=LIGHTING_TURN_CLEAR_MS){
            s.manualHazardWaitingRestore=false;
            s.manualHazardClearing=false;
            s.hazardBtnShotsLeft=1u;
            s.hazardBtnFollowPending=(s.vcleftMux0.valid&&(uint32_t)(now-s.vcleftMux0.ms)<=15u);
            s.lastHazardBtnToggleMs=now?now:1u;
          }
          if(manualIdle)s.manualHazardLastIdleMs=now;
        }
      }
    }
    const bool hazardReleasing=(!autoHazardWant&&s.hazardReleaseUntilMs!=0u);
    s.autoHazardActive=autoHazardWant;
    bool fresh=false,lit=false,cancel=false;
    lightingBeamReportPure(now,s.beam6Ms,s.beam6,s.beam5Ms,s.beam5,fresh,lit,cancel,s.beamD4,s.beam5Ms!=0u);
    LightingAp1TopupEventPure event={};
    bool train=false;
    // A repeated synthetic PUSH toggles the car lamp. AP holds only the 0x3E9 decision.
    if(ap||!(beam&&isStalkCar))lightingAp1PushResetPure(s.train);
    else if(fresh||s.train.left!=0u)train=lightingAp1TopupDuePure(s.train,beam,fresh,lit,s.carPushMs!=0u&&lightingAgeOkPure(now,s.carPushMs,119u),s.carPushMs,now,LIGHTING_TOPUP_PROFILE_RETRY,&event);

    const bool stalkFresh=!blinkerBusy&&s.stalk.valid&&lightingAgeOkPure(now,s.stalk.ms,300u)&&(s.stalk.data[2]&15u)==0u;
    const bool stalkIdle=((s.stalk.data[1]>>4)&3u)==0u;
    const bool stalkReady=stalkFresh&&stalkIdle;
    const bool stalkReadyAp1=stalkFresh&&(stalkIdle||s.train.left>0u);
    const bool strobeActive=s.hs2.armed&&isStalkCar;
    // 模板过期时爆闪只是暂停发送（armed 保留，车端帧回来即续），这里只记账：
    // 面板上能区分「没发出去」和「我们把自己的帧过滤掉了」。
    if(strobeActive&&!stalkReady&&transport)s.stalkStaleSkips++;
    const bool strobeOwns=strobeActive||s.strobeReleaseNeeded||ext249Active||(isStalkCar&&s.ext.releaseNeeded);
    const uint8_t owner249=lighting249OwnerPure(strobeOwns,hornOwns249,train);
    if((strobeOwns||hornOwns249)&&train)s.strobeConflicts++;

    // A) 0x249 左拨杆通路（爆闪 / 扩展手势 / 喇叭闪灯 / AP 远光补推）
    if(owner249==LIGHTING_249_OWNER_STROBE&&stalkReady){
      if(strobeActive){
        const bool pullLevel=hs2Level;
        const bool flipped=(pullLevel!=s.lastStrobePullSent);
        if(flipped||uint32_t(now-s.lastStalkAttempt)>=20u){
          sendStalk=true;stalkTarget=STALK_STROBE;stalkOut.can_id=0x249u;stalkOut.can_dlc=4;memcpy(stalkOut.data,s.stalk.data,4);
          stalkCounter=lighting249TxCounterPure((uint8_t)((s.stalk.counter+1u)&15u),s.stalkSccmCounterValid,s.stalkSccmCounter);
          stalkOut.data[1]=(stalkOut.data[1]&0xc0u)|(pullLevel?LIGHTING_249_PULL_BIT:0x00u)|stalkCounter;
          stalkOut.data[0]=leftStalkChecksumPure(stalkOut.data,stalkCounter);
          s.lastStalkAttempt=now;s.lastStrobePullSent=pullLevel;
        }
      }else if(s.strobeReleaseNeeded){
        if(uint32_t(now-s.lastStalkAttempt)>=10u){
          sendStalk=true;stalkTarget=STALK_STROBE_REL;stalkOut.can_id=0x249u;stalkOut.can_dlc=4;memcpy(stalkOut.data,s.stalk.data,4);
          stalkCounter=lighting249TxCounterPure((uint8_t)((s.stalk.counter+1u)&15u),s.stalkSccmCounterValid,s.stalkSccmCounter);stalkOut.data[1]=(stalkOut.data[1]&0xc0u)|stalkCounter;
          stalkOut.data[0]=leftStalkChecksumPure(stalkOut.data,stalkCounter);s.lastStalkAttempt=now;
        }
      }else if(ext249Active){
        const bool pullLevel=extHoldStrobe?s.ext.holdStrobePull:s.ext.doubleBurstPull;
        const bool flipped=(pullLevel!=s.lastExtPullSent);
        if(flipped||uint32_t(now-s.lastStalkAttempt)>=20u){
          sendStalk=true;stalkTarget=STALK_EXT;stalkOut.can_id=0x249u;stalkOut.can_dlc=4;memcpy(stalkOut.data,s.stalk.data,4);
          stalkCounter=lighting249TxCounterPure((uint8_t)((s.stalk.counter+1u)&15u),s.stalkSccmCounterValid,s.stalkSccmCounter);
          stalkOut.data[1]=(stalkOut.data[1]&0xc0u)|(pullLevel?LIGHTING_249_PULL_BIT:0x00u)|stalkCounter;
          stalkOut.data[0]=leftStalkChecksumPure(stalkOut.data,stalkCounter);
          s.lastStalkAttempt=now;s.lastExtPullSent=pullLevel;s.extStalk249Sent=true;
        }
      }else if(s.ext.releaseNeeded){
        if(uint32_t(now-s.lastStalkAttempt)>=10u){
          sendStalk=true;stalkTarget=STALK_EXT_REL;stalkOut.can_id=0x249u;stalkOut.can_dlc=4;memcpy(stalkOut.data,s.stalk.data,4);
          stalkCounter=lighting249TxCounterPure((uint8_t)((s.stalk.counter+1u)&15u),s.stalkSccmCounterValid,s.stalkSccmCounter);stalkOut.data[1]=(stalkOut.data[1]&0xc0u)|stalkCounter;
          stalkOut.data[0]=leftStalkChecksumPure(stalkOut.data,stalkCounter);s.lastStalkAttempt=now;
        }
      }
    }else if(owner249==LIGHTING_249_OWNER_ALBERT&&isStalkCar&&!blinkerBusy&&s.stalk.valid&&((s.stalk.data[1]>>4)&3u)==0u&&(s.stalk.data[2]&15u)==0u){
      if(!hornActiveNow&&s.horn.releaseNeeded&&lightingAgeOkPure(now,s.stalk.ms,800u)){
        if(uint32_t(now-s.lastStalkAttempt)>=10u){
          sendStalk=true;stalkTarget=STALK_HORN_REL;stalkOut.can_id=0x249u;stalkOut.can_dlc=4;memcpy(stalkOut.data,s.stalk.data,4);
          stalkCounter=lighting249TxCounterPure((uint8_t)((s.stalk.counter+1u)&15u),s.stalkSccmCounterValid,s.stalkSccmCounter);stalkOut.data[1]=(stalkOut.data[1]&0xc0u)|stalkCounter;
          stalkOut.data[0]=leftStalkChecksumPure(stalkOut.data,stalkCounter);s.lastStalkAttempt=now;
        }
      }else if(hornActiveNow&&lightingAgeOkPure(now,s.stalk.ms,300u)){
        const bool flipped=(hornPullLevel!=s.lastHornPullSent);
        if(flipped||uint32_t(now-s.lastStalkAttempt)>=20u){
          sendStalk=true;stalkTarget=STALK_HORN;stalkOut.can_id=0x249u;stalkOut.can_dlc=4;memcpy(stalkOut.data,s.stalk.data,4);
          stalkCounter=lighting249TxCounterPure((uint8_t)((s.stalk.counter+1u)&15u),s.stalkSccmCounterValid,s.stalkSccmCounter);
          stalkOut.data[1]=(stalkOut.data[1]&0xc0u)|(hornPullLevel?LIGHTING_249_PULL_BIT:0x00u)|stalkCounter;
          stalkOut.data[0]=leftStalkChecksumPure(stalkOut.data,stalkCounter);
          s.lastStalkAttempt=now;s.lastHornPullSent=hornPullLevel;
        }
      }
    }else if(owner249==LIGHTING_249_OWNER_AP1&&stalkReadyAp1&&uint32_t(now-s.lastStalkAttempt)>=10u){
      sendStalk=true;stalkTarget=STALK_AP1;stalkOut.can_id=0x249u;stalkOut.can_dlc=4;memcpy(stalkOut.data,s.stalk.data,4);
      stalkCounter=(s.stalk.counter+1u)&15u;stalkOut.data[1]=(stalkOut.data[1]&0xc0u)|0x20u|stalkCounter;
      stalkOut.data[0]=leftStalkChecksumPure(stalkOut.data,stalkCounter);s.lastStalkAttempt=now;
    }

    // B) 0x3E9 车身通路（AP 远光 / 无拨杆远光爆闪与长按 / 近光跟随爆闪 / 动态刹车灯）
    bool bodyStrobeActive=false,bodyStrobeLevel=false;
    if(!isStalkCar){
      if(s.hs2.armed){bodyStrobeActive=true;bodyStrobeLevel=hs2Level;}
      else if(extHoldStrobe){bodyStrobeActive=true;bodyStrobeLevel=s.ext.holdStrobePull;}
      else if(extDoubleBurst){bodyStrobeActive=true;bodyStrobeLevel=s.ext.doubleBurstPull;}
      else if(hornActiveNow){bodyStrobeActive=true;bodyStrobeLevel=hornPullLevel;}
    }else if(lightingLowBeamFollowStrobe){
      if(s.hs2.armed){bodyStrobeActive=true;bodyStrobeLevel=hs2Level;}
      else if(extHoldStrobe){bodyStrobeActive=true;bodyStrobeLevel=s.ext.holdStrobePull;}
      else if(extDoubleBurst){bodyStrobeActive=true;bodyStrobeLevel=s.ext.doubleBurstPull;}
      else if(hornActiveNow){bodyStrobeActive=true;bodyStrobeLevel=hornPullLevel;}
    }
    const bool bodyReleaseNow=(!bodyStrobeActive&&(s.extBody3e9Sent||s.horn3e9Sent||(!isStalkCar&&(s.strobeReleaseNeeded||s.ext.releaseNeeded||s.horn.releaseNeeded))));
    const bool bodyFlipped=(bodyStrobeActive&&(bodyStrobeLevel!=s.lastBodyStrobePullSent||!s.extBody3e9Sent));
    if(s.body.valid&&lightingAgeOkPure(now,s.body.ms,3000u)&&(bodyFlipped||bodyReleaseNow||uint32_t(now-s.lastBodyAttempt)>=20u)&&
       (beam||requested||s.dynSent||autoHazardWant||s.autoHazardSent||hazardReleasing||bodyStrobeActive||bodyReleaseNow)){
      sendBody=true;bodyOut.can_id=0x3e9u;bodyOut.can_dlc=8;memcpy(bodyOut.data,s.body.data,8);
      if(requested)lightingApplyDynamicBrakePure(bodyOut.data,true);
      // On release send the original request unchanged, including stock hazards.
      if(autoHazardWant&&(bodyOut.data[0]&LIGHTING_3E9_HAZARD_CLEAR_MASK)==0u)
        lightingApplyHazardPure(bodyOut.data,true);
      if(bodyStrobeActive){
        lightingApplyStrobeDecision3E9Pure(bodyOut.data,bodyStrobeLevel,lightingLowBeamFollowStrobe);
        extBodyNext=true;horn3e9Next=hornActiveNow;
        s.lastBodyStrobePullSent=bodyStrobeLevel;
        s.horn.releaseNeeded=false;s.strobeReleaseNeeded=false;s.ext.releaseNeeded=false;
      }else if(beam){
        lightingApplyApForcedHighBeamPure(bodyOut.data,true,true);
        if((bodyOut.data[0]&0x03u)==0u)bodyOut.data[0]=(uint8_t)(bodyOut.data[0]|0x01u);
        extBodyNext=true;horn3e9Next=false;
      }else{
        if(bodyReleaseNow)lightingApplyApForcedHighBeamPure(bodyOut.data,false,true);
        extBodyNext=false;horn3e9Next=false;
        if(!isStalkCar){s.strobeReleaseNeeded=false;s.ext.releaseNeeded=false;s.horn.releaseNeeded=false;}
      }
      bodyCounter=(s.body.counter+1u)&15u;bodyOut.data[6]=(bodyOut.data[6]&15u)|(bodyCounter<<4);
      bodyOut.data[7]=teslaAdditiveChecksumPure(0x3e9u,bodyOut.data);s.lastBodyAttempt=now;
    }

    // B2) 无拨杆车型 0x3C2 VCLEFT_switchStatus MUX1 高光按键注入（支持日间/非AP远光闪灯、爆闪、双按、长按锁存，AP 下不补按键）
    if(!isStalkCar&&!blinkerBusy&&s.vcleftMux1.valid&&lightingAgeOkPure(now,s.vcleftMux1.ms,1500u)){
      const bool vcWantOn=bodyStrobeActive?bodyStrobeLevel:s.ext.latchedHighBeam;
      const bool vcActive=bodyStrobeActive||s.ext.latchedHighBeam;
      const bool vcRelease=(!vcActive&&s.vcleft3c2Sent);
      const bool vcFlipped=(vcActive&&(vcWantOn!=s.lastVcleftPullSent||!s.vcleft3c2Sent));
      if((vcActive||vcRelease)&&(vcFlipped||uint32_t(now-s.lastVcleftAttempt)>=20u)){
        sendVcleft=true;vcleftOut.can_id=LIGHTING_ID_VCLEFT_SWITCH;vcleftOut.can_dlc=8;
        memcpy(vcleftOut.data,s.vcleftMux1.data,8);
        vcleftOut.data[LIGHTING_3C2_D5]=(uint8_t)((vcleftOut.data[LIGHTING_3C2_D5]&LIGHTING_3C2_HIGH_BEAM_CLEAR_MASK)|
            (vcWantOn?LIGHTING_3C2_HIGH_BEAM_SET:0x00u));
        if(lightingLowBeamFollowStrobe&&bodyStrobeActive&&vcWantOn){
          vcleftOut.data[LIGHTING_3C2_D6]=(uint8_t)(vcleftOut.data[LIGHTING_3C2_D6]|LIGHTING_3C2_BOTH_LAMPS_MASK);
        }
        vcleftNextSent=vcActive;vcleftNextPull=vcWantOn;s.lastVcleftAttempt=now;
      }
    }

    // B3) 0x3C2 VCLEFT_switchStatus MUX0 Byte 0 Bit 2 脉冲喇叭注入（长按 1 秒启动，松手停止）
    if(s.hornPulseTestUntilMs!=0u&&(int32_t)(now-s.hornPulseTestUntilMs)>=0){
      s.hornPulseTestUntilMs=0u;
      if(s.hornPulse.active){s.hornPulse.active=false;s.hornPulse.level=false;s.hornPulse.activeStartMs=0u;s.hornPulse.releaseNeeded=true;}
    }
    const bool hornWasPressed=s.hornPulse.pressed;
    const bool hornPulseLevel=lightingHornPulseStepPure(s.hornPulse,lightingHornPulse||s.hornPulseTestUntilMs!=0u,now);
    const bool hornPulseActive=s.hornPulse.active;
    lightingHornDiagStepPure(lightingHornDiag,hornWasPressed,s.hornPulse.pressed,hornPulseActive);
    if(hornPulseActive&&!(s.vcleftMux0.valid&&lightingAgeOkPure(now,s.vcleftMux0.ms,1500u)))lightingHornDiag.blockedStale++;
    const bool hornPulseRelease=(!hornPulseActive&&(s.hornPulse.releaseNeeded||s.vcleftMux0Sent));
    if(s.vcleftMux0.valid&&lightingAgeOkPure(now,s.vcleftMux0.ms,1500u)&&(hornPulseActive||hornPulseRelease)){
      const bool wantHornOn=hornPulseActive?hornPulseLevel:false;
      const bool hornFlipped=(hornPulseActive&&(wantHornOn!=s.lastVcleftMux0Level||!s.vcleftMux0Sent));
      // 驾驶员正按住喇叭时车端每帧都带喇叭位：「响」相位不用补发（车端帧本身就在响），
      // 「停」相位只紧跟车端帧补发清零帧，不做 20 ms 周期重发——否则我们的清零帧与
      // 车端松手帧内容相同，会被回显过滤误吞，导致松手后还在脉冲。
      const bool carHolding=(s.vcleftMux0.data[0]&LIGHTING_3C2_HORN_MASK)!=0u;
      const bool hornFollow=hornPulseActive&&!wantHornOn&&s.hornFollowPending;
      const bool periodicDue=!carHolding&&uint32_t(now-s.lastVcleftMux0Attempt)>=20u;
      s.hornFollowPending=false;
      if(hornFlipped||hornPulseRelease||hornFollow||periodicDue){
        sendVcleftMux0=true;vcleftMux0Out.can_id=LIGHTING_ID_VCLEFT_SWITCH;
        vcleftMux0Out.can_dlc=8;
        memcpy(vcleftMux0Out.data,s.vcleftMux0.data,8);
        vcleftMux0Out.data[0]=wantHornOn
          ?(uint8_t)(vcleftMux0Out.data[0]|LIGHTING_3C2_HORN_MASK)
          :(uint8_t)(vcleftMux0Out.data[0]&~LIGHTING_3C2_HORN_MASK);
        vcleftMux0NextSent=hornPulseActive;vcleftMux0NextLevel=wantHornOn;vcleftMux0RelStep=hornPulseRelease;
        s.lastVcleftMux0Attempt=now;
      }
    }else if(s.vcleftMux0.valid&&lightingAgeOkPure(now,s.vcleftMux0.ms,1500u)&&s.hazardBtnShotsLeft>0u){
      // B3-b) 跟帧单发 1 帧车顶双闪按键（0x3C2 MUX0 Byte0 Bit3 = 0x08），独占下个原车 0x00 前的 ~35ms 窗口
      const bool followReady=s.hazardBtnFollowPending||((uint32_t)(now-s.vcleftMux0.ms)<=15u);
      if(followReady){
        sendVcleftMux0=true;vcleftMux0Out.can_id=LIGHTING_ID_VCLEFT_SWITCH;
        vcleftMux0Out.can_dlc=8;
        memcpy(vcleftMux0Out.data,s.vcleftMux0.data,8);
        vcleftMux0Out.data[0]=(uint8_t)(vcleftMux0Out.data[0]|LIGHTING_3C2_HAZARD_BTN_MASK);
        vcleftMux0HazardStep=true;
        s.hazardBtnFollowPending=false;
        s.lastVcleftMux0Attempt=now;
      }
    }

    // C) 0x273 前后雾灯融合随动通路（后雾灯领航 + 倒车后雾灯 + 转向辅助前雾灯）
    if(s.vcCtrl.valid&&s.vcCtrlBodySeen&&lightingAgeOkPure(now,s.vcCtrl.ms,1500u)){
      const bool revRaw=lightingReverseRearFog&&gearMs!=0u&&lightingAgeOkPure(now,gearMs,1000u)&&gear==TESLA_GEAR_R;
      if(revRaw){
        uint32_t hold=now+250u;
        s.rearFogRevHoldUntilMs=hold?hold:1u;
      }else if(s.rearFogRevHoldUntilMs!=0u&&(int32_t)(now-s.rearFogRevHoldUntilMs)>=0){
        s.rearFogRevHoldUntilMs=0u;
      }
      const bool reverseDemand=lightingReverseRearFog&&s.rearFogRevHoldUntilMs!=0u;
      const bool steadyDemand=reverseDemand||(ap&&lightingPilotMode==3u);
      const bool pulseDemand=ap&&lightingPilotMode==2u;
      const bool stockRearOn=(s.vcCtrl.data[LIGHTING_273_D2]&LIGHTING_273_REAR_FOG_MASK)!=0u;
      const bool fogFbFresh=lightingAgeOkPure(now,s.rearFogLampMs,1500u);
      bool send273=false;
      const bool continuousBurst=(lightingPilotMode==4u&&s.rearFogContinuousActive);
      if(s.rearFogBurstEdges>0u||continuousBurst){
        s.rearFogUiZeroPending=false;
        if(s.lastRearFogEdgeMs==0u||uint32_t(now-s.lastRearFogEdgeMs)>=LIGHTING_REAR_FOG_HALF_PERIOD_MS){
          wantRearFogOn=continuousBurst?(s.lastRearFogEdgeMs==0u?!s.rearFogBurstLevel:!s.rearFogBurstLevel):((s.rearFogBurstEdges%2u)==0u);
          send273=true;isBurstEdge=true;
        }else if(uint32_t(now-s.lastRearFogAttempt)>=40u){
          wantRearFogOn=s.rearFogBurstLevel;
          send273=true;
        }
      }else if(steadyDemand){
        if(s.rearFogFollowPending){
          s.rearFogFollowPending=false;
          const bool stockOn=(s.vcCtrl.data[LIGHTING_273_D2]&LIGHTING_273_REAR_FOG_MASK)!=0u;
          const bool confirmedOn=fogFbFresh&&s.rearFogLampOn&&!s.rearFogUiZeroPending;
          if(!stockOn&&!confirmedOn){
            wantRearFogOn=true;s.rearFogUiZeroPending=false;send273=true;
          }
        }else{
          s.rearFogUiZeroPending=false;
        }
      }else if(pulseDemand&&!stockRearOn){
        s.rearFogUiZeroPending=false;s.rearFogWeAsserted=false;
        s.rearFogFollowPending=false;
        wantRearFogOn=(now%1000u)<450u;
        if(wantRearFogOn!=s.rearFogAsserted||uint32_t(now-s.lastRearFogAttempt)>=40u){
          send273=true;
        }
      }else if(s.rearFogWeAsserted||s.rearFogAsserted){
        // Release immediately on AP exit, timeout or UI off even if the ON
        // request consumed the last stock frame. Never cancel a stock request.
        s.rearFogUiZeroPending=false;
        if(stockRearOn){
          s.rearFogWeAsserted=s.rearFogAsserted=false;
          s.rearFogTurnOffTries=0u;
        }else if(s.rearFogAsserted||s.rearFogFollowPending){
          s.rearFogFollowPending=false;
          if(s.rearFogAsserted||(fogFbFresh&&s.rearFogLampOn&&s.rearFogTurnOffTries<3u)){
            wantRearFogOn=false;send273=true;fogHoldOffStep=true;
          }else{
            s.rearFogWeAsserted=false;
            s.rearFogTurnOffTries=0u;
          }
        }
      }
      touchRearFog=send273;

      // 转向辅助照明 & 前雾灯手动开关 & 前雾灯跟随爆闪（0x273 d0 bit3）
      bool fogFollowActive=false,fogFollowLevel=false;
      if(lightingFrontFogFollowStrobe){
        if(s.hs2.armed){fogFollowActive=true;fogFollowLevel=hs2Level;}
        else if(extHoldStrobe){fogFollowActive=true;fogFollowLevel=s.ext.holdStrobePull;}
        else if(extDoubleBurst){fogFollowActive=true;fogFollowLevel=s.ext.doubleBurstPull;}
        else if(hornActiveNow){fogFollowActive=true;fogFollowLevel=hornPullLevel;}
      }
      const bool notParked=gearMs!=0u&&lightingAgeOkPure(now,gearMs,1000u)&&(gear==TESLA_GEAR_D||gear==TESLA_GEAR_R||gear==TESLA_GEAR_N);
      const bool steerFresh=bodySnap.valid129&&lightingAgeOkPure(now,bodySnap.last129Ms,1000u);
      const bool turn3F5=bodySnap.valid3F5&&lightingAgeOkPure(now,bodySnap.last3F5Ms,1000u)&&(bodySnap.turnLeftOn||bodySnap.turnRightOn)&&!bodySnap.hazardOn;
      const bool cornerDemand=lightingCorneringWantPure(s.cornering,lightingCorneringFog,blinkerBusy||turn3F5,bodySnap.steeringDeciDeg,steerFresh,notParked,speedValid?speed:0);
      const bool frontFogSteadyDemand=lightingFrontFogManual||cornerDemand;
      const bool frontFogFbFresh=lightingAgeOkPure(now,s.cornering.lampMs,1500u);
      if(fogFollowActive){
        if((fogFollowLevel!=s.frontFogStrobeAsserted&&uint32_t(now-s.lastRearFogAttempt)>=10u)||
           (!s.frontFogStrobeSent&&uint32_t(now-s.lastRearFogAttempt)>=10u)||
           uint32_t(now-s.lastRearFogAttempt)>=40u){
          wantFrontFogOn=fogFollowLevel;touchFrontFog=true;send273=true;frontFogStrobeStep=true;
        }
      }else if(s.frontFogStrobeSent){
        if(uint32_t(now-s.lastRearFogAttempt)>=10u){
          wantFrontFogOn=frontFogSteadyDemand;touchFrontFog=true;send273=true;frontFogStrobeRelease=true;
        }
      }else if(frontFogSteadyDemand){
        s.cornering.holdOffLeft=0u;
        if(s.corneringFollowPending){
          s.corneringFollowPending=false;
          const bool stockOn=(s.vcCtrl.data[LIGHTING_273_D0]&LIGHTING_273_FRONT_FOG_MASK)!=0u;
          const bool confirmedOn=frontFogFbFresh&&s.cornering.lampOn;
          if(!stockOn&&!confirmedOn){wantFrontFogOn=true;touchFrontFog=true;send273=true;}
        }
      }else if(s.cornering.weAsserted||s.corneringAsserted||s.cornering.holdOffLeft>0u){
        if(s.cornering.levelHold){
          if(s.cornering.holdOffLeft==0u)s.cornering.holdOffLeft=2u;
          wantFrontFogOn=false;
          if(s.corneringFollowPending){s.corneringFollowPending=false;touchFrontFog=true;send273=true;cornerHoldOffStep=true;}
        }else if(s.corneringFollowPending){
          s.corneringFollowPending=false;
          const bool stockOn=(s.vcCtrl.data[LIGHTING_273_D0]&LIGHTING_273_FRONT_FOG_MASK)!=0u;
          const bool stillOn=frontFogFbFresh&&s.cornering.lampOn;
          if(stockOn||stillOn){
            if(s.cornering.turnOffTries<3u){wantFrontFogOn=false;touchFrontFog=true;send273=true;s.cornering.turnOffTries++;}
            else{s.cornering.weAsserted=false;s.corneringAsserted=false;s.cornering.turnOffTries=0u;}
          }else{s.cornering.weAsserted=false;s.corneringAsserted=false;s.cornering.turnOffTries=0u;}
        }else if(frontFogFbFresh&&!s.cornering.lampOn){
          s.cornering.weAsserted=false;s.corneringAsserted=false;s.cornering.turnOffTries=0u;
        }
      }

      if(send273){
        sendFog=true;
        fogOut.can_id=LIGHTING_ID_VEHICLE_CONTROL;fogOut.can_dlc=s.vcCtrl.dlc>=3u?s.vcCtrl.dlc:8u;
        memcpy(fogOut.data,s.vcCtrl.data,8);
        if(touchRearFog){
          fogOut.data[LIGHTING_273_D2]=wantRearFogOn
            ?(uint8_t)(fogOut.data[LIGHTING_273_D2]|LIGHTING_273_REAR_FOG_MASK)
            :(uint8_t)(fogOut.data[LIGHTING_273_D2]&~LIGHTING_273_REAR_FOG_MASK);
        }
        if(touchFrontFog){
          fogOut.data[LIGHTING_273_D0]=wantFrontFogOn
            ?(uint8_t)(fogOut.data[LIGHTING_273_D0]|LIGHTING_273_FRONT_FOG_MASK)
            :(uint8_t)(fogOut.data[LIGHTING_273_D0]&~LIGHTING_273_FRONT_FOG_MASK);
        }
        s.lastRearFogAttempt=now;
      }
    }
  }
  portEXIT_CRITICAL(&lightingSettingsMux);
  if(toggleTempEapReq){
    lightingApplyEapRuntime(toggleTempEapTarget,now,false);
  }
  if(replayTurnDir!=0u){
    (void)P4_LIGHTING_REPLAY_TURN(replayTurnDir,now);
  }
  if(sendBody){
    const esp_err_t result=p4CanSendFrame(&bodyOut);
    portENTER_CRITICAL(&lightingSettingsMux);
    if(result==ESP_OK){
      lightingTxOk++;
      s.body.counter=bodyCounter;s.body.sent=true;s.body.sentMs=now;memcpy(s.body.last,bodyOut.data,8);
      s.dynSent=requested;s.autoHazardSent=autoHazardWant;s.horn3e9Sent=horn3e9Next;s.extBody3e9Sent=extBodyNext;
    }else lightingTxFail++;
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
  if(sendVcleft){
    const esp_err_t result=p4CanSendFrame(&vcleftOut);
    portENTER_CRITICAL(&lightingSettingsMux);
    if(result==ESP_OK){
      lightingTxOk++;
      s.vcleftMux1.sent=true;s.vcleftMux1.sentMs=now;memcpy(s.vcleftMux1.last,vcleftOut.data,8);
      s.vcleft3c2Sent=vcleftNextSent;s.lastVcleftPullSent=vcleftNextPull;
    }else lightingTxFail++;
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
  if(sendVcleftMux0){
    const esp_err_t result=p4CanSendFrame(&vcleftMux0Out);
    portENTER_CRITICAL(&lightingSettingsMux);
    if(result==ESP_OK){
      lightingTxOk++;
      s.vcleftMux0.sent=true;s.vcleftMux0.sentMs=now;memcpy(s.vcleftMux0.last,vcleftMux0Out.data,8);
      s.vcleftMux0EchoPending=true;
      if(vcleftMux0HazardStep){
        if(s.hazardBtnShotsLeft>0u)s.hazardBtnShotsLeft--;
        s.hazardBtnToggleCount++;
      }else{
        s.vcleftMux0Sent=vcleftMux0NextSent;s.lastVcleftMux0Level=vcleftMux0NextLevel;
        if(vcleftMux0RelStep)s.hornPulse.releaseNeeded=false;
        lightingHornDiag.txOk++;
      }
    }else{lightingTxFail++;if(!vcleftMux0HazardStep)lightingHornDiag.txFail++;}
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
  if(sendStalk){
    const esp_err_t result=p4CanSendFrame(&stalkOut);
    portENTER_CRITICAL(&lightingSettingsMux);
    if(result==ESP_OK){
      lightingTxOk++;
      s.stalk.counter=stalkCounter;s.stalk.sent=true;s.stalk.sentMs=now;memcpy(s.stalk.last,stalkOut.data,stalkOut.can_dlc);
      s.lastStalkSentIdle=((stalkOut.data[1]>>4)&3u)==LIGHTING_249_HIGH_BEAM_IDLE;
      memcpy(s.stalkEchoRing[s.stalkEchoHead],stalkOut.data,4);
      s.stalkEchoMs[s.stalkEchoHead]=now?now:1u;
      s.stalkEchoHead=(uint8_t)((s.stalkEchoHead+1u)%6u);
      if(stalkTarget==STALK_AP1)lightingAp1PushSentPure(s.train);
      else if(stalkTarget==STALK_STROBE_REL)s.strobeReleaseNeeded=false;
      else if(stalkTarget==STALK_HORN_REL)s.horn.releaseNeeded=false;
      else if(stalkTarget==STALK_EXT_REL){s.ext.releaseNeeded=false;s.extStalk249Sent=false;}
    }else lightingTxFail++;
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
  if(sendFog){
    const esp_err_t result=p4CanSendFrame(&fogOut);
    portENTER_CRITICAL(&lightingSettingsMux);
    if(result==ESP_OK){
      lightingTxOk++;
      s.vcCtrl.sent=true;s.vcCtrl.sentMs=now;memcpy(s.vcCtrl.last,fogOut.data,8);
      if(touchRearFog)s.rearFogAsserted=wantRearFogOn;
      if(touchFrontFog){
        if(frontFogStrobeStep){
          s.frontFogStrobeSent=true;
          s.frontFogStrobeAsserted=wantFrontFogOn;
        }else if(frontFogStrobeRelease){
          s.frontFogStrobeSent=false;
          s.frontFogStrobeAsserted=false;
          s.corneringAsserted=wantFrontFogOn;
          if(wantFrontFogOn){s.cornering.weAsserted=true;}
        }else{
          s.corneringAsserted=wantFrontFogOn;
          if(cornerHoldOffStep){
            if(s.cornering.holdOffLeft>0u)s.cornering.holdOffLeft--;
            if(s.cornering.holdOffLeft==0u){s.cornering.weAsserted=false;s.corneringAsserted=false;}
          }else if(wantFrontFogOn){
            s.cornering.weAsserted=true;
          }
        }
      }
      if(isBurstEdge){
        if(s.rearFogBurstEdges>0u)s.rearFogBurstEdges--;
        s.rearFogBurstLevel=wantRearFogOn;
        s.lastRearFogEdgeMs=now;
      }else if(fogHoldOffStep){
        ++s.rearFogTurnOffTries;
        s.rearFogWeAsserted=s.rearFogTurnOffTries<3u;
      }else if(touchRearFog&&wantRearFogOn){
        s.rearFogWeAsserted=true;
        s.rearFogTurnOffTries=0u;
      }
    }else lightingTxFail++;
    portEXIT_CRITICAL(&lightingSettingsMux);
  }
  xSemaphoreGive(canTxBarrierMutex);
  // 右顶灯「每次上电自动」必须在释放 canTxBarrierMutex 之后执行：
  // lightingSetEapMode → serviceSettingsSetRestore 会再取同一把（非递归）锁，持锁调用必然超时失败。
  if(togglePersistEapReq){
    const bool persistOn=(lightingCurrentEapMode()!=EAP_MODE_PERSISTENT);
    if(lightingSetEapMode(persistOn?EAP_MODE_PERSISTENT:EAP_MODE_OFF,false)){
      portENTER_CRITICAL(&lightingSettingsMux);
      lightingMapLightEapStartAckPure(lightingState.mapEap,persistOn,now);
      portEXIT_CRITICAL(&lightingSettingsMux);
    }
  }
}
static void lightingTask(void*){for(;;){lightingService();
#ifdef DRIVE_EXTRA_RUNTIME_READY
  driveExtraStepDragFromTelemetry(millis());
#endif
  vTaskDelay(pdMS_TO_TICKS(5));}}

// Host integration: blink A lets the 0x249 route yield while strobe/AP owns it.
static bool lightingStrobeOwns249(){
  portENTER_CRITICAL(&lightingSettingsMux);
  const bool owned=lightingState.hs2.armed||lightingState.strobeReleaseNeeded||
                   lightingState.ext.holdStrobeActive||lightingState.ext.doubleBurstEdgesLeft>0u||
                   lightingState.ext.releaseNeeded;
  portEXIT_CRITICAL(&lightingSettingsMux);
  return owned;
}
