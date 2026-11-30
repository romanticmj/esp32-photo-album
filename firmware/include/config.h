#pragma once


namespace config {
constexpr int kWidth = 800, kHeight = 480;
constexpr int kSidebarX = 557, kSidebarY = 16, kSidebarWidth = 233, kSidebarHeight = 448;
constexpr int kKeyPin = 4, kBootPin = 0;
constexpr int kSda = 47, kScl = 48;
constexpr int kRefreshHour = 1;
constexpr const char* kTimezone = "CST-8";
constexpr int kWifiTimeoutMs = 20000, kTimeTimeoutMs = 15000;
constexpr int kMaxPhotos = 2000;
constexpr int kPhotoReminderRemaining = 7;
constexpr int kLowBatteryPercent = 20;
constexpr bool kRotate180 = true;  // Official PhotoPainter mounting orientation.
}

