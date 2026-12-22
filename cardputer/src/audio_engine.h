#pragma once
#include <Arduino.h>
#include <FS.h>

void audioEngineBegin(fs::FS& filesystem);
bool audioPlayFile(const String& path);
bool audioPlayUrl(const String& url);
void audioEngineLoop();
void audioTogglePause();
void audioStop();
bool audioIsPlaying();
bool audioIsPaused();
bool audioTakeFinished();
uint32_t audioElapsedMs();
uint8_t audioProgressPercent();
void audioSetVolume(uint8_t volume);
