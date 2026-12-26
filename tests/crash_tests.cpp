#include "platform/CrashRecorder.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

using C=mtg::CrashRecorder;
using R=C::Reason;
using S=C::Stage;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}

int main(){
 C::Journal ram{};
 C first(ram);first.begin(R::None);
 require(!first.report()&&!first.fresh(),"cold boot");
 first.requestTest();require(!first.testRequested(),"test waits for OTA boot confirmation");
 first.sample(9000,82000,73,false);
 first.input(C::Input::Wheel,-1,1,40,11,false);
 first.applied(39);
 first.mark(S::LcdWait,90,40);
 auto interrupted=ram,stale=ram;
 first.mark(S::LcdTimeout,90,40,263);
 C reboot(ram);reboot.begin(R::Panic);
 auto r=*reboot.pendingSave();
 require(C::valid(r)&&r.reason==R::Panic&&r.data.stage==S::LcdTimeout,"timeout preserved");
 require(r.data.before==40&&r.data.after==39&&r.data.delta==-1&&r.data.player==1&&r.data.face==11,"wheel details");
 require(r.data.row==90&&r.data.rows==40&&r.data.heapBytes==82000&&r.data.battery==73&&r.data.error==263,"transfer details");
 require(r.data.uptimeMs==9000&&std::string(r.data.version)==mtg::appInfo::version,"source firmware recorded");
 reboot.saved();reboot.dismiss();
 require(reboot.stored()&&!reboot.fresh()&&reboot.report()&&!reboot.pendingSave(),"acknowledgement keeps saved report");
 auto bad=r;bad.data.delta=22;
 C normal(ram);normal.begin(R::None,true);normal.restore(bad);
 require(!normal.report(),"ordinary OTA reboot and damaged record");
 normal.restore(r);
 require(normal.report()&&!normal.fresh()&&!normal.pendingSave(),"history does not reopen on normal boot");
 normal.enableTest();normal.requestTest();require(normal.testRequested(),"confirmed test");
 normal.mark(S::Test);
 C test(ram);test.begin(R::None,true);test.restore(r);
 require(test.fresh()&&test.report()->reason==R::Test&&!test.pendingSave(),"test recognized and never persisted");
 test.dismiss();require(test.report()->reason==R::Panic,"test preserves real report");
 C again(ram);again.begin(R::None,true);require(!again.report(),"test is one-shot");
 again.mark(S::Test);
 C power(ram);power.begin(R::None);require(!power.report(),"power cycle cannot pass test");
 // Sequence 4 contains the LCD wait and sequence 3 the last completed update.
 interrupted.slots[0].data.row++;
 C torn(interrupted);torn.begin(R::TaskWatchdog);
 require(torn.report()->data.stage==S::Refresh,"torn slot falls back to previous");
 for(auto& slot:stale.slots)slot.seal=0;
 C lost(stale);lost.begin(R::Brownout);
 require(lost.report()->reason==R::Brownout&&!lost.report()->data.sequence&&C::valid(*lost.report()),"reset only without trusted context");
 lost.dismiss();require(!lost.stored()&&lost.report(),"NVS failure still leaves RAM copy");
 lost.input(C::Input::Touch,3,2,18,0,true);
 C fault(stale);fault.begin(R::InterruptWatchdog);
 require(fault.report()->data.split&&fault.report()->data.input==C::Input::Touch&&!fault.report()->data.complete,"pending touch never claims a completed change");
 std::cout<<"Crash recorder checks passed\n";
}
