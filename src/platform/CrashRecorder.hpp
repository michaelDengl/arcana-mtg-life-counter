#pragma once
#include "core/AppInfo.hpp"
#include <atomic>
#include <cstddef>
#include <string_view>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace mtg {
// The UI task is the only writer. Record the last completed checkpoint before a
// reset, without allocating, writing flash, or running code in the panic handler.
class CrashRecorder {
public:
 enum class Reason : uint32_t { None, Panic, InterruptWatchdog, TaskWatchdog, Watchdog,
                                Brownout, PowerGlitch, CpuLockup, Test };
 enum class Stage : uint32_t { Boot, Idle, Ui, Input, Refresh, Render, LcdSend, LcdWait,
                               LcdTimeout, LcdError, Test };
 enum class Input : uint32_t { None, Wheel, Touch };
 // Trivial types only. RTC_NOINIT storage must have no startup constructor.
 struct Snapshot {
  int64_t before, after, delta;
  uint32_t sequence, uptimeMs, inputMs, heapBytes;
  Stage stage;
  Input input;
  uint32_t player, face, split, complete, dimmed, battery, row, rows;
  int32_t error;
  char version[16];
 };
 struct Slot { Snapshot data; uint32_t seal; };
 struct Journal { Slot slots[2]; };
 struct Report { uint32_t schema; Reason reason; Snapshot data; uint32_t checksum; };
 static_assert(std::is_trivial_v<Journal> && std::is_trivial_v<Report>);
 static constexpr uint32_t unknownBattery=101, externalPower=102;
 static constexpr size_t versionBytes=std::string_view(appInfo::version).size()+1;
 static constexpr uint32_t schema=0x41524301; // ARC + storage format
 static constexpr bool defaultEnabled=false;
 using SaveEnabled = bool (*)(bool);
 explicit CrashRecorder(Journal& memory,SaveEnabled saveEnabled=nullptr)
  :memory_(memory),saveEnabled_(saveEnabled) {}

 // An ordinary software reboot is a test only with an explicit one-shot marker.
 void begin(Reason reason,bool softwareReset=false,bool enabled=defaultEnabled) {
  enabled_=enabled;
  if(!enabled_){clearCheckpoints();return;}
  const auto* previous=latest();
  bool test=softwareReset && previous && previous->stage==Stage::Test;
  if(test)reason=Reason::Test;
  if(reason!=Reason::None){
   current_={};
   current_.schema=schema;
   current_.reason=reason;
   if(previous)current_.data=*previous;
   current_.checksum=reportChecksum(current_);
   fresh_=true;
  }
  startCheckpoints();
 }
 bool enabled() const {return enabled_;}
 bool setEnabled(bool enabled) {
  if(enabled==enabled_)return true;
  if(saveEnabled_&&!saveEnabled_(enabled))return false;
  enabled_=enabled;
  if(enabled_)startCheckpoints();
  else {clearCheckpoints();testRequested_=false;dismiss();}
  return true;
 }
 static bool valid(const Report& r) {
  return r.schema==schema && r.reason>Reason::None && r.reason<Reason::Test &&
         r.checksum==reportChecksum(r) && (!r.data.sequence || sane(r.data));
 }
 void restore(const Report& saved){if(valid(saved)){saved_=saved;stored_=true;}}
 const Report* report() const {
  if(fresh_)return &current_;
  return saved_.reason!=Reason::None?&saved_:nullptr;
 }
 bool fresh() const {return fresh_;}
 const Report* pendingSave() const {return fresh_ && current_.reason!=Reason::Test?&current_:nullptr;}
 void saved(){if(auto* r=pendingSave()){saved_=*r;stored_=true;}}
 bool stored() const {return stored_;}
 void dismiss(){if(auto* r=pendingSave())saved_=*r;fresh_=false;}
 void enableTest(){testEnabled_=true;}
 bool testEnabled() const {return enabled_&&testEnabled_;}
 void requestTest(){if(testEnabled())testRequested_=true;}
 bool testRequested() const {return testRequested_;}
 void timestamp(uint32_t now){if(enabled_)live_.uptimeMs=now;}
 void sample(uint32_t now,uint32_t heap,uint32_t battery,bool dimmed) {
  if(!enabled_)return;
  live_.uptimeMs=now;live_.heapBytes=heap;live_.battery=battery;live_.dimmed=dimmed;
 }
 void input(Input kind,int64_t delta,unsigned player,int64_t before,unsigned face,bool split) {
  if(!enabled_)return;
  live_.input=kind;live_.delta=delta;live_.inputMs=live_.uptimeMs;
  live_.player=player;live_.before=live_.after=before;live_.complete=0;
  live_.face=face;live_.split=split;
  mark(Stage::Input);
 }
 void applied(int64_t after){if(enabled_){live_.after=after;live_.complete=1;mark(Stage::Refresh);}}
 void mark(Stage stage,uint32_t row=0,uint32_t rows=0,int32_t error=0) {
  if(!enabled_)return;
  live_.stage=stage;live_.row=row;live_.rows=rows;live_.error=error;
  if(++live_.sequence==0)live_.sequence=2; // preserve alternating slot order
  auto& slot=memory_.slots[live_.sequence&1];
  slot.seal=0;
  std::atomic_thread_fence(std::memory_order_seq_cst);
  slot.data=live_;
  std::atomic_thread_fence(std::memory_order_release);
  slot.seal=seal(live_);
  std::atomic_thread_fence(std::memory_order_seq_cst);
 }
private:
 void clearCheckpoints(){
  memory_.slots[0].seal=memory_.slots[1].seal=0;
  std::atomic_thread_fence(std::memory_order_seq_cst);
 }
 void startCheckpoints(){
  clearCheckpoints();
  live_={};
  live_.battery=unknownBattery;
  static_assert(versionBytes<=sizeof(live_.version));
  std::memcpy(live_.version,appInfo::version,versionBytes);
  mark(Stage::Boot);
 }
 // A small rolling checksum guards against torn writes and stale RTC contents.
 static uint32_t checksum(const void* ptr,size_t n) {
  auto* p=static_cast<const unsigned char*>(ptr);
  uint32_t h=schema;
  while(n--)h=(h^*p++)*16777619u;
  return h|1u;
 }
 static uint32_t seal(const Snapshot& s){return checksum(&s,offsetof(Snapshot,version)+sizeof(s.version));}
 static uint32_t reportChecksum(const Report& r){return seal(r.data) ^ static_cast<uint32_t>(r.reason);}
 static bool sane(const Snapshot& s){
  return s.stage<=Stage::Test && s.input<=Input::Touch && s.battery<=externalPower &&
         s.player<=12 && s.version[sizeof(s.version)-1]==0;
 }
 const Snapshot* latest() const {
  const Snapshot* result=nullptr;
  for(const auto& slot:memory_.slots){
   const auto& s=slot.data;
   if(!slot.seal || slot.seal!=seal(s) || !s.sequence || !sane(s) ||
      std::memcmp(s.version,appInfo::version,versionBytes))continue;
   if(!result || static_cast<int32_t>(s.sequence-result->sequence)>0)result=&s;
  }
  return result;
 }
 Journal& memory_;
 SaveEnabled saveEnabled_;
 Snapshot live_{};
 Report current_{},saved_{};
 bool enabled_=defaultEnabled,fresh_=false,stored_=false,testEnabled_=false,testRequested_=false;
};
}
