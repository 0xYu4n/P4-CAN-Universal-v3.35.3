#pragma once
static portMUX_TYPE serviceSettingsMux=portMUX_INITIALIZER_UNLOCKED;
static volatile bool chinaRestoreEnabled=false;
static volatile bool chinaRestoreNvs=false; // NVS 影子值：EAP 临时覆盖结束时据此恢复运行态
static uint32_t chinaRestoreTxOk=0,chinaRestoreTxFail=0;
static void serviceSettingsLoad(){Preferences p;if(p.begin("features",true)){chinaRestoreEnabled=p.getBool("chinaRestore",false);p.end();}chinaRestoreNvs=chinaRestoreEnabled;}
static inline bool serviceSettingsRestoreNvsSnapshot(){
  return chinaRestoreNvs;
}
static inline bool serviceSettingsRestoreSnapshot(){
  return chinaRestoreEnabled;
}
static void serviceSettingsSetRestoreMemoryOnly(bool enabled){
  portENTER_CRITICAL(&serviceSettingsMux);
  chinaRestoreEnabled=enabled;
  portEXIT_CRITICAL(&serviceSettingsMux);
}
static bool serviceSettingsSetRestore(bool enabled){
  if(!canTxBarrierMutex||xSemaphoreTake(canTxBarrierMutex,pdMS_TO_TICKS(100))!=pdTRUE)return false;
  Preferences p;bool saved=false;
  if(p.begin("features",false)){saved=p.putBool("chinaRestore",enabled)==sizeof(bool);p.end();}
  if(saved){portENTER_CRITICAL(&serviceSettingsMux);chinaRestoreEnabled=enabled;chinaRestoreNvs=enabled;portEXIT_CRITICAL(&serviceSettingsMux);}
  xSemaphoreGive(canTxBarrierMutex);return saved;
}
// One enqueue attempt per explicit click; no saved entry request or retry.
static esp_err_t serviceSettingsEnter(){
  const uint32_t epoch=canTxEpochSnapshot();
  if(!canTxBarrierMutex||xSemaphoreTake(canTxBarrierMutex,pdMS_TO_TICKS(100))!=pdTRUE)return ESP_ERR_INVALID_STATE;
  esp_err_t err=ESP_ERR_INVALID_STATE;
  if(!canTxAdministrativeHold&&!canUsbPassive()&&p4CanAllRunning()&&epoch!=0u&&epoch==canTxBarrierState.epoch&&(p4CanBusB()!=P4_BODY||twaiNonSummonAdmissionOpen())){
    CanFrame out;out.bus=P4_BODY;out.can_id=0x339u;out.can_dlc=8;memset(out.data,0,sizeof(out.data));out.data[5]=0x80u;
    err=p4CanSendFrame(&out);
  }
  xSemaphoreGive(canTxBarrierMutex);return err;
}
// Keep service-mode restore TX counters aligned with the unified 0x331 echo path.
static inline void serviceSettingsRecordRestoreTx(bool ok){
  portENTER_CRITICAL(&serviceSettingsMux);
  if(ok)chinaRestoreTxOk++;else chinaRestoreTxFail++;
  portEXIT_CRITICAL(&serviceSettingsMux);
}
