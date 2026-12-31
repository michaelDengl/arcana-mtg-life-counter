#pragma once
#include <array>
namespace mtg {
// Keep retained designs in place. These five IDs replace retired faces in 0.17.12.
inline constexpr unsigned redSunFace=1, oathkeeperFace=2, criticalHitFace=5, flightDeckFace=6, lastSaveFace=9;
inline constexpr unsigned afterDarkFace=12;
inline constexpr unsigned cinderHexFace=13;
inline constexpr unsigned faceDesignCount=cinderHexFace+1;
inline constexpr unsigned defaultFaceDesign=0;
inline constexpr unsigned defaultBrightness=100;
inline constexpr unsigned duelColorCount=8;
inline constexpr std::array<unsigned,2> defaultDuelColors{0,1};
}
