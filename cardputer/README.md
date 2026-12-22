# NoviSpot for M5Stack Cardputer ADV

Separate ESP32-S3 firmware target for the NoviSpot music-player ecosystem.
This is not a Flutter app port.

## Implemented

- Cardputer ADV display and keyboard UI.
- Local MP3/WAV playback from microSD and M3U playlists.
- Sidecar LRC parsing and line highlighting for local tracks.
- Navidrome connection over Wi-Fi using the Subsonic-compatible API.
- Navidrome song search result loading and MP3 HTTP streaming.
- Previous/next navigation and play/pause for local and Navidrome tracks.
- ESP8266Audio decoding through the M5Unified speaker output adapter.

## Navidrome setup

1. Copy `config.example.h` to `src/config.h`.
2. Fill in the Wi-Fi SSID/password and the Navidrome base URL, username and password.
3. Build and flash the firmware.
4. On the player screen, press `R`. The Cardputer connects to Wi-Fi and loads up to 100 results from the initial Subsonic search query.
5. Use `W` / `S` to move and `Enter` to play a result. Previous/next use `Fn + ,` / `Fn + /`.

Example server URL: `http://192.168.1.50:4533` (use the actual LAN address and port of your Navidrome server). The Cardputer and server must be reachable on the same network. Tailscale is not built into this firmware.

Do not commit `src/config.h`: it contains private credentials and is ignored by git. The checked-in `config.example.h` contains placeholders only.

Current integration is an initial working slice, not the finished Navidrome experience: the first search query is currently hard-coded to `a`; album/artist browsing, editable search, cover art, remote lyrics, caching and reconnect handling are still pending. Streaming requires the Navidrome server to be reachable over HTTP from the Cardputer.

## Keyboard map

| Key | Action |
| --- | --- |
| `R` | Connect to Wi-Fi and load Navidrome results |
| `L` | Toggle local LRC lyrics |
| `Fn + .` (down arrow) | Open/close music panel |
| `Fn + ;` (up arrow) | Back / return to player |
| `Fn + ,` / `Fn + /` | Previous / next track |
| `W` / `S` | Move in lists |
| `Enter` | Open playlist / play selected track |
| `Space` | Play / pause |
| `+` / `-` | Volume up / down |

## Bluetooth audio

Cardputer ADV uses ESP32-S3. It supports Bluetooth LE but not Bluetooth Classic
BR/EDR or LE Audio, so it cannot directly send audio to ordinary Bluetooth
headphones/speakers using A2DP. This is a hardware limitation.

Audio output options:
- Built-in speaker.
- Wired headphones/speakers through the ADV 3.5 mm AUX output.
- An external Bluetooth audio transmitter plugged into the 3.5 mm AUX jack.
  That transmitter pairs with the headphones/speaker; Cardputer sends audio
  to it over the analog jack. Pair the headphones/speaker with the transmitter
  itself; the Cardputer does not perform the Bluetooth pairing.

## Build

```sh
cd cardputer
pio run -e m5stack-cardputer
pio run -e m5stack-cardputer -t upload
pio device monitor
```

Use a USB data cable. To enter download mode, switch the device off, hold G0,
connect USB, then release G0.

## SD card layout

```text
/
├── Music/
│   ├── song-one.mp3
│   ├── song-one.lrc
│   └── song-two.wav
└── Playlists/
    └── Chill.m3u
```

M3U files contain one audio path or filename per line. Absolute paths are
accepted; relative names are resolved under `/Music` and then `/`.
LRC files use the same basename as their audio file.

## Remaining work

- Editable Navidrome search and full artist/album/library browsing.
- Remote cover art and synchronized lyrics.
- Better network buffering, reconnect and stream error handling.
- Seeking, shuffle/repeat and settings UI.
- Recursive microSD scanning.

## Dependencies and notices

- M5Cardputer (M5Stack)
- ESP8266Audio 1.9.7 (GPL-3.0; pinned because 2.x uses an incompatible I2S
  API with the documented Arduino-ESP32 toolchain)
- ArduinoJson 7
- M5Unified speaker adapter follows the M5Unified example and MIT license.

When distributing firmware that includes ESP8266Audio, review and satisfy its
GPL-3.0 source and notice requirements. The repository's top-level MIT license
does not remove obligations from third-party dependencies.
