#pragma once
#include "FaceLayouts.hpp"
#include "lvgl.h"
#include <cstdint>
#include <memory>
#include <string>

namespace mtg {
// One decoded RGB565 layer for the active face. Labels, touch controls and
// telemetry stay on top, so changing counters never re-rasterizes the scene.
class FaceArtwork {
public:
 static bool supports(unsigned id);
 bool attach(lv_obj_t* parent,unsigned id);
 void update(FaceRect bounds,std::int64_t life);
private:
 void restore(FaceRect rect);
 void invalidate(FaceRect rect);
 void gauge(int before,int after);
 void digits(FaceRect bounds,const std::string& text);
 std::unique_ptr<std::uint16_t[]> pixels_;
 lv_image_dsc_t source_{};
 lv_obj_t* image_=nullptr;
 const std::uint8_t* indices_=nullptr;
 std::array<std::uint16_t,256> palette_{};
 unsigned id_=0;
 std::int64_t lastLife_=0;
 bool hasScore_=false;
};
}
