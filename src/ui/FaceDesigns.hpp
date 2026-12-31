#pragma once
#include <array>
#include "core/DeviceSettings.hpp"
namespace mtg {
// Shared desktop and firmware catalog; IDs are persisted in the device profile.
struct FaceDesign {
 const char* name;const char* description;
 unsigned background,surface,accent,secondary,gain,loss,ink,muted;
};
inline constexpr std::array<FaceDesign,faceDesignCount> faceDesigns{{
 {"Original","The current ARCANA face, unchanged.",0x07131e,0x0b2130,0x00d8ff,0x00e5b1,0x00e5b1,0xff3e70,0xf5fbff,0x81a5b7},
 {"Red Sun","Mount Fuji and an indigo seascape beneath a vermilion sun.",0x071527,0x102539,0xffc361,0x84e5ce,0x84e5ce,0xfff0d2,0xfff0d2,0x89abc7},
 {"Oathkeeper","A Celtic knotwork medallion in emerald and gold.",0x08190f,0x03170f,0xe7b759,0x66d2aa,0x8dffcc,0x3af2a6,0xfff1ba,0xb7b888},
 {"Neon Circuit","A three-digit dashboard with settings above the display.",0x090f12,0x101a20,0xc5f15b,0x9d83ff,0xc5f15b,0xe389cf,0xedf8e7,0x859696},
 {"Citrus Relay","Vertical life control between two complete counter rails.",0x0b211f,0x14342b,0xf4df71,0x77cfc3,0x95dfb7,0xffa271,0xfff9df,0x8cac9f},
 {"Critical Hit","Oversized comic lettering on a halftone burst.",0x180e26,0x120f23,0xffdf28,0x00dfef,0x00dfef,0xff3477,0xfff7df,0xf9bdf0},
 {"Flight Deck","An amber instrument gauge that fills at 60 life.",0x101316,0x1c2022,0xff601d,0x96ebf4,0x96ebf4,0xff601d,0xf7f1dd,0x91989b},
 {"Prism","Split flip-card digits with both counters above the life display.",0x120f26,0x201c39,0xba9bff,0x68d7e8,0x8ee6d5,0xf493cf,0xf3edff,0xa09bbc},
 {"Obsidian","Oversized typography with settings at the bottom.",0x090b0d,0x101316,0xe2e7e9,0xe5ad62,0xc7d1d2,0xe4a293,0xf4f6f6,0x7c898f},
 {"Last Save","Pixel hearts and a moonlit castle on the horizon.",0x160d32,0x20133e,0xaf8df1,0x84f9cc,0x84f9cc,0xfe347a,0xfff3ce,0xaf8df1},
 {"Ember Forge","Copper hardware, rivets and a bold instrument bezel.",0x171413,0x262320,0xf2a05f,0x8b9da1,0xe5bd70,0xec8070,0xf6e9d7,0xb3a492},
 {"Mana Confluence","Ivory, bronze and the five mana colours around a spell-circle dial.",0x15130f,0x242019,0xc8aa73,0x79b4d2,0x83b78e,0xd97760,0xf4ead5,0xa59a86},
 {"After Dark","Two retro fantasy pin-ups frame an ivory life display.",0x180c17,0x281524,0xf5c987,0xcb9adb,0xafe3c0,0xffa3a5,0xffefd9,0xd6b6c3},
 {"Cinder & Hex","Two original mages in the forge heat, framed by violet and amber.",0x210d15,0x301421,0xffb570,0xc68dff,0xffc58c,0xe3b5ff,0xfff3e7,0xd2b6bc}
}};
}
