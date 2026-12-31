#include "FaceArtwork.hpp"
#include "platform/RoundDisplay.hpp"
#include <cmath>
#include <new>

extern "C" {
 extern const std::uint8_t arcana_red_sun[], arcana_oathkeeper[], arcana_critical_hit[];
 extern const std::uint8_t arcana_flight_deck[], arcana_last_save[], arcana_score_masks[];
}

namespace mtg {
namespace {
using Pixel=std::uint16_t;
constexpr Pixel rgb(unsigned c){return ((c>>8)&0xf800)|((c>>5)&0x07e0)|((c>>3)&31);}
constexpr auto offsets=[]{
 std::array<int,faceSize+1> start{};
 for(int y=0;y<faceSize;++y)start[y+1]=start[y]+faceSpans[y].end-faceSpans[y].begin;
 return start;
}();
static_assert(offsets.back()+512==97840,"Index maps use the circular panel mask");
const std::uint8_t* background(unsigned id){
 switch(id){
  case redSunFace:return arcana_red_sun;
  case oathkeeperFace:return arcana_oathkeeper;
  case criticalHitFace:return arcana_critical_hit;
  case flightDeckFace:return arcana_flight_deck;
  case lastSaveFace:return arcana_last_save;
  default:return nullptr;
 }
}
Pixel blend(Pixel under,Pixel over,int alpha){
 if(alpha>=7)return over;
 auto mix=[&](int shift,int mask){
  return ((((under>>shift)&mask)*(7-alpha)+((over>>shift)&mask)*alpha+3)/7)<<shift;
 };
 return mix(11,31)|mix(5,63)|mix(0,31);
}
// Sprite sheets contain 0..9 and a minus sign. Two 4-bit samples per
// byte: 0 transparent, 1..7 shadow, 8..15 foreground with edge coverage.
struct Sheet {int offset,w,h,advance;Pixel ink;};
constexpr Sheet serif{0,68,84,62,rgb(0xfff0d2)};
constexpr Sheet comic{serif.w*serif.h*11,100,156,79,rgb(0xfff7df)};
constexpr Sheet instrument{comic.offset+comic.w*comic.h*11,64,94,57,rgb(0xf7f1dd)};
constexpr Sheet pixel{instrument.offset+instrument.w*instrument.h*11,5,7,6,rgb(0xfff3ce)};
static_assert((pixel.offset+pixel.w*pixel.h*11+7)/8*4==150500);
}

bool FaceArtwork::supports(unsigned id){return background(id)!=nullptr;}

bool FaceArtwork::attach(lv_obj_t* parent,unsigned id){
 const auto* data=background(id);
 if(!data)return false;
 // ESP-IDF directs large allocations into PSRAM. Keep the same buffer
 // when navigating menus, waking the display or changing to another face.
 if(!pixels_)pixels_.reset(new(std::nothrow) Pixel[faceSize*faceSize]{});
 if(!pixels_)return false;
 if(id_!=id){
  id_=id;
  for(unsigned i=0;i<palette_.size();++i)palette_[i]=data[2*i]|(data[2*i+1]<<8);
  indices_=data+512;
  restore({0,0,faceSize,faceSize});
  hasScore_=false;
 }
 source_.header.magic=LV_IMAGE_HEADER_MAGIC;
 source_.header.cf=LV_COLOR_FORMAT_RGB565;
 source_.header.w=source_.header.h=faceSize;
 source_.header.stride=faceSize*sizeof(Pixel);
 source_.data_size=faceSize*source_.header.stride;
 source_.data=reinterpret_cast<const std::uint8_t*>(pixels_.get());
 image_=lv_image_create(parent);
 lv_image_set_src(image_,&source_);
 lv_obj_remove_flag(image_,LV_OBJ_FLAG_CLICKABLE);
 return true;
}

void FaceArtwork::restore(FaceRect r){
 for(int y=r.y;y<r.y+r.h;++y){
  const auto span=faceSpans[y];
  int x=std::max(r.x,span.begin),end=std::min(r.x+r.w,span.end);
  if(x>=end)continue;
  const auto* src=indices_+offsets[y]+x-span.begin;
  auto* dst=pixels_.get()+faceSize*y+x;
  for(;x<end;++x)*dst++=palette_[*src++];
 }
}

void FaceArtwork::invalidate(FaceRect r){
 lv_area_t a;
 lv_obj_get_coords(image_,&a);
 a.x1+=r.x;a.y1+=r.y;a.x2=a.x1+r.w-1;a.y2=a.y1+r.h-1;
 lv_obj_invalidate_area(image_,&a);
}

void FaceArtwork::gauge(int before,int after){
 // Each segment owns its own angular interval. Updating one click only
 // invalidates that short section of the rim, even across the 12 o'clock mark.
 constexpr double step=268.0/60;
 constexpr double rad=3.141592653589793/180;
 for(int i=0;i<=60;++i){
  if(before>=0&&(i<before)==(i<after))continue;
  const bool lit=i<after;
  const double angle=(-134+i*step)*rad;
  const double sn=std::sin(angle),cs=std::cos(angle);
  const int cx=180+std::lround(161*sn),cy=180-std::lround(161*cs);
  FaceRect bounds{cx-18,cy-18,37,37};
  for(int y=bounds.y;y<bounds.y+bounds.h;++y){
   for(int x=bounds.x;x<bounds.x+bounds.w;++x){
    if(x<0||y<0||x>=faceSize||y>=faceSize)continue;
    const double u=x-179.5,v=179.5-y;
    const double a=u*cs-v*sn,b=u*sn+v*cs;
    auto& dst=pixels_[y*faceSize+x];
    if(std::abs(a)<(i%5?1:1.9)&&b>=(i%5?159:151)&&b<166)dst=rgb(lit?0xff601d:0x566065);
    const double radius2=u*u+v*v;
    if(i<60&&a>=0&&a<b*std::tan(step*rad)&&radius2>=169*169&&radius2<173*173)
     dst=rgb(lit?0xff601d:0x252b2d);
   }
  }
  if(before>=0)invalidate(bounds);
 }
}

void FaceArtwork::digits(FaceRect r,const std::string& text){
 const Sheet& s=id_==criticalHitFace?comic:id_==lastSaveFace?pixel:id_==flightDeckFace?instrument:serif;
 const int n=static_cast<int>(text.size());
 const int width=s.w+s.advance*(n-1);
 const int height=s.h+(id_==criticalHitFace?12*(n-1):0);
 const double normal=id_==lastSaveFace?11.0:id_==oathkeeperFace?.93:1.0;
 const double scale=std::min({normal,double(r.w-4)/width,double(r.h-4)/height});
 const int w=std::max(1,int(s.w*scale)),h=std::max(1,int(s.h*scale));
 // Composite shadows before any foreground so neighbouring digits stay legible.
 for(int pass=id_==criticalHitFace||id_==lastSaveFace?0:1;pass<=1;++pass){
  for(int k=0;k<n;++k){
   int digit=text[k]=='-'?10:text[k]-'0';
   int left=r.cx()+int((k*s.advance-width*.5)*scale);
   int top=r.cy()-h/2+(id_==criticalHitFace?int(((n-1)*.5-k)*12*scale):0);
   if(id_==lastSaveFace&&!pass){left+=3;top+=4;}
   for(int y=0;y<h;++y){
    const int row=s.offset+(digit*s.h+y*s.h/h)*s.w;
    Pixel ink=s.ink;
    if(id_==oathkeeperFace){
     const int t=y*100/h;
     ink=t<48?blend(rgb(0xfff7d4),rgb(0xffda76),t*7/48):
         t<60?blend(rgb(0xffda76),rgb(0xde9c44),(t-48)*7/12):
              blend(rgb(0xde9c44),rgb(0xfff1a1),(t-60)*7/40);
    }
    for(int x=0;x<w;++x){
     const int index=row+x*s.w/w;
     const unsigned sample=(arcana_score_masks[index/2]>>((index%2)*4))&15;
     if(!sample||(id_!=lastSaveFace&&int(sample>>3)!=pass))continue;
     int px=left+x,py=top+y;
     if(px>=r.x+r.w||py>=r.y+r.h)continue;
     auto& dst=pixels_[py*faceSize+px];
     dst=blend(dst,pass?ink:rgb(0x120f23),sample&7);
    }
   }
  }
 }
}

void FaceArtwork::update(FaceRect bounds,std::int64_t life){
 if(hasScore_&&life==lastLife_)return;
 if(id_==flightDeckFace){
  auto units=[](std::int64_t v){return static_cast<int>(std::clamp<std::int64_t>(v,0,60));};
  gauge(hasScore_?units(lastLife_):-1,units(life));
 }
 restore(bounds);
 digits(bounds,std::to_string(life));
 invalidate(bounds);
 lastLife_=life;
 hasScore_=true;
}
}
