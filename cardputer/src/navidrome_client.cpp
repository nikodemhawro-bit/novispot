#include "navidrome_client.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <mbedtls/md5.h>
#if __has_include("config.h")
#include "config.h"
#else
#include "../config.example.h"
#endif

#ifndef NOVISPOT_WIFI_SSID
#define NOVISPOT_WIFI_SSID "YOUR_WIFI_NAME"
#endif
#ifndef NOVISPOT_WIFI_PASSWORD
#define NOVISPOT_WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#endif
#ifndef NOVISPOT_NAVIDROME_URL
#define NOVISPOT_NAVIDROME_URL "http://192.168.1.100:4533"
#endif
#ifndef NOVISPOT_NAVIDROME_USER
#define NOVISPOT_NAVIDROME_USER "YOUR_NAVIDROME_USERNAME"
#endif
#ifndef NOVISPOT_NAVIDROME_PASSWORD
#define NOVISPOT_NAVIDROME_PASSWORD "YOUR_NAVIDROME_PASSWORD"
#endif

namespace {
constexpr char API_VERSION[] = "1.16.1";
constexpr char CLIENT_NAME[] = "NoviSpot-Cardputer";
String baseUrl() {
  String value = NOVISPOT_NAVIDROME_URL;
  while (value.endsWith("/")) value.remove(value.length() - 1);
  return value;
}
String urlEncode(const String& input) {
  const char* hex = "0123456789ABCDEF";
  String out;
  for (size_t i = 0; i < input.length(); ++i) {
    uint8_t c = static_cast<uint8_t>(input[i]);
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
      out += static_cast<char>(c);
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 0x0F];
    }
  }
  return out;
}
String md5Hex(const String& value) {
  uint8_t digest[16];
  mbedtls_md5(reinterpret_cast<const unsigned char*>(value.c_str()), value.length(), digest);
  static const char hex[] = "0123456789abcdef";
  char result[33];
  for (int i = 0; i < 16; ++i) {
    result[i * 2] = hex[digest[i] >> 4];
    result[i * 2 + 1] = hex[digest[i] & 0x0F];
  }
  result[32] = 0;
  return String(result);
}
String nonce() {
  char value[9];
  snprintf(value, sizeof(value), "%08lx", static_cast<unsigned long>(esp_random()));
  return String(value);
}
String authQuery() {
  String salt = nonce();
  String token = md5Hex(String(NOVISPOT_NAVIDROME_PASSWORD) + salt);
  return "u=" + urlEncode(NOVISPOT_NAVIDROME_USER) +
         "&t=" + token + "&s=" + salt +
         "&v=" + API_VERSION + "&c=" + CLIENT_NAME + "&f=json";
}
bool getJson(const String& path, JsonDocument& doc, String& error) {
  if (WiFi.status() != WL_CONNECTED) {
    error = "Wi-Fi disconnected";
    return false;
  }
  HTTPClient http;
  String url = baseUrl() + "/rest/" + path + (path.indexOf('?') >= 0 ? "&" : "?") + authQuery();
  http.setTimeout(12000);
  if (!http.begin(url)) {
    error = "Cannot open Navidrome URL";
    return false;
  }
  int status = http.GET();
  if (status != HTTP_CODE_OK) {
    error = "HTTP " + String(status);
    http.end();
    return false;
  }
  DeserializationError parseError = deserializeJson(doc, http.getStream());
  http.end();
  if (parseError) {
    error = "Invalid Navidrome response";
    return false;
  }
  JsonObject response = doc["subsonic-response"];
  if (response.isNull()) {
    error = "Missing Subsonic response";
    return false;
  }
  if (response["status"] != "ok") {
    error = String((const char*)(response["error"]["message"] | "Navidrome API error"));
    return false;
  }
  return true;
}
}

bool navidromeConnectWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.mode(WIFI_STA);
  WiFi.begin(NOVISPOT_WIFI_SSID, NOVISPOT_WIFI_PASSWORD);
  uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) {
    delay(250);
  }
  return WiFi.status() == WL_CONNECTED;
}
bool navidromeWifiConnected() { return WiFi.status() == WL_CONNECTED; }

bool navidromeSearchSongs(const String& query, std::vector<NavidromeSong>& songs, String& error) {
  songs.clear();
  JsonDocument doc;
  String path = "search3.view?query=" + urlEncode(query) + "&songCount=100&albumCount=0&artistCount=0";
  if (!getJson(path, doc, error)) return false;
  JsonArray results = doc["subsonic-response"]["searchResult3"]["song"].as<JsonArray>();
  for (JsonObject item : results) {
    NavidromeSong song;
    song.id = item["id"] | "";
    song.title = item["title"] | "Unknown title";
    song.artist = item["artist"] | "Unknown artist";
    song.durationSeconds = item["duration"] | 0;
    if (song.id.length()) songs.push_back(song);
  }
  return true;
}

String navidromeStreamUrl(const String& songId) {
  return baseUrl() + "/rest/stream.view?" + authQuery() + "&id=" + urlEncode(songId);
}

bool navidromeGetLyrics(const String& songId, std::vector<NavidromeLyricLine>& lines, String& error) {
  lines.clear();
  JsonDocument doc;
  String path = "getLyricsBySongId.view?id=" + urlEncode(songId);
  if (!getJson(path, doc, error)) return false;

  JsonArray groups = doc["subsonic-response"]["lyricsList"]["structuredLyrics"].as<JsonArray>();
  if (groups.isNull() || groups.size() == 0) {
    error = "No lyrics available for this song";
    return false;
  }

  // Prefer a synchronized lyric group when the server provides one.
  JsonObject chosen;
  for (JsonObject group : groups) {
    if (group["synced"] | false) {
      chosen = group;
      break;
    }
  }
  if (chosen.isNull()) chosen = groups[0];

  JsonArray lyricRows = chosen["line"].as<JsonArray>();
  for (JsonObject row : lyricRows) {
    String value = row["value"] | "";
    if (!value.length()) continue;
    // OpenSubsonic lyric line start values are milliseconds.
    uint32_t startMs = row["start"] | 0;
    lines.push_back({startMs, value});
  }
  if (lines.empty()) {
    error = "No lyric lines returned";
    return false;
  }
  return true;
}
