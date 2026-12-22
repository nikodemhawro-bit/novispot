#include <M5Cardputer.h>
#include <SPI.h>
#include <SD.h>
#include <vector>

// NoviSpot Cardputer ADV.
// Keys: L = lyrics, Fn+. = down, Fn+; = up, Enter = select, Esc = back.
// This milestone implements the display, SD discovery, M3U playlist browsing
// and LRC parsing. Actual MP3 decoding/streaming is a separate audio milestone.

namespace {
constexpr int SD_SCK = 40;
constexpr int SD_MISO = 39;
constexpr int SD_MOSI = 14;
constexpr int SD_CS = 12;

enum class Screen : uint8_t { Player, Browser, Lyrics };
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
String currentTrack;
String currentTrackPath;
String currentPlaylist;
std::vector<String> playlists;
std::vector<String> tracks;
std::vector<LyricLine> lyricLines;

bool isAudioFile(const String& name) {
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".mp3") || lower.endsWith(".wav") ||
         lower.endsWith(".flac") || lower.endsWith(".ogg");
}

String basePath(const String& path) {
  int dot = path.lastIndexOf('.');
  return dot >= 0 ? path.substring(0, dot) : path;
}

void scanPlaylists() {
  playlists.clear();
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
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    dir = SD.open("/");
  }
  if (!dir) return;
  File entry = dir.openNextFile();
  while (entry) {
    String name = String(entry.name());
    if (!entry.isDirectory() && isAudioFile(name)) tracks.push_back(name);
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
    int centiseconds = dot >= 0 ? stamp.substring(dot + 1).toInt() : 0;
    uint32_t timeMs = (minutes * 60UL + seconds) * 1000UL + centiseconds * 10UL;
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
  d.print(currentTrack.length() ? currentTrack : "NoviSpot");
  d.setTextSize(1);
  d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  d.setCursor(10, 59);
  d.print(sdReady ? "SD READY" : "INSERT microSD");
  d.setCursor(10, 75);
  d.print("Audio engine: next milestone");
  d.drawFastHLine(10, 96, 220, TFT_DARKGREY);
  d.setTextColor(lyricsAvailable ? TFT_GREEN : TFT_DARKGREY, TFT_BLACK);
  d.setCursor(8, 108);
  d.print("L: LYRICS");
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setCursor(119, 108);
  d.print("DOWN: MUSIC");
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(8, 124);
  d.print(currentPlaylist.length() ? currentPlaylist : "No playlist selected");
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
  if (!sdReady) {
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
    for (uint8_t i = 0; i < items.size() && i < 4; ++i) {
      int y = 47 + i * 17;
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
  d.print("W/S: MOVE  ENTER: OPEN");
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
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setCursor(9, 29);
  d.print("LRC LOADED");
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  for (uint8_t i = 0; i < lyricLines.size() && i < 4; ++i) {
    d.setCursor(9, 48 + i * 16);
    String text = lyricLines[i].text;
    if (text.length() > 35) text = text.substring(0, 32) + "...";
    d.print(text);
  }
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(9, 119);
  d.print("Sync activates with audio engine");
}

void render() {
  if (screen == Screen::Browser) drawBrowser();
  else if (screen == Screen::Lyrics) drawLyrics();
  else drawPlayer();
}

void openSelected() {
  if (browserMode == BrowserMode::Playlists) {
    if (selected >= playlists.size()) return;
    currentPlaylist = playlists[selected];
    String path = currentPlaylist.startsWith("/")
                      ? currentPlaylist
                      : "/Playlists/" + currentPlaylist;
    loadPlaylist(path);
    browserMode = BrowserMode::Tracks;
    selected = 0;
  } else {
    if (selected >= tracks.size()) return;
    currentTrackPath = tracks[selected];
    currentTrack = currentTrackPath.substring(currentTrackPath.lastIndexOf('/') + 1);
    lyricsAvailable = loadLyrics(currentTrackPath);
    screen = Screen::Player;
  }
}

}  // namespace

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg);
  M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.setBrightness(100);

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  sdReady = SD.begin(SD_CS, SPI, 25000000);
  if (sdReady) {
    scanPlaylists();
    scanTracks();
  }
  render();
}

void loop() {
  M5Cardputer.update();

  if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
    auto state = M5Cardputer.Keyboard.keysState();

    if (state.down) {
      if (screen == Screen::Browser) {
        screen = Screen::Player;
      } else {
        screen = Screen::Browser;
        browserMode = BrowserMode::Playlists;
        selected = 0;
      }
      render();
      delay(120);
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
        if (c == 'l' || c == 'L') {
          if (screen == Screen::Player) screen = Screen::Lyrics;
          else if (screen == Screen::Lyrics) screen = Screen::Player;
          render();
        }
      }
    }
    if (state.enter && screen == Screen::Browser) {
      openSelected();
      render();
    }
    if (screen == Screen::Browser && (state.word.size())) {
      for (char c : state.word) {
        const auto& items = browserMode == BrowserMode::Playlists ? playlists : tracks;
        if ((c == 'w' || c == 'W') && selected > 0) --selected;
        if ((c == 's' || c == 'S') && selected + 1 < items.size()) ++selected;
      }
      render();
    }
  }
  delay(8);
}
