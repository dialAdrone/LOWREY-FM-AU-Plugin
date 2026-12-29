#include "FirmwareHost.h"
#include <dlfcn.h>
#include <cstdlib>

static void anchor() {}

bool FirmwareHost::load()
{
    // where the library is: next to this plugin's binary, in its bundle's Resources
    juce::File lib;
    if (const char* env = std::getenv ("LFM_FIRMWARE"))      // (for testing)
        lib = juce::File (env);
    else
    {
        Dl_info info {};
        if (dladdr ((const void*) &anchor, &info) == 0 || info.dli_fname == nullptr) { error = "can't find the plugin's own file"; return false; }
        lib = juce::File (juce::String::fromUTF8 (info.dli_fname))
                  .getParentDirectory().getParentDirectory().getChildFile ("Resources").getChildFile ("LowreyFirmware.dylib");
    }
    if (! lib.existsAsFile()) { error = "missing " + lib.getFullPathName(); return false; }

    // a private copy, so this instance gets its own firmware memory
    auto copy = juce::File::getSpecialLocation (juce::File::tempDirectory)
                    .getChildFile ("LowreyFM-" + juce::Uuid().toString() + lib.getFileExtension());
    if (lib.copyFileTo (copy))
    {
        handle = dlopen (copy.getFullPathName().toRawUTF8(), RTLD_NOW | RTLD_LOCAL);
        copy.deleteFile();                                   // (it stays loaded)
    }
    if (handle == nullptr)                                   // no copy possible: the library itself (one instance)
        handle = dlopen (lib.getFullPathName().toRawUTF8(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) { error = juce::String ("can't load the firmware: ") + juce::String::fromUTF8 (dlerror()); return false; }

    auto get = [this] (auto& fn, const char* name) { fn = reinterpret_cast<std::remove_reference_t<decltype (fn)>> (dlsym (handle, name)); return fn != nullptr; };
    bool all = get (setup, "lfm_setup") && get (block, "lfm_block") && get (screen, "lfm_screen") && get (leds, "lfm_leds")
            && get (keys, "lfm_keys") && get (turn, "lfm_turn") && get (master, "lfm_master") && get (midi, "lfm_midi")
            && get (tempo, "lfm_tempo") && get (getTempo, "lfm_get_tempo") && get (stateSize, "lfm_state_size")
            && get (getState, "lfm_get_state") && get (setState, "lfm_set_state") && get (modeCount, "lfm_mode_count")
            && get (modeName, "lfm_mode_name") && get (getMode, "lfm_get_mode") && get (setMode, "lfm_set_mode")
            && get (knobLabel, "lfm_knob_label") && get (cardButton, "lfm_card_button") && get (click, "lfm_click")
            && get (paramCount, "lfm_param_count") && get (paramName, "lfm_param_name") && get (paramSteps, "lfm_param_steps")
            && get (paramGet, "lfm_param_get") && get (paramSet, "lfm_param_set") && get (paramText, "lfm_param_text")
            && get (tabCount, "lfm_tab_count") && get (tabName, "lfm_tab_name") && get (tabParam, "lfm_tab_param")
            && get (tabOn, "lfm_tab_on") && get (tabToggle, "lfm_tab_toggle") && get (ctx, "lfm_ctx") && get (ctxText, "lfm_ctx_text")
            && get (boostStep, "lfm_boost_step") && get (algoLabel, "lfm_algo_label") && get (midiShift, "lfm_midi_shift")
            && get (beatOn, "lfm_beat_on") && get (beatToggle, "lfm_beat_toggle") && get (home, "lfm_home");
    if (! all) { error = "the firmware library is incomplete"; dlclose (handle); handle = nullptr; setup = nullptr; return false; }
    return true;
}

FirmwareHost::~FirmwareHost()
{
    if (handle != nullptr) dlclose (handle);
}
