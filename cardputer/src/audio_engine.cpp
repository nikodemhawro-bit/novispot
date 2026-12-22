#include "audio_engine.h"
#include <M5Cardputer.h>
#include <SD.h>
#include <AudioFileSource.h>
#include <AudioFileSourceFS.h>
#include <AudioFileSourceHTTPStream.h>
#include <AudioGeneratorMP3.h>
#include <AudioGeneratorWAV.h>
#include "AudioOutputM5Speaker.h"

namespace {
AudioFileSource* source = nullptr;
AudioGeneratorMP3 mp3;
AudioGeneratorWAV wav;
AudioGenerator* decoder = nullptr;
AudioOutputM5Speaker output(&M5Cardputer.Speaker);
bool paused = false;
bool finished = false;
uint32_t startFrames = 0;
bool remoteSource = false;

void releaseSource() {
  if (source) {
    source->close();
    delete source;
    source = nullptr;
  }
}
bool beginDecoder(const String& kind) {
  decoder = kind.endsWith(".wav") ? static_cast<AudioGenerator*>(&wav)
                                  : static_cast<AudioGenerator*>(&mp3);
  if (!decoder->begin(source, &output)) {
    decoder = nullptr;
    releaseSource();
    return false;
  }
  startFrames = output.frames();
  return true;
}
}

void audioEngineBegin(fs::FS&) {
  M5Cardputer.Speaker.begin();
  M5Cardputer.Speaker.setVolume(190);
  output.setup();
}

void audioStop() {
  if (decoder) {
    decoder->stop();
    decoder = nullptr;
  }
  releaseSource();
  paused = false;
  remoteSource = false;
}

bool audioPlayFile(const String& path) {
  audioStop();
  finished = false;
  source = new AudioFileSourceFS(SD);
  if (!static_cast<AudioFileSourceFS*>(source)->open(path.c_str())) {
    releaseSource();
    return false;
  }
  String lower = path;
  lower.toLowerCase();
  if (!lower.endsWith(".mp3") && !lower.endsWith(".wav")) {
    releaseSource();
    return false;
  }
  return beginDecoder(lower);
}

bool audioPlayUrl(const String& url) {
  audioStop();
  finished = false;
  source = new AudioFileSourceHTTPStream();
  remoteSource = true;
  if (!static_cast<AudioFileSourceHTTPStream*>(source)->open(url.c_str())) {
    releaseSource();
    remoteSource = false;
    return false;
  }
  return beginDecoder(".mp3");
}

void audioEngineLoop() {
  if (!decoder || paused || !decoder->isRunning()) return;
  if (!decoder->loop()) {
    decoder->stop();
    decoder = nullptr;
    releaseSource();
    finished = true;
  }
}

void audioTogglePause() {
  if (!decoder) return;
  paused = !paused;
  if (paused) output.stop();
}
void audioSetVolume(uint8_t volume) { M5Cardputer.Speaker.setVolume(volume); }
bool audioIsPlaying() { return decoder && decoder->isRunning() && !paused; }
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
  if (!source || remoteSource) return 0;
  uint32_t size = source->getSize();
  if (!size) return 0;
  uint32_t pos = source->getPos();
  uint32_t percent = (uint64_t)pos * 100 / size;
  return percent > 100 ? 100 : (uint8_t)percent;
}
