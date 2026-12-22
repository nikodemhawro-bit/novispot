// AudioOutputM5Speaker.h
// Adapter pattern based on the M5Unified MP3_with_ESP8266Audio example.
// Copyright (c) M5Stack Technology CO LTD. Used under the M5Unified MIT license.
#pragma once

#include <AudioOutput.h>
#include <M5Unified.h>
#include <atomic>

class AudioOutputM5Speaker : public AudioOutput {
 public:
  explicit AudioOutputM5Speaker(m5::Speaker_Class* speaker, uint8_t channel = 0)
      : speaker_(speaker), channel_(channel) {
    for (size_t i = 0; i < bufferCount; ++i) busy_[i].store(false);
  }

  void setup() {
    speaker_->setBufferReleaseCallback(this, bufferReleased);
  }

  bool begin() override { return true; }

  bool ConsumeSample(int16_t sample[2]) override {
    if (bufferIndex_ < bufferSize) {
      buffers_[index_][bufferIndex_++] = sample[0];
      buffers_[index_][bufferIndex_++] = sample[1];
      return true;
    }
    flush();
    return false;
  }

  void flush() override {
    if (!bufferIndex_) return;
    busy_[index_] = true;
    const bool queued = speaker_->playRaw(
        buffers_[index_], bufferIndex_, hertz, true, 1, channel_);
    if (queued) frames_ += bufferIndex_ / 2;
    else busy_[index_] = false;
    index_ = (index_ + 1) % bufferCount;
    bufferIndex_ = 0;
    while (busy_[index_]) vTaskDelay(1);
  }

  bool stop() override {
    flush();
    for (size_t i = 0; i < bufferCount; ++i) {
      while (busy_[i]) vTaskDelay(1);
    }
    return true;
  }

  uint32_t frames() const { return frames_; }
  uint32_t sampleRate() const { return hertz; }

 private:
  static constexpr size_t bufferCount = 3;
  static constexpr size_t bufferSize = 1024;  // 512 stereo frames
  m5::Speaker_Class* speaker_;
  uint8_t channel_;
  int16_t buffers_[bufferCount][bufferSize]{};
  std::atomic<bool> busy_[bufferCount];
  size_t bufferIndex_ = 0;
  size_t index_ = 0;
  uint32_t frames_ = 0;

  static void bufferReleased(void* context, const void* data, uint8_t) {
    auto* self = static_cast<AudioOutputM5Speaker*>(context);
    for (size_t i = 0; i < bufferCount; ++i) {
      if (data == self->buffers_[i]) self->busy_[i] = false;
    }
  }
};
