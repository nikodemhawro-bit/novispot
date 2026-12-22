#include <M5Cardputer.h>
#include <SPI.h>
#include <SD.h>
#include <vector>
#include <math.h>
#include "audio_engine.h"
#include "navidrome_client.h"

// NoviSpot Cardputer ADV.
// Keys: L = lyrics, Fn+. = down, Fn+; = up, Enter = select, Esc = back.
// Local playback uses ESP8266Audio; Navidrome streams use the same decoder.

namespace {
constexpr int SD_SCK = 40;
constexpr int SD_MISO = 39;
constexpr int SD_MOSI = 14;
constexpr int SD_CS = 12;

enum class Screen : uint8_t { Player, Browser, Lyrics, Search };
enum class BrowserMode : uint8_t { Playlists, Tracks };

struct LyricLine {
  uint32_t timeMs;
  String text;
};

Screen screen = Screen::Player;
BrowserMode browserMode = BrowserMode::Playlists;
bool sdReady = false;
bool lyricsAvailable = false;
uint8_t selected = 0;
size_t currentTrackIndex = 0;
int lastLyricsLine = -2;
uint32_t lastUiUpdate = 0;
uint8_t playerVolume = 190;
String currentTrack;
String currentTrackPath;
String currentPlaylist;
std::vector<String> playlists;
std::vector<String> tracks;
std::vector<NavidromeSong> remoteSongs;
bool remoteMode = false;
String navidromeStatus = "Press R to connect";
String navidromeQuery;
std::vector<LyricLine> lyricLines;

bool isAudioFile(const String& name) {
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".mp3") || lower.endsWith(".wav");
}

String basePath(const String& path) {
  int dot = path.lastIndexOf('.');
  return dot >= 0 ? path.substring(0, dot) : path;
}

void scanPlaylists() {
  playlists.clear();
  playlists.push_back("All Songs");
  if (!sdReady) return;
  File dir = SD.open("/Playlists");
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    return;
  }
  File entry = dir.openNextFile();
  while (entry) {
    String name = String(entry.name());
    String lower = name;
    lower.toLowerCase();
    if (!entry.isDirectory() && lower.endsWith(".m3u")) {
      playlists.push_back(name);
    }
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();
}

void scanTracks() {
  tracks.clear();
  if (!sdReady) return;
  File dir = SD.open("/Music");
  bool musicFolder = dir && dir.isDirectory();
  if (!musicFolder) {
    if (dir) dir.close();
    dir = SD.open("/");
  }
  if (!dir) return;
  File entry = dir.openNextFile();
  while (entry) {
    String name = String(entry.name());
    if (!entry.isDirectory() && isAudioFile(name)) {
      tracks.push_back(name.startsWith("/") ? name : (musicFolder ? "/Music/" + name : "/" + name));
    }
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();
}

void loadPlaylist(const String& playlistPath) {
  tracks.clear();
  File file = SD.open(playlistPath);
  if (!file) return;
  while (file.available()) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.length() == 0 || line.startsWith("#")) continue;
    if (line.startsWith("/")) {
      tracks.push_back(line);
    } else {
      String path = "/Music/" + line;
      if (SD.exists(path)) tracks.push_back(path);
      else if (SD.exists("/" + line)) tracks.push_back("/" + line);
    }
  }
  file.close();
}

bool loadRemoteLyrics(const NavidromeSong& song) {
  lyricLines.clear();
  std::vector<NavidromeLyricLine> remoteLines;
  String error;
  if (!navidromeGetLyrics(song.id, remoteLines, error)) {
    lyricsAvailable = false;
    lastLyricsLine = -2;
    return false;
  }
  for (const auto& line : remoteLines) {
    lyricLines.push_back({line.timeMs, line.text});
  }
  lyricsAvailable = !lyricLines.empty();
  lastLyricsLine = -2;
  return lyricsAvailable;
}

