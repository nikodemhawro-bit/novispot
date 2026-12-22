# NoviSpot for M5Stack Cardputer ADV

A separate ESP32-S3 firmware target for the NoviSpot music-player ecosystem.
It is not a port of the Flutter desktop/mobile application.

## Current milestone

This first firmware milestone provides the small-screen UI shell and keyboard
navigation:

- `L` toggles the lyrics screen.
- `Arrow Down` opens/closes the music browser.
- `Arrow Up` and `Esc` return to the player.
- `W` / `S` move through the prototype playlist list.
- `Enter` selects the highlighted prototype item.
- `Space` toggles the prototype play/pause indicator.

**Audio playback, real playlist data, lyrics fetching/synchronization, and
Navidrome authentication are not implemented yet.** The current playlist names
and progress indicator are UI placeholders. They must not be mistaken for
working playback.

## Build

Install PlatformIO Core, then from this directory run:

```sh
pio run
```

Upload to a connected Cardputer:

```sh
pio run -t upload
pio device monitor
```

## Planned integration

- Navidrome Subsonic API for playlist/song/album/artist browsing and streaming.
- microSD local library and offline playlists.
- LRC timed lyrics, toggled with `L`.
- Audio output through the Cardputer ADV audio hardware.
- Real playback timeline and transport controls.
