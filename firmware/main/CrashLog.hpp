#pragma once
#include "platform/CrashRecorder.hpp"
#include "esp_attr.h"
#include <cinttypes>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs.h"

namespace mtg {
inline bool crashRecorderEnabled(){
 uint8_t enabled=CrashRecorder::defaultEnabled;
 nvs_handle_t handle;
 if(nvs_open("arcana_diag",NVS_READONLY,&handle)==ESP_OK){
  if(nvs_get_u8(handle,"enabled",&enabled)!=ESP_OK)enabled=CrashRecorder::defaultEnabled;
  nvs_close(handle);
 }
 return enabled==1;
}

inline bool saveCrashRecorderEnabled(bool enabled){
 nvs_handle_t handle;
 auto error=nvs_open("arcana_diag",NVS_READWRITE,&handle);
 if(error==ESP_OK){
  error=nvs_set_u8(handle,"enabled",enabled);
  if(error==ESP_OK)error=nvs_commit(handle);
  nvs_close(handle);
 }
 if(error!=ESP_OK)ESP_LOGW("CRASH","Cannot save recorder setting (%s)",esp_err_to_name(error));
 return error==ESP_OK;
}

inline CrashRecorder::Reason faultReason(esp_reset_reason_t reset){
 using R=CrashRecorder::Reason;
 switch(reset){
  case ESP_RST_PANIC:return R::Panic;
  case ESP_RST_INT_WDT:return R::InterruptWatchdog;
  case ESP_RST_TASK_WDT:return R::TaskWatchdog;
  case ESP_RST_WDT:return R::Watchdog;
  case ESP_RST_BROWNOUT:return R::Brownout;
  case ESP_RST_PWR_GLITCH:return R::PowerGlitch;
  case ESP_RST_CPU_LOCKUP:return R::CpuLockup;
  default:return R::None;
 }
}

// The report key is updated once on recovery. A missing/full namespace
// must never block boot, erase settings or prevent an in-memory report.
inline void loadCrashLog(CrashRecorder& recorder){
 const auto* pending=recorder.pendingSave();
 nvs_handle_t handle;
 esp_err_t error=nvs_open("arcana_diag",pending?NVS_READWRITE:NVS_READONLY,&handle);
 if(error==ESP_OK){
  if(pending){
   error=nvs_set_blob(handle,"last",pending,sizeof(*pending));
   if(error==ESP_OK)error=nvs_commit(handle);
   if(error==ESP_OK)recorder.saved();
  }else{
   CrashRecorder::Report saved{};
   size_t size=sizeof(saved);
   error=nvs_get_blob(handle,"last",&saved,&size);
   if(error==ESP_OK&&size==sizeof(saved))recorder.restore(saved);
  }
  nvs_close(handle);
 }
 if(error!=ESP_OK&&error!=ESP_ERR_NVS_NOT_FOUND)
  ESP_LOGW("CRASH","Report storage unavailable (%s)",esp_err_to_name(error));
 if(const auto* report=recorder.report();report&&recorder.fresh()){
  const auto& d=report->data;
  ESP_LOGW("CRASH","reason=%u firmware=%s stage=%u up_ms=%" PRIu32 " heap=%" PRIu32
   " input=%u at_ms=%" PRIu32 " delta=%" PRId64 " player=%" PRIu32 " before=%" PRId64
   " after=%" PRId64 " complete=%" PRIu32 " face=%" PRIu32 " split=%" PRIu32
   " power=%" PRIu32 " dim=%" PRIu32 " row=%" PRIu32 " rows=%" PRIu32 " err=%" PRId32,
   unsigned(report->reason),d.version,unsigned(d.stage),d.uptimeMs,d.heapBytes,unsigned(d.input),
   d.inputMs,d.delta,d.player,d.before,d.after,d.complete,d.face,d.split,d.battery,d.dimmed,d.row,d.rows,d.error);
 }
}
}