bool loadLyrics(const String& audioPath) {
  lyricLines.clear();
  String lrcPath = basePath(audioPath) + ".lrc";
  File file = SD.open(lrcPath);
  if (!file) return false;

  while (file.available()) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.length() < 2 || line[0] != '[') continue;
    int close = line.indexOf(']');
    if (close < 0) continue;
    String stamp = line.substring(1, close);
    int colon = stamp.indexOf(':');
    int dot = stamp.indexOf('.');
    if (colon < 0) continue;
    int minutes = stamp.substring(0, colon).toInt();
    int seconds = (dot >= 0 ? stamp.substring(colon + 1, dot)
                            : stamp.substring(colon + 1)).toInt();
    uint32_t fractionMs = 0;
    if (dot >= 0) {
      String fraction = stamp.substring(dot + 1);
      fractionMs = fraction.toInt();
      if (fraction.length() == 1) fractionMs *= 100;
      else if (fraction.length() == 2) fractionMs *= 10;
      else if (fraction.length() > 3) fractionMs /= (uint32_t)pow(10, fraction.length() - 3);
    }
    uint32_t timeMs = (minutes * 60UL + seconds) * 1000UL + fractionMs;
    String text = line.substring(close + 1);
    LyricLine item{timeMs, text};
    lyricLines.push_back(item);
  }
  file.close();
  return !lyricLines.empty();
}

void drawHeader(const char* label) {
  auto& d = M5Cardputer.Display;
  d.setTextSize(1);
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setCursor(7, 5);
  d.print("NOVISPOT");
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(178, 5);
  d.print(label);
  d.drawFastHLine(7, 18, 226, TFT_DARKGREY);
}

void drawPlayer() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  drawHeader("PLAYER");
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.setTextSize(2);
  d.setCursor(10, 34);
  String title = currentTrack.length() ? currentTrack : "NoviSpot";
  if (title.length() > 18) title = title.substring(0, 15) + "...";
  d.print(title);
  d.setTextSize(1);
  d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  d.setCursor(10, 59);
  d.print(remoteMode ? "NAVIDROME / WI-FI" : (sdReady ? "SD READY" : "INSERT microSD"));
  d.setCursor(10, 75);
  d.print(audioIsPaused() ? "PAUSED" : (audioIsPlaying() ? "PLAYING" : "READY"));
  d.drawFastHLine(10, 96, 220, TFT_DARKGREY);
  int progressWidth = (int)audioProgressPercent() * 220 / 100;
  if (progressWidth > 0) d.drawFastHLine(10, 96, progressWidth, TFT_GREEN);
  uint32_t elapsed = audioElapsedMs();
  char timeText[12];
  snprintf(timeText, sizeof(timeText), "%02lu:%02lu", (unsigned long)(elapsed / 60000), (unsigned long)((elapsed / 1000) % 60));
  d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  d.setCursor(10, 102);
  d.print(timeText);
  d.setTextColor(lyricsAvailable ? TFT_GREEN : TFT_DARKGREY, TFT_BLACK);
  d.setCursor(8, 108);
  d.print("L: LYRICS");
  // Keep every hint inside the 240x135 Cardputer display.
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setCursor(119, 108);
  d.print("R: NAVIDROME");
  d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  d.setCursor(8, 120);
  d.print("DOWN: MUSIC   SPACE: PLAY");
  // Playlist name is shown in the player title/status, not on this crowded footer.
}

void drawBrowser() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  drawHeader("MUSIC");
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setCursor(9, 25);
  d.print(browserMode == BrowserMode::Playlists ? "PLAYLISTS" : "TRACKS");
  d.drawFastHLine(8, 38, 224, TFT_DARKGREY);

  const auto& items = browserMode == BrowserMode::Playlists ? playlists : tracks;
  if (browserMode == BrowserMode::Tracks && remoteMode) {
    if (remoteSongs.empty()) {
      d.setTextColor(TFT_YELLOW, TFT_BLACK);
      d.setCursor(10, 54);
      d.print(navidromeStatus.substring(0, 30));
    } else {
      size_t firstRemote = selected > 3 ? selected - 3 : 0;
      for (size_t i = firstRemote; i < remoteSongs.size() && i < firstRemote + 4; ++i) {
        int y = 47 + (i - firstRemote) * 17;
        if (i == selected) {
          d.fillRoundRect(7, y - 2, 226, 15, 3, TFT_DARKGREEN);
          d.setTextColor(TFT_WHITE, TFT_DARKGREEN);
        } else d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        String label = remoteSongs[i].artist + " - " + remoteSongs[i].title;
        if (label.length() > 31) label = label.substring(0, 28) + "...";
        d.setCursor(13, y);
        d.print(label);
      }
    }
  } else if (!sdReady) {
    d.setTextColor(TFT_YELLOW, TFT_BLACK);
    d.setCursor(10, 54);
    d.print("Insert microSD card");
  } else if (items.empty()) {
    d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    d.setCursor(10, 54);
    d.print(browserMode == BrowserMode::Playlists
                ? "No /Playlists/*.m3u found"
                : "No audio files found");
  } else {
    size_t first = selected > 3 ? selected - 3 : 0;
    for (size_t i = first; i < items.size() && i < first + 4; ++i) {
      int y = 47 + (i - first) * 17;
      if (i == selected) {
        d.fillRoundRect(7, y - 2, 226, 15, 3, TFT_DARKGREEN);
        d.setTextColor(TFT_WHITE, TFT_DARKGREEN);
      } else {
        d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
      }
      String label = items[i];
      int slash = label.lastIndexOf('/');
      if (slash >= 0) label = label.substring(slash + 1);
      if (label.length() > 31) label = label.substring(0, 28) + "...";
      d.setCursor(13, y);
      d.print(label);
    }
  }
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(8, 119);
  d.print(remoteMode ? "NAVIDROME  W/S: MOVE ENTER: PLAY" : "W/S: MOVE  ENTER: OPEN");
}

