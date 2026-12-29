#include "FirmwareHost.h"
#include <cstdlib>
#ifdef _WIN32
 #include <windows.h>
#else
 #include <dlfcn.h>
#endif

static void anchor() {}

// (the platforms' own ways of loading a library and finding its functions)
#ifdef _WIN32
static const char* const LIB_NAME = "LowreyFirmware.dll";
static void* libOpen (const juce::File& f) { return (void*) LoadLibraryW (f.getFullPathName().toWideCharPointer()); }
static void* libSym (void* h, const char* n) { return (void*) GetProcAddress ((HMODULE) h, n); }
static void libClose (void* h) { FreeLibrary ((HMODULE) h); }
static juce::String libError() { return "Windows error " + juce::String ((int) GetLastError()); }
static juce::File ownFile()
{
    HMODULE m = nullptr;
    if (! GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR) (void*) &anchor, &m)) return {};
    wchar_t path[MAX_PATH * 2] {};
    GetModuleFileNameW (m, path, (DWORD) (sizeof (path) / sizeof (path[0])));
    return juce::File (juce::String (path));
}
#else
static const char* const LIB_NAME = "LowreyFirmware.dylib";
static void* libOpen (const juce::File& f) { return dlopen (f.getFullPathName().toRawUTF8(), RTLD_NOW | RTLD_LOCAL); }
static void* libSym (void* h, const char* n) { return dlsym (h, n); }
static void libClose (void* h) { dlclose (h); }
static juce::String libError() { const char* e = dlerror(); return juce::String::fromUTF8 (e != nullptr ? e : "?"); }
static juce::File ownFile()
{
    Dl_info info {};
    if (dladdr ((const void*) &anchor, &info) == 0 || info.dli_fname == nullptr) return {};
    return juce::File (juce::String::fromUTF8 (info.dli_fname));
}
#endif

bool FirmwareHost::load()
{
    // where the library is: next to this plugin's binary (Windows), or in its bundle's Resources (Mac)
    juce::File lib;
    if (const char* env = std::getenv ("LFM_FIRMWARE"))      // (for testing)
        lib = juce::File (env);
    else
    {
        const auto me = ownFile();
        if (me == juce::File()) { error = "can't find the plugin's own file"; return false; }
        lib = me.getSiblingFile (LIB_NAME);
        if (! lib.existsAsFile()) lib = me.getParentDirectory().getParentDirectory().getChildFile ("Resources").getChildFile (LIB_NAME);
    }
    if (! lib.existsAsFile()) { error = "missing " + lib.getFullPathName(); return false; }

    // a private copy, so this instance gets its own firmware memory
    copyFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                   .getChildFile ("LowreyFM-" + juce::Uuid().toString() + lib.getFileExtension());
    if (lib.copyFileTo (copyFile))
    {
        handle = libOpen (copyFile);
        if (copyFile.deleteFile()) copyFile = juce::File();  // (Mac: it stays loaded; Windows: deleted when it's let go)
    }
    if (handle == nullptr)                                   // no copy possible: the library itself (one instance)
        handle = libOpen (lib);
    if (handle == nullptr) { error = "can't load the firmware: " + libError(); return false; }

    auto get = [this] (auto& fn, const char* name) { fn = reinterpret_cast<std::remove_reference_t<decltype (fn)>> (libSym (handle, name)); return fn != nullptr; };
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
    if (! all) { error = "the firmware library is incomplete"; libClose (handle); handle = nullptr; setup = nullptr; return false; }
    return true;
}

FirmwareHost::~FirmwareHost()
{
    if (handle != nullptr) libClose (handle);
    if (copyFile != juce::File()) copyFile.deleteFile();     // (Windows: the private copy, once let go)
}
