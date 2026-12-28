#pragma once
#include <cstdint>

namespace mtg {
struct LcdWaitResult {
 bool completed;
 unsigned earlyTimeouts;
};

// A tick-based wait can finish early when the RTOS adjusts its tick count.
// Keep waiting for the same transfer until the elapsed-time deadline.
template<class Clock, class Take>
LcdWaitResult waitForLcdTransfer(std::int64_t started,Clock now,Take take) {
 constexpr unsigned timeoutMs=100;
 constexpr std::int64_t microsPerMs=1000;
 constexpr std::int64_t timeoutUs=timeoutMs*microsPerMs;
 unsigned waitMs=timeoutMs;
 unsigned earlyTimeouts=0;
 while(!take(waitMs)){
  const auto remainingUs=timeoutUs-(now()-started);
  if(remainingUs<=0)return {take(0),earlyTimeouts};
  ++earlyTimeouts;
  waitMs=static_cast<unsigned>((remainingUs+microsPerMs-1)/microsPerMs);
 }
 return {true,earlyTimeouts};
}
}