void drawLyrics() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  drawHeader("LYRICS");
  if (!lyricsAvailable || lyricLines.empty()) {
    d.setTextColor(TFT_YELLOW, TFT_BLACK);
    d.setCursor(9, 48);
    d.print("No .LRC file found");
    d.setTextColor(TFT_DARKGREY, TFT_BLACK);
    d.setCursor(9, 65);
    d.print("Place matching file on SD");
    return;
  }
  int active = 0;
  uint32_t nowMs = audioElapsedMs();
  for (size_t i = 0; i < lyricLines.size(); ++i) {
    if (lyricLines[i].timeMs <= nowMs) active = (int)i;
    else break;
  }
  for (int row = -1; row <= 1; ++row) {
    int index = active + row;
    if (index < 0 || index >= (int)lyricLines.size()) continue;
    String text = lyricLines[index].text;
    if (text.length() > 34) text = text.substring(0, 31) + "...";
    d.setTextColor(row == 0 ? TFT_GREEN : TFT_DARKGREY, TFT_BLACK);
    d.setCursor(8, 48 + (row + 1) * 23);
    d.print(text);
  }
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(9, 119);
  d.print("L: BACK");
}

void drawSearch() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  drawHeader("NAVIDROME");
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setCursor(9, 30);
  d.print("SEARCH YOUR MUSIC");
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.drawRoundRect(8, 48, 224, 25, 4, TFT_DARKGREEN);
  d.setCursor(14, 57);
  d.print(navidromeQuery.length() ? navidromeQuery : "Type artist or song...");
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(9, 91);
  d.print("ENTER: SEARCH");
  d.setCursor(9, 108);
  d.print("ESC: BACK");
}
void render() {
  if (screen == Screen::Browser) drawBrowser();
  else if (screen == Screen::Lyrics) drawLyrics();
  else if (screen == Screen::Search) drawSearch();
  else drawPlayer();
}

void openSelected() {
  if (browserMode == BrowserMode::Playlists) {
    if (selected >= playlists.size()) return;
    currentPlaylist = playlists[selected];
    if (currentPlaylist == "All Songs") {
      scanTracks();
    } else {
      String path = currentPlaylist.startsWith("/")
                        ? currentPlaylist
                        : "/Playlists/" + currentPlaylist;
      loadPlaylist(path);
    }
    browserMode = BrowserMode::Tracks;
    selected = 0;
  } else if (remoteMode) {
    if (selected >= remoteSongs.size()) return;
    const NavidromeSong& song = remoteSongs[selected];
    currentTrack = song.artist + " - " + song.title;
    currentTrackPath = "";
    currentPlaylist = "Navidrome";
    loadRemoteLyrics(song);
    if (audioPlayUrl(navidromeStreamUrl(song.id))) screen = Screen::Player;
    else navidromeStatus = "Stream failed";
  } else {
    if (selected >= tracks.size()) return;
    currentTrackIndex = selected;
    currentTrackPath = tracks[selected];
    currentTrack = currentTrackPath.substring(currentTrackPath.lastIndexOf('/') + 1);
    lyricsAvailable = loadLyrics(currentTrackPath);
    lastLyricsLine = -2;
    if (audioPlayFile(currentTrackPath)) screen = Screen::Player;
  }
}

}  // namespace

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg);
  // Native Cardputer ADV landscape: 240x135. Rotation 1 makes it portrait (135x240).
  M5Cardputer.Display.setRotation(0);
  M5Cardputer.Display.setBrightness(100);

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  sdReady = SD.begin(SD_CS, SPI, 25000000);
  audioEngineBegin(SD);
  if (sdReady) {
    scanPlaylists();
    scanTracks();
  }
  render();
}

