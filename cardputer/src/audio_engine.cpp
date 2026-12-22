#include "audio_engine.h"
#include <M5Cardputer.h>
#include <AudioFileSourceFS.h>
#include <AudioGeneratorMP3.h>
#include <AudioGeneratorWAV.h>
#include "AudioOutputM5Speaker.h"

namespace {
AudioFileSourceFS* source = nullptr;
AudioGeneratorMP3 mp3;
AudioGeneratorWAV wav;
AudioGenerator* decoder = nullptr;
AudioOutputM5Speaker output(&M5Cardputer.Speaker);
bool paused = false;
bool finished = false;
uint32_t startFrames = 0;
}

void audioEngineBegin(fs::FS& filesystem) {
  M5Cardputer.Speaker.begin();
  M5Cardputer.Speaker.setVolume(190);
  output.setup();
  source = new AudioFileSourceFS(filesystem);
}

void audioStop() {
  if (decoder) {
    decoder->stop();
    decoder = nullptr;
  }
  if (source) source->close();
  paused = false;
}

bool audioPlayFile(const String& path) {
  if (!source) return false;
  audioStop();
  finished = false;
  if (!source->open(path.c_str())) return false;

  String lower = path;
  lower.toLowerCase();
  if (lower.endsWith(".mp3")) decoder = &mp3;
  else if (lower.endsWith(".wav")) decoder = &wav;
  else {
    source->close();
    return false;
  }

  if (!decoder->begin(source, &output)) {
    decoder = nullptr;
    source->close();
    return false;
  }
  startFrames = output.frames();
  return true;
}

void audioEngineLoop() {
  if (!decoder || paused || !decoder->isRunning()) return;
  if (!decoder->loop()) {
    decoder->stop();
    decoder = nullptr;
    if (source) source->close();
    finished = true;
  }
}

void audioTogglePause() {
  if (!decoder) return;
  paused = !paused;
  if (paused) output.stop();
}

void audioSetVolume(uint8_t volume) {
  M5Cardputer.Speaker.setVolume(volume);
}

bool audioIsPlaying() {
  return decoder && decoder->isRunning() && !paused;
}
bool audioIsPaused() { return decoder && paused; }
bool audioTakeFinished() {
  bool result = finished;
  finished = false;
  return result;
}
uint32_t audioElapsedMs() {
  uint32_t rate = output.sampleRate();
  if (!rate) return 0;
  return (output.frames() - startFrames) * 1000UL / rate;
}
uint8_t audioProgressPercent() {
  if (!source) return 0;
  uint32_t size = source->getSize();
  if (!size) return 0;
  uint32_t pos = source->getPos();
  uint32_t percent = (uint64_t)pos * 100 / size;
  return percent > 100 ? 100 : (uint8_t)percent;
}
