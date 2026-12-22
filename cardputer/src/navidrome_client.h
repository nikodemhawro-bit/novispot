#pragma once
#include <Arduino.h>
#include <vector>

struct NavidromeLyricLine {
  uint32_t timeMs;
  String text;
};

struct NavidromeSong {
  String id;
  String title;
  String artist;
  uint32_t durationSeconds = 0;
};

bool navidromeConnectWifi();
bool navidromeWifiConnected();
bool navidromeSearchSongs(const String& query, std::vector<NavidromeSong>& songs, String& error);
String navidromeStreamUrl(const String& songId);
bool navidromeGetLyrics(const String& songId, std::vector<NavidromeLyricLine>& lines, String& error);