void loop() {
  M5Cardputer.update();
  audioEngineLoop();
  bool playbackFinished = audioTakeFinished();
  if (playbackFinished && remoteMode && !remoteSongs.empty()) {
    selected = (selected + 1) % remoteSongs.size();
    const NavidromeSong& song = remoteSongs[selected];
    currentTrack = song.artist + " - " + song.title;
    audioPlayUrl(navidromeStreamUrl(song.id));
    render();
  } else if (playbackFinished && !tracks.empty()) {
    currentTrackIndex = (currentTrackIndex + 1) % tracks.size();
    currentTrackPath = tracks[currentTrackIndex];
    currentTrack = currentTrackPath.substring(currentTrackPath.lastIndexOf("/") + 1);
    lyricsAvailable = loadLyrics(currentTrackPath);
    audioPlayFile(currentTrackPath);
    render();
  }

  // The upstream Cardputer library's isChange() compares only the number
  // of held keys. Two different keys pressed with the same count can be missed.
  // Compare the actual HID key set so every physical key transition is handled.
  static String lastKeySignature;
  auto state = M5Cardputer.Keyboard.keysState();
  String keySignature;
  for (uint8_t key : state.hid_keys) {
    keySignature += String(key, HEX);
    keySignature += ',';
  }
  if (keySignature.length() && keySignature != lastKeySignature) {

    bool menuKeyPressed = false;
    for (char key : state.word) {
      if (key == 'm' || key == 'M') menuKeyPressed = true;
    }
    if (state.down || menuKeyPressed) {
      if (screen == Screen::Browser) {
        screen = Screen::Player;
      } else {
        screen = Screen::Browser;
        browserMode = BrowserMode::Playlists;
        selected = 0;
      }
      render();
      delay(120);
      lastKeySignature = keySignature;
      return;
    }
    if (state.left && screen == Screen::Player && remoteMode && !remoteSongs.empty()) {
      selected = selected == 0 ? remoteSongs.size() - 1 : selected - 1;
      const NavidromeSong& song = remoteSongs[selected];
      currentTrack = song.artist + " - " + song.title;
      audioPlayUrl(navidromeStreamUrl(song.id));
      render();
      delay(100);
      return;
    }
    if (state.left && screen == Screen::Player && !tracks.empty()) {
      currentTrackIndex = currentTrackIndex == 0 ? tracks.size() - 1 : currentTrackIndex - 1;
      currentTrackPath = tracks[currentTrackIndex];
      currentTrack = currentTrackPath.substring(currentTrackPath.lastIndexOf('/') + 1);
      lyricsAvailable = loadLyrics(currentTrackPath);
      audioPlayFile(currentTrackPath);
      render();
      delay(100);
      return;
    }
    if (state.right && screen == Screen::Player && remoteMode && !remoteSongs.empty()) {
      selected = (selected + 1) % remoteSongs.size();
      const NavidromeSong& song = remoteSongs[selected];
      currentTrack = song.artist + " - " + song.title;
      audioPlayUrl(navidromeStreamUrl(song.id));
      render();
      delay(100);
      return;
    }
    if (state.right && screen == Screen::Player && !tracks.empty()) {
      currentTrackIndex = (currentTrackIndex + 1) % tracks.size();
      currentTrackPath = tracks[currentTrackIndex];
      currentTrack = currentTrackPath.substring(currentTrackPath.lastIndexOf('/') + 1);
      lyricsAvailable = loadLyrics(currentTrackPath);
      audioPlayFile(currentTrackPath);
      render();
      delay(100);
      return;
    }
    if (state.up || state.esc) {
      if (screen == Screen::Browser && browserMode == BrowserMode::Tracks) {
        browserMode = BrowserMode::Playlists;
        selected = 0;
      } else {
        screen = Screen::Player;
      }
      render();
      delay(120);
      return;
    }
    if (state.word.size()) {
      for (char c : state.word) {
        if ((c == 'r' || c == 'R') && screen == Screen::Player) {
          navidromeStatus = "Connecting Wi-Fi...";
          render();
          if (navidromeConnectWifi()) {
            navidromeQuery = "";
            screen = Screen::Search;
          } else navidromeStatus = "Wi-Fi connection failed";
          render();
        } else if (screen == Screen::Search) {
          if (c >= 32 && c <= 126 && navidromeQuery.length() < 48) {
            navidromeQuery += c;
          }
          render();
        }

        if ((c == '+' || c == '=') && screen == Screen::Player) {
          playerVolume = playerVolume > 235 ? 255 : playerVolume + 20;
          audioSetVolume(playerVolume);
        } else if ((c == '-' || c == '_') && screen == Screen::Player) {
          playerVolume = playerVolume < 20 ? 0 : playerVolume - 20;
          audioSetVolume(playerVolume);
        } else if (c == 'l' || c == 'L') {
          if (screen == Screen::Player) screen = Screen::Lyrics;
          else if (screen == Screen::Lyrics) screen = Screen::Player;
          render();
        }
      }
    }
    if (state.backspace && screen == Screen::Search) {
      if (navidromeQuery.length()) navidromeQuery.remove(navidromeQuery.length() - 1);
      render();
    }
    if (state.enter && screen == Screen::Search) {
      navidromeStatus = "Searching...";
      render();
      std::vector<NavidromeSong> found;
      String error;
      if (navidromeSearchSongs(navidromeQuery, found, error)) {
        remoteSongs = found;
        remoteMode = true;
        browserMode = BrowserMode::Tracks;
        selected = 0;
        screen = Screen::Browser;
        navidromeStatus = found.empty() ? "No matching songs" : "Songs loaded";
      } else {
        navidromeStatus = error;
      }
      render();
    }
    if (state.enter && screen == Screen::Browser) {
      openSelected();
      render();
    }
    if (state.space && screen == Screen::Player) {
      audioTogglePause();
      render();
    }
    for (char c : state.word) {
      if (screen == Screen::Player && (c == 'n' || c == 'N') && remoteMode && !remoteSongs.empty()) {
        selected = (selected + 1) % remoteSongs.size();
        const NavidromeSong& song = remoteSongs[selected];
        currentTrack = song.artist + " - " + song.title;
        audioPlayUrl(navidromeStreamUrl(song.id));
        render();
      } else if (screen == Screen::Player && (c == 'n' || c == 'N') && !tracks.empty()) {
        currentTrackIndex = (currentTrackIndex + 1) % tracks.size();
        currentTrackPath = tracks[currentTrackIndex];
        currentTrack = currentTrackPath.substring(currentTrackPath.lastIndexOf("/") + 1);
        lyricsAvailable = loadLyrics(currentTrackPath);
        audioPlayFile(currentTrackPath);
        render();
      } else if (screen == Screen::Player && (c == 'p' || c == 'P') && remoteMode && !remoteSongs.empty()) {
        selected = selected == 0 ? remoteSongs.size() - 1 : selected - 1;
        const NavidromeSong& song = remoteSongs[selected];
        currentTrack = song.artist + " - " + song.title;
        audioPlayUrl(navidromeStreamUrl(song.id));
        render();
      } else if (screen == Screen::Player && (c == 'p' || c == 'P') && !tracks.empty()) {
        currentTrackIndex = currentTrackIndex == 0 ? tracks.size() - 1 : currentTrackIndex - 1;
        currentTrackPath = tracks[currentTrackIndex];
        currentTrack = currentTrackPath.substring(currentTrackPath.lastIndexOf("/") + 1);
        lyricsAvailable = loadLyrics(currentTrackPath);
        audioPlayFile(currentTrackPath);
        render();
      }
    }
    if (screen == Screen::Browser && state.word.size()) {
      for (char c : state.word) {
        size_t count = (browserMode == BrowserMode::Tracks && remoteMode) ? remoteSongs.size() :
                       (browserMode == BrowserMode::Playlists ? playlists.size() : tracks.size());
        if ((c == 'w' || c == 'W') && selected > 0) --selected;
        if ((c == 's' || c == 'S') && selected + 1 < count) ++selected;
      }
      render();
    }
    lastKeySignature = keySignature;
  }
  if (!M5Cardputer.Keyboard.isPressed()) lastKeySignature = "";
  if (screen == Screen::Lyrics && millis() - lastUiUpdate > 120) {
    lastUiUpdate = millis();
    int active = 0;
    uint32_t nowMs = audioElapsedMs();
    for (size_t i = 0; i < lyricLines.size(); ++i) {
      if (lyricLines[i].timeMs <= nowMs) active = (int)i;
      else break;
    }
    if (active != lastLyricsLine) {
      lastLyricsLine = active;
      drawLyrics();
    }
  }
  if (screen == Screen::Player && millis() - lastUiUpdate > 500 && audioIsPlaying()) {
    lastUiUpdate = millis();
    drawPlayer();
  }
  delay(1);
}
