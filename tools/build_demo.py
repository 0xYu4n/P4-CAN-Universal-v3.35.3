#!/usr/bin/env python3
"""Generate offline interactive preview dashboard_demo.html from dashboard_source.html."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "dashboard_source.html"
OUT = ROOT / "dashboard_demo.html"

DEMO_STYLE = """<style id="demo-controls-style">#t2PreviewControls{position:fixed;z-index:70;top:70px;left:calc(50% + 274px);width:230px;padding:18px;border:1px solid #d8d8d6;border-radius:22px;background:#f8f8f6;color:#222226;box-shadow:0 14px 32px rgba(0,0,0,.09);font-family:-apple-system,BlinkMacSystemFont,"SF Pro Text",system-ui,sans-serif}
#t2PreviewControls *{box-sizing:border-box}
#t2PreviewControls .previewControlsEyebrow{font-size:10px;font-weight:700;letter-spacing:.13em;color:#66666b}
#t2PreviewControls .previewControlsTitle{margin:5px 0 18px;font-size:19px;font-weight:650;letter-spacing:-.025em}
#t2PreviewControls .previewControlsLabel{display:block;margin:15px 0 7px;font-size:11px;font-weight:650;color:#55555b}
#t2PreviewControls :is(.previewApChoices,.previewModelChoices,.previewTurnChoices){display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:5px}
#t2PreviewControls .previewApChoices{grid-template-columns:repeat(3,minmax(0,1fr))}
#t2PreviewControls :is(.previewApChoices,.previewModelChoices,.previewTurnChoices) button{min-width:0;min-height:36px;padding:5px 6px;border:1px solid #d4d4d3;border-radius:11px;background:transparent;color:#333338;font-size:10px;font-weight:650;line-height:1.1;cursor:pointer;transition:background .2s,color .2s,transform .2s}
#t2PreviewControls .previewApChoices button{font-size:9px}
#t2PreviewControls :is(.previewApChoices,.previewModelChoices,.previewTurnChoices) button:active{transform:scale(.96)}
#t2PreviewControls :is(.previewApChoices,.previewModelChoices,.previewTurnChoices) button[aria-pressed="true"]{border-color:#222226;background:#222226;color:#fff}
#t2PreviewControls button[hidden],#t2PreviewControls #previewTurnWrap[hidden]{display:none}
#t2PreviewControls .previewControlsNote{margin:16px 0 0;font-size:10px;line-height:1.4;color:#66666b}
#t2PreviewControls button:focus-visible{outline:2px solid #2256d6;outline-offset:2px}
html[data-theme="dark"] #t2PreviewControls{border-color:#44444c;background:#242429;color:#f0f0f2;box-shadow:0 14px 32px rgba(0,0,0,.3)}
html[data-theme="dark"] #t2PreviewControls :is(.previewControlsEyebrow,.previewControlsLabel,.previewControlsNote){color:#aaaab2}
html[data-theme="dark"] #t2PreviewControls :is(.previewApChoices,.previewModelChoices,.previewTurnChoices) button{border-color:#505058;color:#e8e8ee}
html[data-theme="dark"] #t2PreviewControls :is(.previewApChoices,.previewModelChoices,.previewTurnChoices) button[aria-pressed="true"]{border-color:#e8e8ee;background:#e8e8ee;color:#1c1c21}
@media(max-width:1010px){#t2PreviewControls{position:relative;top:auto;left:auto;width:min(520px,calc(100% - 24px));margin:62px auto 12px;padding:14px 16px}#t2PreviewControls .previewControlsTitle{margin-bottom:10px}#t2PreviewControls .previewControlsLabel{margin-top:10px}}
#t2PreviewControls summary{cursor:pointer;font-size:12px;font-weight:650}#t2PreviewControls[open] summary{margin-bottom:16px}
</style>"""

DEMO_SCRIPT = """<script id="demo-api">(()=>{
  window.__p4Simulation=true;
  const send=value=>Promise.resolve(new Response(JSON.stringify(value),{status:200,headers:{'Content-Type':'application/json'}}));
  const query=new URLSearchParams(location.search),requestedModel=Number(query.get('previewModel'));
  const model=[1,2,3,4,5].includes(requestedModel)?requestedModel:3;
  const topology=model===1?1:2;
  const turn=topology===3?0:model===4&&Number(query.get('previewTurn'))!==1?2:1;
  let ap=['OFF','AUTOSTEER','NOA'].includes(query.get('previewAp'))?query.get('previewAp'):'OFF';
  let dasState={OFF:0,AUTOSTEER:3,NOA:5}[ap],apActive=ap!=='OFF',noaActive=ap==='NOA';
  const topologyName='BODY + CHASSIS + PARTY';
  const canA=model===1?'PARTY':'BODY',canB=model===1?'BODY':'CHASSIS';
  const nagTorqueSupported=topology!==2,nagTsl9Supported=topology!==3,nagSupported=nagTorqueSupported||nagTsl9Supported,advancedEapSupported=topology!==3,pedalMapSupported=topology!==3;
  window.__t2PreviewState={model,topology,turn,ap};
  const driverMonitoring={enabled:true,supported:true,active:apActive};
  const visionControl={requestDisabled:false,bus:0,supported:true,bodySupported:model!==1&&topology===2,busSupported:true,busSelectorVisible:model!==1,labEnabled:true,apActive,apFresh:true,stockValid:true,stockBit:1,rxAgeMs:24,rxCount:1240,gateOpen:false,txOk:0,txFail:0,state:'OFF'};
  const country={countrySupported:true,countryMode:0,mapMode:0,countryGateOpen:false};
  const nag={enabled:false,ignoreApState:false,method:nagTorqueSupported?0:1,tsl9Sequence:0,pauseAtZeroSpeed:false,mode:7,humanVariant:1,hoRatePct:50,burstMs:300,pauseMs:2000,targetId:0x488,apStateId:0x399,steeringId:0x370,torque:[]};
  const nagStats={torque:0.03,ho:0,injNm:apActive?-0.22:0,injHo:apActive?1:0,rx:90222,txOk:89687,txFail:0,lastTxAgeMs:apActive?15:13900,maxTxGapMs:40,apActive,canAState:1,dasStateValid:true,dasState,dasAgeMs:15,sessionTxOk:18697,lastSkip:'NONE',lastSkipAgeMs:999999,vehicleSpeedValid:true,vehicleSpeedKph:71.2,vehicleSpeedFresh:true,stoppedGate:false,stopCarrierActive:false,humanPhase:apActive?'PEAK':'WAIT',humanMotion:'DRIVING',humanEventType:'HUMAN',humanEventCount:31,humanDirection:-1,humanOutputNm:apActive?-0.22:0,humanCarrier:false,humanSessionAgeMs:18500};
  const scroll={supported:true,routeName:topology===2?'BODY':canB,enabled:false,nagTsl9Selected:nag.enabled&&nag.method===1,sequenceName:nag.enabled&&nag.method===1?'V8.2 +1 / 0 / -1 / 0':'UP / DOWN',intervalSeconds:30,visualRepeatSeconds:2,visualWarningActive:false,visualWarningEpoch:0,warningRemainingMs:0,mux1Rx:1240,physicalDeferrals:0,txUpOk:0,txDownOk:0,txFail:0,lastTxAgeMs:999999,lastTxValue:0};
  const profile={ok:true,nvsError:false,preheatSupported:true,canBusCount:3,setupMode:false,migrationNotice:false,profile:model,topology,turn,topologyName,canA,canB,nagSupported,nagTorqueSupported,nagTsl9Supported,advancedEapSupported,euUnlockSupported:true,pedalMapSupported,apDriveProfileSupported:pedalMapSupported};
  const features={preheatSupported:true,preheat:false,lab:true,s3xy:true,doorCancel:false,bannedSupported:![1,6].includes(model),banned:false,tlsscRestoreSupported:![1,6].includes(model),tlsscRestore:false,pedalMapSupported,apDriveProfileSupported:pedalMapSupported,apDriveProfile:false,apDriveProfileRegenRaw:10};
  const s3xy={bluetoothEnabled:true,bleInitialized:true,autoEnabled:true,pairedCount:1,connectedCount:1,maxDevices:3,devices:[{id:1,name:'Driver Button',address:'AA:BB:CC:DD:EE:FF',state:'READY',connected:true,secure:true,subscribed:true,autoConnect:true,rssi:-48,notifyCount:27,singleAction:'left_blinker',doubleAction:'right_blinker',longAction:'noa_cancel'}],ulcTxOk:0,ulcTxFail:0,ulcAccepted:0,ulcBlocked:0,ulcLastDir:0};
  const r79={fixedPolicy:true,txState:apActive?'ACTIVE':'SUSPENDED',txReason:apActive?'AP engaged':'AP OFF',gearName:'D',dasStateValid:true,dasState,txOk:42118,txFail:0,lastTxValid:true,lastTxAgeMs:apActive?12:13900,transport:'CAN B · '+canB,periodic:'20 Hz',smartMode:1,bit18Mode:1,bit18ModeName:'FORCE 0',runtimeState:apActive?'ACTIVE':'SUSPENDED',stockTemplateValid:true,stockMux1Rx:90222,fastAttempts:42118,fastTxOk:42118,fastTxFail:0,periodicTxOk:48069,periodicTxFail:0,quietArm:12,quietFire:12,quietGuardSkip:0};
  const gauge={ok:true,soc:78.5,rangeKm:392,odometerKm:24810,packV:378.4,packA:-14.2,powerKw:-5.37,packTempC:24.5,cellDeltaMv:10,bodyValid:true,flOpen:false,frOpen:false,rlOpen:false,rrOpen:false,frunkOpen:false,trunkOpen:false,chargePortOpen:false,mirrorsFolded:false,lowBeamOn:true,highBeamOn:false,frontFogOn:false,hazardOn:false,steeringDeciDeg:0};
  const canTraffic={can1State:1,can1Ready:true,can1TrafficSeen:true,can1TrafficOnline:true,can1TrafficAgeMs:8,can2State:1,can2Ready:true,can2TrafficSeen:true,can2TrafficOnline:true,can2TrafficAgeMs:12,can3State:1,can3Ready:true,can3TrafficSeen:true,can3TrafficOnline:true,can3TrafficAgeMs:16,mcpTrafficSeen:true,mcpTrafficOnline:true,mcpTrafficAgeMs:18,twaiTrafficSeen:true,twaiTrafficOnline:true,twaiTrafficAgeMs:22};
  const homeFast={nag:{torque:.03,apActive,canAState:1},blink:{dasState,dasStateValid:true,displayState:dasState,displayStateValid:true,canReinitializing:false,enabled:true,noaSessionStateName:noaActive?'READY':'INACTIVE'},summon:{canState:1,canStateName:'RUNNING'},cantraffic:canTraffic,r79,gauge};
  const homeSlow={blink:{enabled:true,delayMs:300},summon:{tlssc:false},s3xy,r79,lab3f8:{alcMode:0}};
  const awayPark={ok:true,demo:true,supported:true,canEnable:true,enabled:false,phase:'off',stockFresh:true,txOk:0,request:0};
  let awayParkExpires=0;
  const lighting={ok:true,bodyTxSupported:model!==1,stalkSupported:turn===1,running:false,apActive,apForcedHighBeam:false,strobeGesture:false,stalklessGesture:false,doubleFlashCount:0,strobeActive:false,lowBeamFollow:false,frontFogFollow:false,frontFogManual:false,corneringFog:false,hornFlash:false,hornPulse:false,doorHazard:false,turnHazardMode:0,reverseHazard:false,hardBrakeHazard:false,eapMode:0,reverseRearFog:false,dynamicBrakeMode:0,pilotMode:0,txOk:0,txFail:0};
  const canGpio={ok:true,custom:false,bus1Tx:4,bus1Rx:5,bus2Tx:26,bus2Rx:27,bus3Tx:2,bus3Rx:3,defaults:{bus1Tx:4,bus1Rx:5,bus2Tx:26,bus2Rx:27,bus3Tx:2,bus3Rx:3},scan:{running:false,done:false,pairs:[]}};
  const uplink={ok:true,enabled:false,haveCfg:false,ssid:'',connected:false,napt:false,ip:'',rssi:0,attempts:0,failStreak:0,retryMs:300000,parked:true,autoRetry:false,driveBlocked:false,settleLeftMs:0,upSec:0,stations:1,error:''};
  const sysStats={fwVersion:'v3.35.3-c20 (demo)',chipModel:'ESP32-P4',cpuFreqMHz:400,cpuCores:2,uptimeS:3600,vehicleAwake:true,vehiclePowerOnS:3600,resetReason:'POWERON',rtcBootCount:1,networkState:'READY',hostedHostVersion:'2.12.13',wifiStarted:true,apStarted:true,wifiMode:2,apIp:'192.168.4.1',apClients:1,internalRamFreeBytes:207980,internalRamTotalBytes:453828,internalRamMinFreeBytes:105672,internalRamLargestBlockBytes:139252,psramTotalBytes:33554432,psramFreeBytes:29754732,psramLargestBlockBytes:29360116,stackCanA:6912,stackCanB:6724,stackCanSup:5704,stackWeb:5068,stackS3xy:6068,canHardReinit:0,canHardReinitFail:0,canLastHardDiagReasonName:'NONE',...canTraffic};
  for(let n=1;n<=3;n++)Object.assign(sysStats,{['can'+n+'Name']:['BODY','CHASSIS','PARTY'][n-1],['can'+n+'State']:1,['can'+n+'Ready']:true,['can'+n+'StatusSeen']:true,['can'+n+'StatusAgeMs']:35,['can'+n+'Controller']:n-1,['can'+n+'TxPin']:[4,26,2][n-1],['can'+n+'RxPin']:[5,27,3][n-1],['can'+n+'Bitrate']:500000,['can'+n+'Mode']:'NORMAL',['can'+n+'InitResult']:'ESP_OK',['can'+n+'RxCount']:n*100000,['can'+n+'RxPolls']:n*150000,['can'+n+'RxResult']:'ESP_ERR_TIMEOUT',['can'+n+'Tec']:0,['can'+n+'Rec']:0,['can'+n+'TxAccepted']:n*120,['can'+n+'TxRejected']:0,['can'+n+'BusErrors']:0,['can'+n+'ArbLost']:0,['can'+n+'DriverTxFailed']:0,['can'+n+'BusOffCount']:0,['can'+n+'Recoveries']:0,['can'+n+'RecoveryFailures']:0});

  window.__t2PreviewSetAp=next=>{
    if(!['OFF','AUTOSTEER','NOA'].includes(next))return;
    ap=next;dasState={OFF:0,AUTOSTEER:3,NOA:5}[ap];apActive=ap!=='OFF';noaActive=ap==='NOA';
    window.__t2PreviewState.ap=ap;
    Object.assign(nagStats,{apActive,dasState,injNm:apActive?-0.22:0,injHo:apActive?1:0,lastTxAgeMs:apActive?15:13900,humanPhase:apActive?'PEAK':'WAIT',humanOutputNm:apActive?-0.22:0});
    Object.assign(r79,{txState:apActive?'ACTIVE':'SUSPENDED',txReason:apActive?'AP engaged':'AP OFF',dasState,lastTxAgeMs:apActive?12:13900,runtimeState:apActive?'ACTIVE':'SUSPENDED'});
    driverMonitoring.active=driverMonitoring.enabled&&apActive;
    Object.assign(visionControl,{apActive,gateOpen:visionControl.requestDisabled&&apActive,state:!visionControl.requestDisabled?'OFF':apActive?'READY':'WAIT_AP'});
    lighting.apActive=apActive;
    homeFast.nag.apActive=apActive;
    Object.assign(homeFast.blink,{dasState,displayState:dasState,noaSessionStateName:noaActive?'READY':'INACTIVE'});
    fsdSettings.apBlocked=apActive;
    if(typeof fetchFsdSettings==='function')fetchFsdSettings();
  };

  const isa={enabled:false,supported:true,active:false};
  const continuous={enabled:false,method:model===3||model===5?1:2,supported:![1,6].includes(model),effectiveEnabled:false,state:'DISABLED',supportReason:'Simulated vehicle capabilities',blockedReason:'NONE',attempts:0,txOk:0,txFail:0};
  const fsd={ok:true,supported:![1,6].includes(model)&&[2,3].includes(topology),labEnabled:true,enableEcho:false,enableValue:1,enableOriginal:0,enableAgeMs:25,enableRx:1240,enableTxOk:0,enableTxFail:0,profileEcho:false,profileValue:1,profileOriginal:1,profileAgeMs:25,profileRx:1200,profileTxOk:0,profileTxFail:0,pauseOnAp:false,apBlocked:false};
  const ulc={autoLaneChangeEnabled:false,autoLaneChangeTargetBus:3,autoLaneChangeGateOpen:apActive,autoLaneChangeStockAValid:true,autoLaneChangeStockBValid:true,autoLaneChangeStockARaw:0,autoLaneChangeStockBRaw:0,ok:true,alcMode:0,lab3f8AlcMode:0,uiAutoLaneChangeEnabled:false,uiAutoLaneChangeBus:0,ulcNoConfirmEnabled:false,ulcNoConfirmTiming:0,ulcOffHighwayMode:255,ulcBlindMode:255,gateOpen:false,txOk:0,txFail:0};
  const summon={ok:true,tlssc:false,tlsscHighwayGateEnabled:false,tlsscBlockInNoa:false,tlsscInjectedActive:false,sessionActive:false,canState:1,canStateName:'RUNNING',gearState:1,gearRaw:1,gearName:'P',txOk:0,txFail:0,rx280:200,rx921:1000,rx1016:300,apActive};
  const blink={...homeFast.blink,enabled:true,delayMs:300,seen249:true,cksumSelfTest:true,realRaw:'40 A6 00 30 40 00 71 9E',visualDebugRx:1240,alcValid:true,alcState:8,activeTurn:0,behaviorType:0,autoRetryCount:0,visualFresh:true,visualAgeMs:20,autoRemainMs:0,autoRetryInMs:0,noaStabilizationSeconds:10,cancelPauseSeconds:20};
  const r79ap={ok:true,enabled:false,mode:0,delaySeconds:2,allowManualDriving:false};
  const savedKey='p4canDemoSimulationSettings';
  let saved={};try{saved=JSON.parse(localStorage.getItem(savedKey)||'{}')}catch(e){}
  const fsdSettings={ok:true,enabled:!!saved.fsd?.enabled,values:Number(saved.fsd?.values||0)&2,suspendDuringAp:!!saved.fsd?.suspendDuringAp,apBlocked:apActive,mux0Fresh:true,mux2Fresh:true,txOk:0,txFail:0};
  for(let i=0;i<8;i++)fsdSettings['stock'+i]=[0,0,1,1,0,0,0,1][i];
  const smartshift={ok:true,profileSupported:model!==1,executionEnabled:false,protocol:'AUTO',state:'DISABLED',reason:'Disabled',config:{requireSeatbelt:true,requireSteering:false,steeringFallback:false,parkSteeringFallback:false,maxSpeedKph:8,hardCutSpeedKph:10,speedBus:2,cooldownMs:200,parkConfirmDeg:15,driveReverseConfirmDeg:30,obstacleConfirmDeg:30,obstacleThresholdCm:60},prearm:{candidate:'NONE',source:'NONE'},templates:{v12:{ready:false},v13V14:{ready:false}},engine:{sends:0,confirmations:0,failures:0},...saved.smartshift};
  const serviceSettings={ok:true,canEnter:true,chinaRestore:!!saved.chinaRestore,restoreTxOk:0,restoreTxFail:0};
  const preheat={ok:true,enabled:true,supported:true,targetC:40,txOk:1200,txFail:0};
  const thermalDemoStart=Date.now();let thermalDemoMode='auto';
  window.__p4DemoThermalMode=value=>{if(['auto','bypass','ambient','series','parallel','off'].includes(value))thermalDemoMode=value;if(typeof fetchPreheat==='function')fetchPreheat();};
  function simulatedPreheat(){
    const seconds=(Date.now()-thermalDemoStart)/1000,wave=Math.sin(seconds/8),heating=preheat.enabled;
    const mode=!heating?'off':thermalDemoMode==='auto'?['bypass','series','parallel','ambient'][Math.floor(seconds/12)%4]:thermalDemoMode;
    const flowing=mode!=='off',pack=28+Math.sin(seconds/30)*1.2,power=heating&&flowing?7.2+wave*.4:0;
    Object.assign(preheat,{active:heating,batteryWarm:false,blocked:false,blockedReason:'NONE',evalAgeMs:20,targetReached:false,autoOffReason:'NONE',tripId:'0x082',packSeen:true,packTempMinC:pack-1.5,packTempMaxC:pack+1.8,packTempAvgC:pack,bmsSeen:true,bmsPreconditionAllowed:true,bmsHeatingWorthwhile:pack<preheat.targetC,heatingActive:power>0,statorFrontSeen:true,statorRearSeen:true,statorHeatFrontKw:power/2,statorHeatRearKw:power/2,statorHeatKw:power,statorFrontAgeMs:35,statorRearAgeMs:40,coolantSeen:true,coolantFlowLpm:flowing?8.5+wave*.6:0,ptAvgSeen:true,ptPackAvgC:pack,ptAvgAgeMs:40,ptMaxPackSeen:true,ptMaxPackC:pack+1.8,ptMaxPackAgeMs:50,ptAmbientSeen:true,ptAmbientC:12.5,ptAmbientAgeMs:100,ptCellTargetSeen:true,ptCellTargetC:preheat.targetC,ptCellTargetAgeMs:60,ptHpPowerSeen:true,ptHpPowerW:power*1000,ptHpPowerAgeMs:50,ptFlowReqSeen:true,ptFlowReqLpm:flowing?9:0,ptFlowReqAgeMs:80,ptPumpSeen:true,ptPumpRpm:flowing?Math.round(2800+wave*150):0,ptPumpAgeMs:40,ptHeatLimitSeen:true,ptHeatLimitKw:9,ptHeatLimitAgeMs:70,thVitalsAgeMs:30,thModeAgeMs:40,thSysAgeMs:50,thInletsAgeMs:80,thFlowsAgeMs:50,thPcsAgeMs:100,thInvFrontAgeMs:90,thInvRearAgeMs:90,thApAgeMs:120,thInfoAgeMs:100,thHeatPump:true,thValveMode:mode==='ambient'?3:mode==='parallel'?1:0,thHpReq:mode==='bypass'?2:1,thPumpBatRpm:flowing?Math.round(2400+wave*120):0,thPumpPtRpm:flowing?Math.round(2800+wave*150):0,thFanRpm:flowing?Math.round(700+wave*80):0,thPtInletC:flowing?46+wave*2:25,thBatInletC:flowing?38+wave:25,thFlowPtLpm:flowing?9.5+wave*.5:0,thFlowBatLpm:flowing?8.5+wave*.6:0,thDcdcC:42+wave,thChargerC:36+wave,thInvFrontC:power?58+wave*2:30,thInvRearC:power?56+wave*2:29,thApC:47+wave,thInfoC:43+wave,srcRaw:'AB 50 C8 13 FF 03 8E 14',lastTxRaw:heating?'AB 50 C8 13 FF 03 8E 14':'',maxTxGapMs:104,replyTx:32,carConflict:32,replyLatMaxMs:4,heatDrops:0,heatDropsNearCar:0,replyBreaker:false});
    if(heating)preheat.txOk=1200+Math.floor(seconds*10);
    return preheat;
  }
  function saveSimulation(){try{localStorage.setItem(savedKey,JSON.stringify({fsd:fsdSettings,smartshift,chinaRestore:serviceSettings.chinaRestore}))}catch(e){}}
  window.__t2DemoRequests=[];
  window.XMLHttpRequest=class{constructor(){this.upload={};}open(){}setRequestHeader(){}send(){throw new Error('Firmware upload is unavailable in the offline demo');}abort(){}};
  window.fetch=async(input,init={})=>{
    const raw=typeof input==='string'?input:input.url;
    const u=new URL(raw,location.href);const routePath=u.pathname.replace(/^\\/[A-Za-z]:/,'');
    window.__t2DemoRequests.push({path:routePath,query:u.search,method:init.method||'GET'});
    if(window.__t2DemoRequests.length>250)window.__t2DemoRequests.shift();
    const path=routePath,params=u.searchParams;
    const update=state=>{for(const [key,value] of params){state[key]=value==='true'?true:value==='false'?false:/^-?\\d+(\\.\\d+)?$/.test(value)?Number(value):value;}return state;};
    if(path==='/api/home/fast')return send({ok:true,fast:homeFast,gauge});
    if(path==='/api/feifan/gauge')return send(gauge);
    if(path.startsWith('/api/can/gpio')){update(canGpio);return send(canGpio);}
    if(path.startsWith('/api/wifi/uplink/')){
      if(path.endsWith('/scan'))return send({ok:true,scanning:false,networks:[{ssid:'Home-WiFi-5G',open:false,rssi:-54},{ssid:'Office-Net',open:false,rssi:-68}]});
      if(path.endsWith('/apply')){uplink.enabled=true;uplink.haveCfg=true;uplink.ssid=params.get('ssid')||'Home-WiFi';uplink.connected=true;uplink.napt=true;uplink.ip='192.168.1.88';}
      if(path.endsWith('/disable')){uplink.enabled=false;uplink.connected=false;uplink.napt=false;uplink.ip='';}
      return send(uplink);
    }
    if(path.startsWith('/api/smartshift/')){if(path.endsWith('/update')){for(const [key,value] of params){if(key==='enabled')smartshift.executionEnabled=value==='1';else if(key==='protocol')smartshift.protocol=value;else{const map={maxKph:'maxSpeedKph',hardCutKph:'hardCutSpeedKph',pDeg:'parkConfirmDeg',drDeg:'driveReverseConfirmDeg',obstacleDeg:'obstacleConfirmDeg',obstacleCm:'obstacleThresholdCm'};smartshift.config[map[key]||key]=['requireSeatbelt','requireSteering','steeringFallback','parkSteeringFallback'].includes(key)?value==='1':Number(value);}}smartshift.state=smartshift.executionEnabled?'IDLE':'DISABLED';smartshift.reason=smartshift.executionEnabled?'TemplateNotReady':'Disabled';saveSimulation();}return send(smartshift);}
    if(path.startsWith('/api/fsd/')){if(path.endsWith('/update')){fsdSettings.enabled=params.get('enabled')==='1';fsdSettings.values=Number(params.get('values'))&2;if(params.has('suspendDuringAp'))fsdSettings.suspendDuringAp=params.get('suspendDuringAp')==='1';saveSimulation();}fsdSettings.apBlocked=apActive;if(fsdSettings.enabled&&!(fsdSettings.suspendDuringAp&&apActive))fsdSettings.txOk++;return send(fsdSettings);}
    if(path.startsWith('/api/service-mode/')){if(path.endsWith('/restore')){serviceSettings.chinaRestore=params.get('enabled')==='1';saveSimulation();}if(serviceSettings.chinaRestore)serviceSettings.restoreTxOk++;return send(serviceSettings);}
    if(path.startsWith('/api/preheat/')){if(path.endsWith('/set')){update(preheat);if(params.has('enabled'))preheat.enabled=params.get('enabled')==='1';}return send(simulatedPreheat());}
    if(path==='/api/profile/select'){const url=new URL(location.href);url.searchParams.set('previewModel',params.get('profile'));url.searchParams.set('previewTopology',params.get('topology'));url.searchParams.set('previewTurn',params.get('turn'));setTimeout(()=>location.assign(url.href),200);return send({ok:true,rebooting:true});}
    if(path.startsWith('/api/features/')&&path!=='/api/features/status'){const key={'preheat':'preheat','lab':'lab','s3xy':'s3xy','banned':'banned','door-cancel':'doorCancel','ap-drive-profile':'apDriveProfile','tlssc-restore':'tlsscRestore'}[path.split('/').pop()];if(key&&params.has('enabled'))features[key]=params.get('enabled')==='1';if(params.has('regen'))features.apDriveProfileRegenRaw=Number(params.get('regen'));fsd.labEnabled=features.lab;if(!features.lab){fsd.enableEcho=fsd.profileEcho=fsd.pauseOnAp=false;}return send({...features,ok:true});}
    if(path==='/api/isa-suppression/config'){if(params.has('enabled'))isa.enabled=params.get('enabled')==='1';return send(isa);}
    if(path==='/api/continuous-ap/config'){update(continuous);if(params.has('enabled'))continuous.enabled=params.get('enabled')==='1';continuous.effectiveEnabled=continuous.enabled&&continuous.supported;continuous.state=continuous.effectiveEnabled?'WAITING':'DISABLED';return send(continuous);}
    if(path.startsWith('/api/lab/fsd/')){if(path.endsWith('/update')){const key=params.get('field');if(key==='pauseOnAp')fsd.pauseOnAp=params.get('enabled')==='1';else{fsd[key+'Echo']=params.get('enabled')==='1';fsd[key+'Value']=Number(params.get('value'));}}fsd.apBlocked=fsd.pauseOnAp&&apActive;return send(fsd);}
    if(path.startsWith('/api/away-park/')){
      if(path.endsWith('/config')){
        awayPark.enabled=params.get('enabled')==='1';
        awayPark.phase=awayPark.enabled?'armed':'off';awayPark.request=0;
        awayParkExpires=Date.now()+120000;
      }
      if(awayPark.enabled&&Date.now()>=awayParkExpires){awayPark.enabled=false;awayPark.phase='off';}
      if(path.endsWith('/begin')&&awayPark.phase==='armed'){awayPark.phase='begin';awayPark.request=12;awayPark.txOk++;}
      if(path.endsWith('/abort')&&awayPark.enabled){
        const sent=awayPark.phase==='begin';
        awayPark.phase=sent?'aborting':'off';awayPark.request=sent?7:0;awayPark.enabled=false;if(sent)awayPark.txOk++;
      }
      awayPark.enableRemainMs=awayPark.enabled?awayParkExpires-Date.now():0;
      awayPark.ready=awayPark.phase==='armed';awayPark.blockReason=awayPark.enabled?'':'disabled';
      return send(awayPark);
    }
    if(path.startsWith('/api/lighting/')){if(path.endsWith('/update')){for(const [k,v] of params){if(k in lighting)lighting[k]=['turnHazardMode','doubleFlashCount','dynamicBrakeMode','pilotMode','eapMode'].includes(k)?Number(v):v==='1';}}lighting.apActive=apActive;lighting.rearFogLampOn=apActive&&lighting.pilotMode===3;gauge.frontFogOn=lighting.frontFogManual;return send(lighting);}
    if(path.startsWith('/api/lab/service-mode/')){const supported=topology!==3,bus=topology===1?'CAN B':'CAN A';return send({ok:true,supported,available:supported&&features.lab,bus});}
    if(path.startsWith('/api/r79/ap-control/')){update(r79ap);for(const key of ['enabled','allowManualDriving'])if(params.has(key))r79ap[key]=params.get(key)==='1';return send(r79ap);}
    if(path.startsWith('/api/lab/auto-lane-change/')){{if(params.has('enabled'))ulc.autoLaneChangeEnabled=params.get('enabled')==='1';if(params.has('bus'))ulc.autoLaneChangeTargetBus=Number(params.get('bus'));}ulc.autoLaneChangeGateOpen=ulc.autoLaneChangeEnabled&&apActive;return send(ulc);}
    if(path.startsWith('/api/ulc/')){update(ulc);if(params.has('enabled'))ulc.uiAutoLaneChangeEnabled=params.get('enabled')==='1';if(params.has('confirm'))ulc.ulcNoConfirmEnabled=params.get('confirm')==='1';return send(ulc);}
    if(path==='/api/summon/stats')return send(summon);if(path==='/api/summon/tlssc-enable'){summon.tlssc=true;homeSlow.summon.tlssc=true;return send(summon);}if(path==='/api/summon/tlssc-disable'){summon.tlssc=false;homeSlow.summon.tlssc=false;return send(summon);}if(path==='/api/summon/tlssc-highway-gate'){summon.tlsscHighwayGateEnabled=params.get('enabled')==='1';return send(summon);}if(path==='/api/summon/tlssc-noa-block'){summon.tlsscBlockInNoa=params.get('enabled')==='1';return send(summon);}
    if(path.startsWith('/api/tlssc/')){if(path.endsWith('/enable'))summon.tlssc=true;if(path.endsWith('/disable'))summon.tlssc=false;if(params.has('enabled'))summon.tlssc=params.get('enabled')==='1';if(params.has('highway'))summon.tlsscHighwayGateEnabled=params.get('highway')==='1';if(params.has('noa'))summon.tlsscBlockInNoa=params.get('noa')==='1';homeSlow.summon.tlssc=summon.tlssc;return send({...summon,...r79});}
    if(path.startsWith('/api/blinkA/')){update(blink);if(path.endsWith('/enable'))blink.enabled=true;if(path.endsWith('/disable'))blink.enabled=false;homeFast.blink.enabled=blink.enabled;homeSlow.blink.enabled=blink.enabled;return send(blink);}
    if(path==='/api/country/update'){if(params.has('mode'))country.countryMode=Number(params.get('mode'));if(params.has('map'))country.mapMode=Number(params.get('map'));return send(country);}
    if(path==='/api/pedalmap/stats'||path==='/api/pedalmap/set')return send({ok:true,supported:pedalMapSupported,mode:Number(params.get('mode')||0),selectedMode:Number(params.get('mode')||0),activeMode:0,state:'STOCK',enabled:false});
    if(path.startsWith('/api/s3xy/device/action')){const device=s3xy.devices[Number(params.get('slot')||0)];if(device)device[params.get('gesture')+'Action']=params.get('action');return send({ok:true});}
    if(path.startsWith('/api/lab/driver-window/'))return send({ok:true,supported:model!==6&&topology===2,available:topology===2,pending:false,framesSent:0,requests:0,completed:0,txOk:0,txFail:0,blocked:0,availability:'READY',lastResult:'DEMO'});
    if(path==='/api/nag/h-profile/stats')return send({ok:true,config:{},presets:[],editable:true});
    if(path==='/api/ota/status')return send({ok:false,inProgress:false,error:'',stage:'idle',updateError:0,attempt:0,receivedBytes:0,totalBytes:0});
    if(path==='/api/sys'||path==='/api/system/stats')return send(sysStats);
    if(/\\.(csv|txt|bin|json)$/.test(path)&&!path.startsWith('/api/'))return new Response(path.endsWith('.csv')?'timestamp,bus,id,data\\n0,DEMO,0x339,0000000000000000\\n':'Offline demo',{status:200});
    if(path==='/api/profile/status')return send(profile);
    if(path==='/api/features/status')return send(features);
    if(path==='/api/wifi/status')return send({ok:true,ssid:'P4-CAN',ip:'192.168.4.1',passwordIsDefault:false});
    if(path==='/api/country/stats')return send(country);
    if(path==='/api/nag/config')return send(nag);
    if(path==='/api/driver-monitoring/config'){if(params.has('enabled'))driverMonitoring.enabled=params.get('enabled')==='1';driverMonitoring.active=driverMonitoring.enabled&&apActive;return send(driverMonitoring);}
    if(path==='/api/vision-control/stats')return send(visionControl);
    if(path==='/api/vision-control/update'){if(params.has('disabled'))visionControl.requestDisabled=params.get('disabled')==='1';if(params.has('bus'))visionControl.bus=Number(params.get('bus'))===1?1:0;visionControl.gateOpen=visionControl.requestDisabled&&apActive;visionControl.state=!visionControl.requestDisabled?'OFF':apActive?'READY':'WAIT_AP';return send(visionControl);}
    if(path==='/api/nag/stats')return send(nagStats);
    if(path==='/api/nag/update'){if(params.has('ignoreApState'))nag.ignoreApState=params.get('ignoreApState')==='1';if(params.has('enabled'))nag.enabled=params.get('enabled')==='1';if(params.has('pauseAtZeroSpeed'))nag.pauseAtZeroSpeed=params.get('pauseAtZeroSpeed')==='1';if(params.has('method'))nag.method=Number(params.get('method'))===1?1:0;if(params.has('tsl9Sequence'))nag.tsl9Sequence=Number(params.get('tsl9Sequence'))===1?1:0;scroll.nagTsl9Selected=nag.enabled&&nag.method===1;scroll.sequenceName=scroll.nagTsl9Selected?'V8.2 +1 / 0 / -1 / 0':'UP / DOWN';return send(nag);}
    if(path==='/api/ap-right-scroll/stats')return send(scroll);
    if(path==='/api/ap-right-scroll/update'){if(params.has('enabled'))scroll.enabled=params.get('enabled')==='1';if(params.has('intervalSeconds'))scroll.intervalSeconds=Number(params.get('intervalSeconds'));if(params.has('visualRepeatSeconds'))scroll.visualRepeatSeconds=Number(params.get('visualRepeatSeconds'));scroll.nagTsl9Selected=nag.enabled&&nag.method===1;scroll.sequenceName=scroll.nagTsl9Selected?'V8.2 +1 / 0 / -1 / 0':'UP / DOWN';scroll.gateOpen=scroll.enabled&&apActive;return send(scroll);}
    if(path==='/api/nag/mode'){nag.mode=Number(params.get('m'));return send(nag);}
    if(path==='/api/s3xy/stats')return send(s3xy);
    if(path==='/api/r79/stats')return send(r79);
    if(path==='/api/snapshot'){
      const groups=params.get('groups');
      if(groups==='home-fast')return send({fast:homeFast,...(params.has('slow')?{slow:homeSlow}:{})});
      if(groups==='home-slow')return send(homeSlow);
      if(groups==='lab-lite')return send({r79,alc:{alcValid:true,alcRaw:apActive?8:0,alcAgeMs:10,lane239Valid:true,lane239AgeMs:14,leftLaneExists:1,leftLineUsageRaw:2,leftForkRaw:0,rightLaneExists:1,rightLineUsageRaw:2,rightForkRaw:0},dmsNag:driverMonitoring});
      if(groups==='settings-lite')return send({system:sysStats,blink:{delayMs:300},summon:{sessionActive:false},s3xy,lab3f8:{alcMode:0},r79});
      if(groups==='system')return send({system:sysStats});
      return send({});
    }
    return send({ok:true});
  };
})();
</script>"""

DEMO_CONTROLS = """<details aria-label="Preview controls" id="t2PreviewControls"><summary>Demo controls · simulated vehicle</summary>
  <div class="previewControlsEyebrow">P4CAN-NEO · DEMO</div>
  <div class="previewControlsTitle">Offline dashboard demo</div>
  <div class="previewControlsLabel">AP state</div>
  <div aria-label="AP state" class="previewApChoices" role="group">
    <button data-preview-ap="OFF" type="button">OFF</button>
    <button data-preview-ap="AUTOSTEER" type="button">AUTOSTEER</button>
    <button data-preview-ap="NOA" type="button">NOA</button>
  </div>
  <div class="previewControlsLabel">Vehicle model</div>
  <div aria-label="Vehicle model" class="previewModelChoices" role="group">
    <button data-preview-model="1" type="button">Model Y L</button>
    <button data-preview-model="2" type="button">Y Juniper</button>
    <button data-preview-model="3" type="button">Y Legacy</button>
    <button data-preview-model="4" type="button">3 Highland</button>
    <button data-preview-model="5" type="button">3 Legacy</button>
  </div>
  <div class="previewControlsNote">CAN1 BODY · CAN2 CHASSIS · CAN3 PARTY</div>
  <div id="previewTurnWrap">
    <div class="previewControlsLabel">Turn controls</div>
    <div aria-label="Turn controls" class="previewTurnChoices" role="group">
      <button data-preview-turn="1" type="button">Stalk</button>
      <button data-preview-turn="2" type="button">Stalkless</button>
    </div>
  </div>
  <p class="previewControlsNote">Preview data only. Selection does not change firmware settings or send CAN.</p>
</details>"""

DEMO_INIT_HOOK = """<script id="demo-controls-init">(()=>{
  const box=document.getElementById('t2PreviewControls');if(!box)return;
  const st=window.__t2PreviewState||{model:3,turn:1,ap:'OFF'};
  const sync=()=>{
    box.querySelectorAll('[data-preview-ap]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.previewAp===st.ap?'true':'false'));
    box.querySelectorAll('[data-preview-model]').forEach(b=>b.setAttribute('aria-pressed',Number(b.dataset.previewModel)===st.model?'true':'false'));
    box.querySelectorAll('[data-preview-turn]').forEach(b=>b.setAttribute('aria-pressed',Number(b.dataset.previewTurn)===st.turn?'true':'false'));
    const tw=document.getElementById('previewTurnWrap');if(tw)tw.hidden=st.model!==4;
  };
  box.addEventListener('click',e=>{
    const apBtn=e.target.closest('[data-preview-ap]');if(apBtn&&window.__t2PreviewSetAp){window.__t2PreviewSetAp(apBtn.dataset.previewAp);sync();return;}
    const mBtn=e.target.closest('[data-preview-model]');if(mBtn){const u=new URL(location.href);u.searchParams.set('previewModel',mBtn.dataset.previewModel);location.assign(u.href);return;}
    const tBtn=e.target.closest('[data-preview-turn]');if(tBtn){const u=new URL(location.href);u.searchParams.set('previewTurn',tBtn.dataset.previewTurn);location.assign(u.href);}
  });
  sync();
})();</script>"""

def main():
    html = SRC.read_text(encoding="utf-8")
    assert "</head>" in html, "Missing </head> in dashboard_source.html"
    assert '<body class="p4-2027"' in html, "Missing body tag in dashboard_source.html"
    html = html.replace("</head>", f"{DEMO_STYLE}\n{DEMO_SCRIPT}\n</head>", 1)
    body_idx = html.find("<body")
    body_end = html.find(">", body_idx) + 1
    html = html[:body_end] + "\n" + DEMO_CONTROLS + html[body_end:]
    html = html.replace("</body>", f"{DEMO_INIT_HOOK}\n</body>", 1)
    OUT.write_text(html, encoding="utf-8")
    print(f"Generated {OUT.name}: {len(html)} bytes")

if __name__ == "__main__":
    main()
