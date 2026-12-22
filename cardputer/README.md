# NoviSpot for M5Stack Cardputer ADV

Separate ESP32-S3 firmware target for the NoviSpot music-player ecosystem.
This is not a Flutter app port.

## Implemented

- Cardputer ADV display and keyboard UI.
- `L` toggles the Lyrics screen.
- `Fn + .` opens/closes the music panel (down arrow).
- `Fn + ;` returns/back-navigates (up arrow).
- `W` / `S` move through lists; `Enter` selects.
- `Space` toggles playback; `Fn + ,` / `Fn + /` change tracks; `+` / `-` adjust volume.
- microSD initialization using the Cardputer pinout.
- M3U playlist discovery/loading and local MP3/WAV browsing.
- Sidecar LRC parsing and line highlighting against the decoded audio clock.
- MP3/WAV decoding through ESP8266Audio 1.9.7 and the M5Unified speaker output adapter.
- Basic play/pause, next/previous, volume, and playback progress.

## Keyboard map

| Key | Action |
| --- | --- |
| `L` | Toggle Lyrics |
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

BLE remains available for low-bandwidth controls/devices, not music streaming
to standard A2DP headphones.

## Build

```sh
cd cardputer
pio run
pio run -t upload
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

## Known limitations / next milestones

- Current browser scans the top level of `/Music` and root only.
- Navidrome Subsonic API, network streaming, cover art and library sync are not
  yet implemented.
- Seeking, shuffle/repeat, metadata-rich artist/album browsing and settings UI
  are still pending.
- Direct Bluetooth A2DP pairing is not possible with the ESP32-S3; use the
  3.5 mm AUX Bluetooth transmitter route for wireless headphones.

## Dependencies and notices

- M5Cardputer (M5Stack)
- ESP8266Audio 1.9.7 (GPL-3.0; pinned because 2.x uses an incompatible I2S
  API with the documented Arduino-ESP32 toolchain)
- M5Unified speaker adapter follows the M5Unified example and MIT license.

When distributing firmware that includes ESP8266Audio, review and satisfy its
GPL-3.0 source and notice requirements. The repository's top-level MIT license
does not remove obligations from third-party dependencies.
