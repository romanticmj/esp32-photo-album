#pragma once
#include <cstddef>
#ifndef ALBUM_PANEL
#define ALBUM_PANEL 73
#endif
namespace config {
#if ALBUM_PANEL == 4
constexpr int kWidth=600,kHeight=400,kSidebarX=418,kSidebarY=12,kSidebarWidth=175,kSidebarHeight=376;
constexpr bool kPhotoPainter=false,kNativePortrait=true,kRotate180=false;
constexpr const char* kProfile="e6_4in";
constexpr size_t kMaxJpegBytes=3*1024*1024;
#elif ALBUM_PANEL == 73
constexpr int kWidth=800,kHeight=480,kSidebarX=557,kSidebarY=16,kSidebarWidth=233,kSidebarHeight=448;
constexpr bool kPhotoPainter=true,kNativePortrait=false,kRotate180=true;
constexpr const char* kProfile="photopainter";
constexpr size_t kMaxJpegBytes=3*1024*1024;
#elif ALBUM_PANEL == 133
constexpr int kWidth=1600,kHeight=1200,kSidebarX=1114,kSidebarY=32,kSidebarWidth=466,kSidebarHeight=1136;
constexpr bool kPhotoPainter=false,kNativePortrait=true,kRotate180=false;
constexpr const char* kProfile="e6_13in3";
constexpr size_t kMaxJpegBytes=2*1024*1024;
#else
#error Unsupported ALBUM_PANEL
#endif
constexpr int kNativeWidth=kNativePortrait?kHeight:kWidth,kNativeHeight=kNativePortrait?kWidth:kHeight;
constexpr size_t kFramebufferBytes=size_t(kWidth)*kHeight/2;
constexpr int kKeyPin=4,kBootPin=0,kSda=47,kScl=48,kSdClk=39,kSdCmd=41,kSdD0=40;
constexpr int kEpdDc=8,kEpdCs=9,kEpdSck=10,kEpdMosi=11,kEpdRst=12,kEpdBusy=13,kEpdPower=14,kEpdSlaveCs=15;
constexpr int kRefreshHour=1,kWifiTimeoutMs=20000,kTimeTimeoutMs=15000,kMaxPhotos=2000,kPhotoReminderRemaining=7,kLowBatteryPercent=20;
constexpr const char* kTimezone="CST-8";
}
