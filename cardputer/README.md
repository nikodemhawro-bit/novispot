# NoviSpot for M5Stack Cardputer ADV

Separate ESP32-S3 firmware target for the NoviSpot music-player ecosystem.
This is not a Flutter app port.

## Implemented in this milestone

- Cardputer ADV display and keyboard UI.
- `L` opens the Lyrics view.
- `Fn + .` produces the down-arrow key and opens the music browser.
- `Fn + ;` produces the up-arrow key and returns/back-navigates.
- `W` / `S` move through the current list.
- `Enter` opens a playlist or selects a track.
- microSD initialization using the Cardputer ADV pinout.
- Playlist discovery from `/Playlists/*.m3u`.
- Track discovery from `/Music` (top-level files).
- Sidecar LRC parsing: for example `/Music/song.mp3` and `/Music/song.lrc`.

## Important current limitations

This is a working UI/storage milestone, **not yet a finished music player**.
The firmware currently does not decode or play MP3/FLAC/WAV, does not stream
from Navidrome, and does not time-sync LRC lines to audio. The Lyrics view
confirms whether a matching LRC file was parsed; line timing is retained for
the upcoming audio-engine integration.

## Bluetooth audio compatibility

Cardputer ADV uses ESP32-S3. The chip supports Bluetooth LE but not Bluetooth
Classic BR/EDR or LE Audio, so it cannot directly act as an A2DP audio source
for ordinary Bluetooth headphones/speakers. This is a silicon limitation,
not a missing Arduino library.

Supported output paths:
- Built-in speaker.
- Wired headphones/speakers through the ADV 3.5 mm AUX output.
- A separate Bluetooth audio transmitter connected to the 3.5 mm AUX jack.
  The transmitter, rather than the ESP32-S3, pairs with the headphones.

Bluetooth LE can still be used for low-bandwidth device/control features where
supported, but it is not a route for sending music to standard A2DP headphones.

## Build

The PlatformIO target follows the M5Stack Cardputer documentation:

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
│   └── song-one.lrc
└── Playlists/
    └── Chill.m3u
```

M3U files should contain one audio path or filename per line. Absolute paths
are accepted; relative names are resolved under `/Music` and then `/`.

## Planned next milestones

1. Buffered MP3 decoding and audio output through M5Unified Speaker.
2. Real playback timeline, pause/resume, next/previous, volume and seek.
3. LRC line synchronization against the real playback clock.
4. Navidrome Subsonic API: authentication, playlist/song browsing and streaming.
5. Download/sync selected tracks to microSD.
6. Optional BLE control integration and documentation for a 3.5 mm Bluetooth TX accessory.
