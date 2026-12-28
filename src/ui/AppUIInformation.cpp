#include "AppUI.hpp"
#include "FaceDesigns.hpp"
#include "core/AppInfo.hpp"
#include "core/WifiSetup.hpp"
#include <cstring>
#include "Widgets/DialWidgets.hpp"
namespace mtg {
using namespace widgets;
namespace {
const char* reasonText(CrashRecorder::Reason reason){
 using R=CrashRecorder::Reason;
 switch(reason){
  case R::Panic:return "System panic";
  case R::InterruptWatchdog:return "Interrupt watchdog";
  case R::TaskWatchdog:return "Task watchdog";
  case R::Watchdog:return "Watchdog";
  case R::Brownout:return "Low supply voltage";
  case R::PowerGlitch:return "Power glitch";
  case R::CpuLockup:return "CPU lockup";
  case R::Test:return "Restart test passed";
  default:return "Unknown reset";
 }
}
const char* stageText(CrashRecorder::Stage stage){
 using S=CrashRecorder::Stage;
 switch(stage){
  case S::Boot:return "Startup";
  case S::Idle:return "Between frames";
  case S::Ui:return "UI update";
  case S::Input:return "Applying input";
  case S::Refresh:return "Refreshing score";
  case S::Render:return "LVGL handler";
  case S::LcdSend:return "LCD send";
  case S::LcdWait:return "LCD wait";
  case S::LcdTimeout:return "LCD timeout";
  case S::LcdError:return "LCD error";
  case S::Test:return "Test restart";
  default:return "Unknown";
 }
}
std::string uptime(uint32_t ms){
 auto seconds=ms/1000;
 auto pad=[](uint32_t n){return (n<10?"0":"")+std::to_string(n);};
 return std::to_string(seconds/3600)+":"+pad(seconds/60%60)+":"+pad(seconds%60);
}
}
void AppUI::buildDiagnostics(){
 using R=CrashRecorder;
 auto line=[&](const std::string& value,int y,unsigned color=ink,const lv_font_t* font=&lv_font_montserrat_14){
  int w=(y<50||y>=282)?190:(y<90||y>=250)?246:304;
  label(screen_,value,180-w/2,y,w,font,color);
 };
 if(view_==View::ConfirmTest){
  line("Test restart",75,violet,&lv_font_montserrat_20);
  line("Restart Arcana to check",120);
  line("the recorder. Your last crash",143);
  line("report will stay saved.",166);
  testReady_=recorder_->testEnabled();
  if(testReady_)button(screen_,"Restart",96,207,168,40,RestartTest,0,0x176457);
  else line("Waiting for startup checks",216,muted);
  button(screen_,"Cancel",110,262,140,36,OpenDiagnostics);
  return;
 }
 const auto* report=recorder_->report();
 const bool reportSaveFailed=report&&report->reason!=R::Reason::Test&&!recorder_->stored();
 if(!report){
  line("Diagnostics",74,violet,&lv_font_montserrat_20);
  line("No saved crash report",137,muted);
  line(std::string("Firmware ")+appInfo::version,166);
 }else{
  const auto& d=report->data;
  const bool test=report->reason==R::Reason::Test;
  line(test?"RECORDER TEST":reportAtStartup_?"CRASH REPORT":"LAST CRASH",34,muted);
  line(reasonText(report->reason),59,test?teal:0xff8594,&lv_font_montserrat_20);
  if(!d.sequence){
   line("No retained details",132);
   line("Only the reset reason survived.",162,muted);
  }else{
   std::string stage=stageText(d.stage);
   if(d.rows)stage+=" / rows "+std::to_string(d.row)+"-"+std::to_string(d.row+d.rows-1);
   line(stage,91,violet);
   if(d.input!=R::Input::None){
    std::string input=d.input==R::Input::Wheel?"Wheel ":"Touch ";
    input+=(d.delta>0?"+":"")+std::to_string(d.delta);
    const auto age=d.uptimeMs-d.inputMs;
    input+=" / "+(age<10000?std::to_string(age)+" ms":std::to_string(age/1000)+" s")+" earlier";
    line(input,110);
    if(d.player){
     std::string score="P"+std::to_string(d.player)+" life  "+std::to_string(d.before);
     score+=d.complete?" to "+std::to_string(d.after):" (pending)";
     line(score,129,teal);
    }else line("Opponent control",129,teal);
    line(d.split?"Split dial":d.face<faceDesigns.size()?faceDesigns[d.face].name:"Other face",148);
   }else line("No score input recorded",129,muted);
   auto power=d.battery==R::externalPower?"External power":d.battery==R::unknownBattery?"Power unknown":"Battery ~"+std::to_string(d.battery)+"%";
   line(power+" / "+(d.dimmed?"dimmed":"awake"),169,muted);
   line("Up "+uptime(d.uptimeMs)+" / "+std::to_string(d.heapBytes/1024)+" KB free",188,muted);
   line(std::string("v")+d.version+(d.error?" / error "+std::to_string(d.error):""),207,muted);
  }
  if(reportSaveFailed&&notice_.empty())line("Save failed - take a photo",226,0xff8594);
 }
 if(reportAtStartup_)button(screen_,"Continue",103,282,154,40,CloseDiagnostics,0,0x176457);
 else{
  if(!notice_.empty())line(notice_,226,0xff8594);
  else if(!reportSaveFailed)line("Recovered LCD waits: "+std::to_string(hardware_.recoveredLcdWaits()),226,muted);
  const bool enabled=recorder_->enabled();
  button(screen_,enabled?"Recorder ON":"Recorder OFF",96,247,168,34,ToggleRecorder,0,
         enabled?0x176457:0x283744);
  if(enabled){
   button(screen_,"Back",73,286,86,34,CloseDiagnostics);
   button(screen_,"Test restart",167,286,120,34,AskTest,0,0x184758);
  }else button(screen_,"Back",123,286,114,34,CloseDiagnostics);
 }
}
void AppUI::buildInformation(){
 if(view_==View::ContactCode){
  label(screen_,contactLink_?appInfo::group:"NOVA DYNAMICS",50,34,260,&lv_font_montserrat_14,violet);
  const std::string link=contactLink_?appInfo::whatsapp:appInfo::website;
  auto* quiet=box(screen_,64,55,232,232,0xffffff);lv_obj_set_style_radius(quiet,10,0);
  auto* qr=lv_qrcode_create(quiet);lv_qrcode_set_size(qr,180);lv_obj_set_pos(qr,26,26);
  lv_qrcode_set_dark_color(qr,lv_color_black());lv_qrcode_set_light_color(qr,lv_color_white());
  lv_qrcode_update(qr,link.data(),static_cast<uint32_t>(link.size()));
  // Keep the QR unobstructed, including its quiet zone, for phone cameras.
  button(screen_,"Back",123,302,114,34,ToolBack,0,0x000000);return;
 }else if(view_==View::About){
  label(screen_,"A R C A N A",65,57,230,&lv_font_montserrat_20,violet);
  label(screen_,std::string("Created by ")+appInfo::creator,60,90,240,&lv_font_montserrat_14,muted);
  label(screen_,std::string("Version ")+appInfo::version,80,113,200,&lv_font_montserrat_14,ink);
  if(recorder_)button(screen_,"Diagnostics",232,159,104,42,OpenDiagnostics,0,0x184758);
  button(screen_,appInfo::website,58,236,244,32,ContactLink,0);
  button(screen_,appInfo::group,75,276,210,32,ContactLink,1);
  button(screen_,"Wi-Fi & Updates",115,312,130,27,OpenUpdates);
 }else if(view_==View::Updates){
  auto* top=radialSector("",0,3,NoAction,0,0x246e88,ToolIcon::Shield);lv_obj_clean(top);
  label(screen_,"FIRMWARE",100,50,160,&lv_font_montserrat_20,ink);
  label(screen_,std::string("Installed ")+appInfo::version,80,82,200,&lv_font_montserrat_14,ink);
  value_=label(screen_,"",80,105,200,&lv_font_montserrat_14,ink);
  radialSector("Wi-Fi setup",1,3,SetupWifi,0,0x24765c,ToolIcon::LifeLink);
  updateButton_=radialSector("Install",2,3,InstallUpdate,0,0x8151a3,ToolIcon::Confirm);
  detail_=label(screen_,"",81,280,198,&lv_font_montserrat_14,ink);
  lv_label_set_long_mode(detail_,LV_LABEL_LONG_WRAP);lv_obj_set_height(detail_,35);
  button(screen_,"Check",136,318,88,28,CheckUpdate);
 }else{
  label(screen_,"WI-FI SETUP",70,30,220,&lv_font_montserrat_20,violet);
  label(screen_,"Scan to join Wi-Fi",60,54,240,&lv_font_montserrat_14,muted);
  auto* quiet=box(screen_,72,76,216,216,0xffffff);lv_obj_set_style_radius(quiet,8,0);
  setupQr_=lv_qrcode_create(quiet);lv_qrcode_set_size(setupQr_,180);lv_obj_set_pos(setupQr_,18,18);
  lv_qrcode_set_dark_color(setupQr_,lv_color_black());lv_qrcode_set_light_color(setupQr_,lv_color_white());
  lv_obj_add_flag(quiet,LV_OBJ_FLAG_HIDDEN);
  value_=label(screen_,"",60,157,240,&lv_font_montserrat_14,ink);
  lv_label_set_long_mode(value_,LV_LABEL_LONG_WRAP);lv_obj_set_height(value_,65);
  detail_=label(screen_,"",50,296,260,&lv_font_montserrat_14,violet);
  button(screen_,"Back",124,318,112,26,ToolBack,0,0x000000);
  refreshInformation();return;
 }
 radialBack();refreshInformation();
}
void AppUI::refreshInformation(){
 if(view_==View::Updates){
  text(value_,updateStatus_.latest.empty()?"Release check":std::string("Latest ")+updateStatus_.latest);
  text(detail_,updateStatus_.phase==UpdatePhase::Installing?"Installing "+std::to_string(updateStatus_.progress)+"%":updateStatus_.message);
  if(updateStatus_.phase==UpdatePhase::Available)lv_obj_remove_state(updateButton_,LV_STATE_DISABLED);else lv_obj_add_state(updateButton_,LV_STATE_DISABLED);
 }else if(view_==View::WifiSetup){
  bool ready=updateStatus_.phase==UpdatePhase::Setup&&!updateStatus_.setupNetwork.empty();
  if(ready){
   auto payload=wifiSetupQr(updateStatus_.setupNetwork,updateStatus_.setupPassword);
   if(payload!=setupQrPayload_){
    ready=lv_qrcode_update(setupQr_,payload.data(),static_cast<uint32_t>(payload.size()))==LV_RESULT_OK;
    if(ready)setupQrPayload_=std::move(payload);
   }
  }
  if(ready){lv_obj_remove_flag(lv_obj_get_parent(setupQr_),LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(value_,LV_OBJ_FLAG_HIDDEN);}
  else {lv_obj_add_flag(lv_obj_get_parent(setupQr_),LV_OBJ_FLAG_HIDDEN);lv_obj_remove_flag(value_,LV_OBJ_FLAG_HIDDEN);text(value_,updateStatus_.phase==UpdatePhase::Setup?updateStatus_.setupNetwork+"\nPassword: "+updateStatus_.setupPassword:updateStatus_.message);}
  text(detail_,"If needed: http://192.168.4.1");
 }
}
}
