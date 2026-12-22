#include <M5Cardputer.h>

// NoviSpot Cardputer ADV - first firmware milestone.
// Controls:
//   L             toggle lyrics view
//   Arrow Down    open/close music browser
//   Arrow Up      return to player
//   Enter         select highlighted item (browser prototype)
//   Esc           return to player
//   Space         play/pause UI state (audio engine is a later milestone)

enum class Screen : uint8_t { Player, Browser };
enum class BrowserTab : uint8_t { Playlists, Songs, Albums, Artists };

static Screen screen = Screen::Player;
static BrowserTab browserTab = BrowserTab::Playlists;
static bool lyricsVisible = false;
static bool playing = false;
static uint8_t selected = 0;
static uint32_t lastProgressDraw = 0;
static uint32_t fakeProgress = 0;

static const char* playlistNames[] = {
  "Liked Songs", "Chill", "Workout", "Favorites"
};
static constexpr uint8_t playlistCount = sizeof(playlistNames) / sizeof(playlistNames[0]);

static bool keyDown(const Keyboard_Class::KeysState& state) {
  // USB HID usage ID 0x51 is Arrow Down.
  for (auto key : state.hid_keys) if (key == 0x51) return true;
  return false;
}
static bool keyUp(const Keyboard_Class::KeysState& state) {
  // USB HID usage ID 0x52 is Arrow Up.
  for (auto key : state.hid_keys) if (key == 0x52) return true;
  return false;
}
static bool keyEsc(const Keyboard_Class::KeysState& state) {
  // USB HID usage ID 0x29 is Escape.
  for (auto key : state.hid_keys) if (key == 0x29) return true;
  return false;
}

static void header(const char* rightLabel) {
  auto& d = M5Cardputer.Display;
  d.setTextSize(1);
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setCursor(7, 5);
  d.print("NOVISPOT");
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(178, 5);
  d.print(rightLabel);
  d.drawFastHLine(7, 18, 226, TFT_DARKGREY);
}

static void drawPlayer() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  header("PLAYER");

  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.setTextSize(2);
  d.setCursor(12, 31);
  d.print("No track yet");

  d.setTextSize(1);
  d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  d.setCursor(12, 56);
  d.print("Connect Navidrome or add SD music");

  // Compact playback timeline. Real duration/position will be supplied by
  // the audio engine once streaming/local decoding is integrated.
  d.drawFastHLine(12, 82, 216, TFT_DARKGREY);
  d.drawFastHLine(12, 82, fakeProgress % 217, TFT_GREEN);
  d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  d.setCursor(12, 89);
  d.print("00:00");
  d.setCursor(195, 89);
  d.print("--:--");

  d.setTextColor(playing ? TFT_GREEN : TFT_WHITE, TFT_BLACK);
  d.setTextSize(2);
  d.setCursor(104, 105);
  d.print(playing ? "||" : ">");
  d.setTextSize(1);
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setCursor(8, 124);
  d.print(lyricsVisible ? "L: LYRICS ON" : "L: LYRICS");
  d.setCursor(155, 124);
  d.print("DOWN: MUSIC");
}

static void drawLyrics() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  header("LYRICS");
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setTextSize(1);
  d.setCursor(9, 29);
  d.print("LYRICS VIEW ENABLED");
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.setCursor(9, 52);
  d.print("Waiting for a track...");
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(9, 111);
  d.print("Press L to close");
}

static void drawBrowser() {
  auto& d = M5Cardputer.Display;
  d.fillScreen(TFT_BLACK);
  header("MUSIC");
  d.setTextColor(TFT_GREEN, TFT_BLACK);
  d.setCursor(9, 25);
  d.print("PLAYLISTS");
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(91, 25);
  d.print("SONGS");
  d.setCursor(143, 25);
  d.print("ALBUMS");
  d.drawFastHLine(8, 38, 224, TFT_DARKGREY);

  for (uint8_t i = 0; i < playlistCount; ++i) {
    const int y = 47 + i * 17;
    if (i == selected) {
      d.fillRoundRect(7, y - 2, 226, 15, 3, TFT_DARKGREEN);
      d.setTextColor(TFT_WHITE, TFT_DARKGREEN);
    } else {
      d.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    }
    d.setCursor(14, y);
    d.print(playlistNames[i]);
  }
  d.setTextColor(TFT_DARKGREY, TFT_BLACK);
  d.setCursor(8, 119);
  d.print("UP: PLAYER  ENTER: SELECT");
}

static void render() {
  if (screen == Screen::Browser) drawBrowser();
  else if (lyricsVisible) drawLyrics();
  else drawPlayer();
}

void setup() {
  auto cfg = M5Cardputer.config();
  M5Cardputer.begin(cfg, true);
  M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.setBrightness(100);
  render();
}

void loop() {
  M5Cardputer.update();

  if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
    const auto state = M5Cardputer.Keyboard.keysState();

    if (keyDown(state)) {
      screen = (screen == Screen::Browser) ? Screen::Player : Screen::Browser;
      lyricsVisible = false;
      render();
      delay(130);
      return;
    }
    if (keyUp(state) || keyEsc(state)) {
      screen = Screen::Player;
      render();
      delay(130);
      return;
    }

    for (char c : state.word) {
      if (c == 'l' || c == 'L') {
        if (screen == Screen::Player) lyricsVisible = !lyricsVisible;
        render();
      } else if (c == ' ') {
        if (screen == Screen::Player && !lyricsVisible) {
          playing = !playing;
          render();
        }
      } else if (c == 'w' || c == 'W') {
        if (screen == Screen::Browser && selected > 0) {
          --selected;
          render();
        }
      } else if (c == 's' || c == 'S') {
        if (screen == Screen::Browser && selected + 1 < playlistCount) {
          ++selected;
          render();
        }
      } else if (c == '\r' || c == '\n') {
        if (screen == Screen::Browser) {
          // Playlist selection is intentionally UI-only until the Navidrome
          // and SD library adapters are added in the next milestone.
          screen = Screen::Player;
          render();
        }
      }
    }
  }

  // Subtle placeholder animation confirms the display loop is alive.
  // This is not a real playback position.
  if (screen == Screen::Player && playing && millis() - lastProgressDraw > 1000) {
    lastProgressDraw = millis();
    fakeProgress = (fakeProgress + 2) % 217;
    render();
  }
  delay(8);
}
