#pragma once
#include <array>
#include <algorithm>
#include "core/DeviceSettings.hpp"
namespace mtg {
struct FaceRect {
 int x=0,y=0,w=0,h=0;
 int cx()const{return x+w/2;}int cy()const{return y+h/2;}
};
struct FaceCounterLayout {FaceRect minus,icon,plus;};
enum class FaceNumberFormat {Whole,Padded,Split};
struct FaceLayout {
 FaceRect life,value,rightValue,heart,battery,gear,status,name;
 std::array<FaceCounterLayout,2> counters;
 FaceNumberFormat format=FaceNumberFormat::Whole;
 bool vertical=false;
 int playersY=44;double numberScale=1.5;
 std::array<FaceRect,2> lifeTargets()const{
  if(vertical){int half=life.h/2;return {{{life.x,life.y+half,life.w,life.h-half},{life.x,life.y,life.w,half}}};}
  int half=life.w/2;return {{{life.x,life.y,half,life.h},{life.x+half,life.y,life.w-half,life.h}}};
 }
};
inline bool redesignedFace(unsigned id){return (id>0&&id<10)||(id>=11&&id<faceDesignCount);}
inline FaceCounterLayout counterBar(int x,int y,int w,int h){
 int step=w>=112?28:26;return {{x,y,step,h},{x+step+2,y,w-2*step-4,h},{x+w-step,y,step,h}};
}
inline FaceCounterLayout counterRail(int x,int y,int w,int h){
 int step=std::min(32,(h-44)/2-6);return {{x,y+h-step,w,step},{x,y+step+6,w,h-2*step-12},{x,y,w,step}};
}
inline FaceCounterLayout counterTile(int x,int y,int w,int h){
 int step=(w-2)/2;return {{x,y+h-30,step,30},{x,y,w,h-34},{x+step+2,y+h-30,w-step-2,30}};
}
inline FaceLayout faceLayout(unsigned id,unsigned opponents=3){
 FaceLayout p;
 p.name={106,84,148,16};p.playersY=44;
 switch(id){
  case redSunFace:
   p.life={80,103,200,119};p.value={93,110,174,90};p.heart={165,76,30,29};p.battery={166,317,28,14};p.gear={160,268,40,40};p.status={98,217,164,18};p.name={119,243,122,16};p.playersY=38;
   p.counters={FaceCounterLayout{{32,183,30,33},{25,129,38,54},{32,96,30,33}},FaceCounterLayout{{298,183,30,33},{297,129,38,54},{298,96,30,33}}};break;
  case oathkeeperFace:
   p.life={78,125,204,104};p.value={95,131,170,86};p.heart={165,96,30,30};p.battery={166,232,28,14};p.gear={161,258,38,38};p.status={101,214,158,16};p.name={119,80,122,16};p.playersY=43;
   p.counters={counterRail(24,113,40,134),counterRail(296,113,40,134)};break;
  case 3:
   p.life={40,114,280,102};p.value={74,126,212,74};p.heart={48,76,32,32};p.battery={166,94,28,14};p.gear={276,76,36,36};p.status={88,218,184,24};p.name={110,72,140,14};p.playersY=36;p.format=FaceNumberFormat::Padded;p.numberScale=1.25;
   p.counters={counterBar(54,248,116,42),counterBar(190,248,116,42)};break;
  case 4:
   p.life={116,124,128,158};p.value={120,166,120,68};p.heart={264,86,32,32};p.battery={166,104,28,14};p.gear={64,86,36,36};p.status={118,282,124,16};p.name={106,82,148,16};p.playersY=38;p.vertical=true;p.numberScale=1.15;
   p.counters={counterRail(36,146,62,120),counterRail(262,146,62,120)};break;
  case criticalHitFace:
   p.life={77,93,206,141};p.value={78,85,204,156};p.heart={99,52,30,30};p.battery={233,48,28,14};p.gear={159,290,40,40};p.status={104,207,152,18};p.name={120,72,120,16};p.playersY=36;
   if(opponents){p.heart={46,80,30,30};p.battery={283,86,28,14};}
   p.counters={counterBar(55,241,114,40),counterBar(189,231,114,40)};break;
  case flightDeckFace:
   p.life={178,110,126,123};p.value={181,122,120,104};p.heart={77,93,30,30};p.battery={97,253,28,14};p.gear={161,285,38,38};p.status={116,237,154,16};p.name={119,90,122,16};p.playersY=46;
   p.counters={counterBar(39,140,120,36),counterBar(39,187,120,36)};break;
  case 7:
   p.life={64,136,232,106};p.value={70,145,102,88};p.rightValue={188,145,102,88};p.heart={82,258,34,34};p.battery={166,278,28,14};p.gear={244,258,40,40};p.status={122,248,116,24};p.name={106,76,148,12};p.playersY=34;p.format=FaceNumberFormat::Split;p.numberScale=1.35;
   p.counters={counterBar(70,88,116,38),counterBar(190,88,116,38)};break;
  case 8:
   p.life={72,126,216,104};p.value={92,126,176,104};p.heart={46,90,32,32};p.battery={280,104,28,14};p.gear={160,300,40,40};p.status={102,231,156,22};p.name={106,76,148,14};p.playersY=34;p.numberScale=1.65;
   p.counters={counterBar(54,254,116,40),counterBar(190,254,116,40)};break;
  case lastSaveFace:
   p.life={44,88,150,96};p.value={46,90,146,84};p.heart={107,290,28,28};p.battery={224,295,28,14};p.gear={161,292,38,38};p.status={101,203,158,18};p.name={199,108,118,16};p.playersY=38;
   p.counters={counterBar(53,236,116,36),counterBar(191,236,116,36)};break;
  case 11:
   p.life={82,143,196,84};p.value={95,145,170,79};p.heart={78,94,32,32};p.battery={250,105,28,14};p.gear={163,88,34,34};p.status={111,229,138,14};p.name={108,125,144,12};p.playersY=36;p.numberScale=1.4;
   p.counters={counterBar(54,246,116,37),counterBar(190,246,116,37)};break;
  case afterDarkFace:
   p.life={104,142,152,87};p.value={107,148,146,71};
   p.heart={163,112,34,30};p.battery={166,246,28,14};p.status={98,232,164,13};
   p.name={104,92,152,16};p.gear={206,302,36,34};
   p.counters={counterBar(60,264,116,32),counterBar(184,264,116,32)};
   p.playersY=36;break;
  case cinderHexFace:
   p.life={104,139,152,89};p.value={108,147,144,68};
   p.heart={164,108,32,31};p.battery={166,245,28,14};p.status={97,229,166,14};
   p.name={108,90,144,15};p.gear={118,303,36,34};
   p.counters={counterBar(60,263,116,32),counterBar(184,263,116,32)};
   p.playersY=34;break;
  default:
   p.life={72,82,216,216};p.value={94,161,68,58};p.rightValue={198,161,68,58};p.heart={162,120,36,37};p.battery={166,235,28,14};p.gear={158,168,44,44};p.status={95,260,170,34};p.format=FaceNumberFormat::Split;
   p.counters={FaceCounterLayout{{24,245,40,30},{13,173,44,44},{24,129,40,36}},FaceCounterLayout{{302,245,40,30},{303,173,44,44},{302,129,40,36}}};break;
 }
 if(opponents>5)switch(id){
  case 3:p.gear={284,212,36,36};p.heart={44,92,32,32};p.name={84,96,140,14};p.battery={232,94,28,14};break;
  case 4:p.name={122,151,116,12};break;
  case redSunFace:p.heart.y=87;break;
  case oathkeeperFace:p.name={119,245,122,14};break;
  case criticalHitFace:p.name={118,285,124,14};break;
  case 7:p.name={112,137,136,12};break;
  case 8:p.name={106,122,148,12};break;
  case 11:p.gear={163,90,34,34};break;
 }
 return p;
}
inline bool faceRectInside(FaceRect r,int radius=170){
 if(r.w<=0||r.h<=0)return false;
 for(int x:{r.x,r.x+r.w-1})for(int y:{r.y,r.y+r.h-1}){int dx=2*x+1-360,dy=2*y+1-360;if(dx*dx+dy*dy>4*radius*radius)return false;}
 return true;
}
inline bool faceRectsOverlap(FaceRect a,FaceRect b){return a.x<b.x+b.w&&b.x<a.x+a.w&&a.y<b.y+b.h&&b.y<a.y+a.h;}
}
