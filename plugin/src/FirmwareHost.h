// Loads Lowrey FM's firmware (LowreyFirmware.dylib, inside the plugin's bundle) for one
// plugin instance. Each instance loads its own copy of the library, so each has its
// own firmware memory: several Lowrey FMs in one Logic project don't mix up.
#pragma once
#include <cstdint>
#include <juce_core/juce_core.h>

struct FirmwareHost
{
    bool load();
    ~FirmwareHost();
    bool ok() const { return handle != nullptr && setup != nullptr; }
    juce::String error;

    void (*setup)() = nullptr;
    const float* (*block)() = nullptr;
    const uint16_t* (*screen)() = nullptr;
    const uint8_t* (*leds)() = nullptr;
    void (*keys)(uint32_t, uint32_t) = nullptr;
    void (*turn)(int, int) = nullptr;
    void (*master)(int) = nullptr;
    void (*midi)(int, int, int) = nullptr;
    void (*tempo)(double) = nullptr;
    int (*getTempo)() = nullptr;
    int (*stateSize)() = nullptr;
    int (*getState)(void*, int) = nullptr;
    void (*setState)(const void*, int) = nullptr;
    int (*modeCount)() = nullptr;
    const char* (*modeName)(int) = nullptr;
    int (*getMode)() = nullptr;
    void (*setMode)(int) = nullptr;
    const char* (*knobLabel)(int) = nullptr;
    int (*cardButton)(int, int) = nullptr;
    void (*click)(int, int) = nullptr;

private:
    void* handle = nullptr;
};
