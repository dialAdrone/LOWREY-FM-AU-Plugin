/* Lowrey FM as a library for the plugin: main.c (the very firmware of the FM-1)
 * with the FM-1's API (fm1.h) done in memory, and a few functions for the plugin.
 * The plugin loads a private copy of this library for each instance, so each one
 * has its own firmware with its own settings. */
#include <stddef.h>
#include <string.h>
#define LOWREY_OWN_MASTER                 /* (no platform volume here: Lowrey FM follows MASTER itself) */
#define LFM_PLUGIN                        /* (1.4: no battery, no FM-1 how-to lines on the screen) */
#include "main.c"

#ifdef _WIN32
#define LFM_API __declspec(dllexport)
#else
#define LFM_API __attribute__((visibility("default")))
#endif

/* ---- the FM-1's API, in memory ---- */
volatile fm1_in_t fm1_in;
static uint16_t lfm_fbuf[240 * 240];
static uint8_t lfm_ledv[FM1_NLED];
static int32_t lfm_encd[FM1_NENC];
static uint32_t lfm_mastv = FM1_MASTER_MAX;
static uint32_t lfm_btn_seen = 0, lfm_note_seen = 0;
static uint32_t lfm_mq[256]; static unsigned lfm_mq_r = 0, lfm_mq_w = 0;
static uint8_t lfm_store[FM1_STORE_SLOTS][FM1_STORE_MAX];
static uint32_t lfm_store_len[FM1_STORE_SLOTS];
static int32_t lfm_abuf[2 * FM1_AUDIO_BLOCK];
static float lfm_fout[2 * FM1_AUDIO_BLOCK];

int fm1_lcd_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) {
    if (x + w > 240u || y + h > 240u) return -2;
    for (uint32_t j = y; j < y + h; j++) for (uint32_t i = x; i < x + w; i++) lfm_fbuf[j * 240u + i] = c;
    return 0;
}
int fm1_lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p, uint32_t n) {
    if (x + w > 240u || y + h > 240u || n < w * h) return -2;
    for (uint32_t j = 0; j < h; j++) memcpy(&lfm_fbuf[(y + j) * 240u + x], &p[j * w], w * 2u);
    return 0;
}
uint32_t fm1_input_edges(uint32_t *released) {
    uint32_t now = fm1_in.buttons, down = now & ~lfm_btn_seen, up = lfm_btn_seen & ~now;
    lfm_btn_seen = now; if (released) *released = up; return down;
}
uint32_t fm1_input_note_edges(void) {
    uint32_t now = fm1_in.notes, down = now & ~lfm_note_seen; lfm_note_seen = now; return down;
}
void fm1_led_key(uint32_t id, int on) { if (id < FM1_NLED) lfm_ledv[id] = on ? FM1_LED_ON : FM1_LED_OFF; }
void fm1_led_level(uint32_t id, int level) { if (id < FM1_NLED) lfm_ledv[id] = (uint8_t)level; }
void fm1_led_dim_low(int low) { (void)low; }
int32_t fm1_enc_take(uint32_t e) { if (e >= FM1_NENC) return 0; int32_t d = lfm_encd[e]; lfm_encd[e] = 0; return d; }
uint32_t fm1_master(void) { return lfm_mastv; }
int fm1_midi_take(uint32_t *p) { if (lfm_mq_r == lfm_mq_w) return 0; *p = lfm_mq[lfm_mq_r]; lfm_mq_r = (lfm_mq_r + 1u) & 255u; return 1; }
int fm1_midi_send(uint32_t p) { (void)p; return 0; }
int fm1_store_load(uint32_t s, void *d, uint32_t m) {
    if (s >= FM1_STORE_SLOTS || lfm_store_len[s] == 0u) return -1;
    uint32_t n = lfm_store_len[s] < m ? lfm_store_len[s] : m;
    memcpy(d, lfm_store[s], n); return (int)n;
}
int fm1_store_save(uint32_t s, const void *d, uint32_t l) {
    if (s >= FM1_STORE_SLOTS || l > FM1_STORE_MAX) return -1;
    memcpy(lfm_store[s], d, l); lfm_store_len[s] = l; return 0;
}
int fm1_battery(void) { return FM1_BATTERY_USB; }

/* ---- for the plugin ---- */
LFM_API int lfm_version(void) { return 3; }   /* (2: Lowrey FM 1.4; 3: its new window - the side monitors) */
/* the plugin keeps the firmware's own colours (no theme knobs) */
static void lfm_default_colours(void) { g_main_theme = 7u; g_btn_theme = 0u; apply_themes(); g_need_full_clear = 1; }
LFM_API void lfm_setup(void) { setup(); lfm_default_colours(); }
/* the Mellotron flute layer on or off (as holding SAVE on the FM-1) */
LFM_API void lfm_mel_toggle(void) {
    if (g_mel_level > 0.005f) { g_mel_last = g_mel_level; g_mel_level = 0.0f; }
    else g_mel_level = g_mel_last > 0.005f ? g_mel_last : 0.9f;
}
LFM_API int lfm_mel_on(void) { return g_mel_level > 0.005f; }
/* the TAPE on or off (as holding FX on the FM-1) */
LFM_API void lfm_tape_toggle(void) { tape_toggle(); }
LFM_API int lfm_tape_on(void) { return tape_is_on(); }
/* one block of 256 frames at 44.1 kHz, then loop(): interleaved stereo, -1..1 */
LFM_API const float *lfm_block(void) {
    audio(lfm_abuf, FM1_AUDIO_BLOCK);
    loop();
    for (int i = 0; i < 2 * FM1_AUDIO_BLOCK; i++) lfm_fout[i] = (float)lfm_abuf[i] * (1.0f / 8388608.0f);
    return lfm_fout;
}
LFM_API const uint16_t *lfm_screen(void) { return lfm_fbuf; }
LFM_API const uint8_t *lfm_leds(void) { return lfm_ledv; }
LFM_API void lfm_keys(uint32_t notes, uint32_t buttons) { fm1_in.notes = notes; fm1_in.buttons = buttons; }
LFM_API void lfm_turn(int e, int clicks) { if (e >= 0 && e < (int)FM1_NENC) lfm_encd[e] += clicks; }
LFM_API void lfm_master(int m) { lfm_mastv = m < 0 ? 0u : (m > (int)FM1_MASTER_MAX ? FM1_MASTER_MAX : (uint32_t)m); }
LFM_API void lfm_midi(int st, int d1, int d2) {
    unsigned n = (lfm_mq_w + 1u) & 255u; if (n == lfm_mq_r) return;
    lfm_mq[lfm_mq_w] = FM1_MIDI_PACKET((uint32_t)st, (uint32_t)d1, (uint32_t)d2); lfm_mq_w = n;
}
/* Logic's tempo (the beats, both sequencers and POCKET's arpeggios follow it) */
LFM_API void lfm_tempo(double bpm) {
    int b = (int)(bpm + 0.5);
    g_seq_bpm = b < 40 ? 40 : (b > 240 ? 240 : b);
}
LFM_API int lfm_get_tempo(void) { return g_seq_bpm; }

/* the settings, for Logic to keep with the project and in presets: what the
 * FM-1 keeps in its memory, and what it doesn't (it always starts on bank A, with
 * the effects and the envelope where they come) */
typedef struct {
    uint32_t magic; int32_t mode;
    float rev_mix, rev_decay, dly_mix, dly_time, dly_fb, attack, decay, filter;
    float rev_tone, dly_tone, tape_drive, tape_wow, tape_flut, tape_hiss; int32_t rev_type;   /* (LFM2 on) */
} LfmExtra;
#define LFM_EXTRA_MAGIC 0x4C464D32u   /* "LFM2" */
#define LFM_EXTRA_MAGIC1 0x4C464D31u  /* "LFM1": the first, without the FMEL-1 effects' settings */
#define LFM_EXTRA1_SIZE (2u * 4u + 8u * 4u)
LFM_API int lfm_state_size(void) { return (int)(sizeof(SavedState) + sizeof(LfmExtra)); }
LFM_API int lfm_get_mode(void);
LFM_API void lfm_set_mode(int m);
LFM_API int lfm_get_state(void *buf, int max) {
    if (max < lfm_state_size()) return 0;
    SavedState st; memset(&st, 0, sizeof st);
    store_snapshot(&st);
    LfmExtra ex = { LFM_EXTRA_MAGIC, lfm_get_mode(), g_rev_mix, g_rev_decay, g_dly_mix, g_dly_time, g_dly_feedback,
                    g_attack, g_decay, g_filter_cutoff, g_rev_tone, g_dly_tone, g_tape_drive, g_tape_wow, g_tape_flut,
                    g_tape_hiss, g_rev_type };
    memcpy(buf, &st, sizeof st);
    memcpy((uint8_t *)buf + sizeof st, &ex, sizeof ex);
    return lfm_state_size();
}
LFM_API void lfm_set_state(const void *buf, int len) {
    /* (1.4) the firmware's part is as long as it was when saved: an older project's is shorter. Found by the extra
     * settings' mark after it (LFM2, or LFM1's shorter block); none: all of it the firmware's */
    int stl = len, have = 0;
    {
        uint32_t mg;
        if (len >= (int)sizeof(LfmExtra)) { memcpy(&mg, (const uint8_t *)buf + len - (int)sizeof(LfmExtra), 4); if (mg == LFM_EXTRA_MAGIC) { stl = len - (int)sizeof(LfmExtra); have = (int)sizeof(LfmExtra); } }
        if (!have && len >= (int)LFM_EXTRA1_SIZE) { memcpy(&mg, (const uint8_t *)buf + len - (int)LFM_EXTRA1_SIZE, 4); if (mg == LFM_EXTRA_MAGIC1) { stl = len - (int)LFM_EXTRA1_SIZE; have = (int)LFM_EXTRA1_SIZE; } }
    }
    if (stl > (int)sizeof(SavedState)) stl = (int)sizeof(SavedState);
    if (stl < 16) return;
    fm1_store_save(STORE_SLOT, buf, (uint32_t)stl);
    store_load();
    if (g_view == VIEW_SPLASH) g_view = VIEW_HOME;
    if (have) {
        LfmExtra ex; memset(&ex, 0, sizeof ex);
        memcpy(&ex, (const uint8_t *)buf + (len - have), (size_t)have);
        if (ex.magic == LFM_EXTRA_MAGIC && have >= (int)sizeof ex) {
            g_rev_tone = clamp01(ex.rev_tone); g_dly_tone = clamp01(ex.dly_tone); g_rev_type = ex.rev_type ? 1 : 0;
            g_tape_drive = clamp01(ex.tape_drive); g_tape_wow = clamp01(ex.tape_wow);
            g_tape_flut = clamp01(ex.tape_flut); g_tape_hiss = clamp01(ex.tape_hiss);
        }
        if (ex.magic == LFM_EXTRA_MAGIC || ex.magic == LFM_EXTRA_MAGIC1) {
            g_rev_mix = clamp01(ex.rev_mix); g_rev_decay = clamp01(ex.rev_decay);
            g_dly_mix = clamp01(ex.dly_mix); g_dly_time = clamp01(ex.dly_time); g_dly_feedback = clamp01(ex.dly_fb);
            g_attack = clamp01(ex.attack); g_decay = clamp01(ex.decay); g_filter_cutoff = clamp01(ex.filter);
            if (ex.mode >= 0) lfm_set_mode(ex.mode);
        }
    }
    lfm_default_colours();
}

/* ---- modes: what the plugin's MODE knob steps through ---- */
/* (1.4) the banks as SELECT steps through them on the FM-1, the organs, then the screens */
enum { LM_A, LM_B, LM_C, LM_SHAPES, LM_XYLO, LM_POCKET, LM_FARFISA, LM_OMNI, LM_HAMMOND, LM_RHYTHM, LM_DSEQ, LM_SEQ, LM_ARP,
       LM_REVERB, LM_DELAY, LM_TAPE, LM_WARM, LM_VIB, LM_CRUSH, LM_ENV, LM_GLOBAL, LM_COUNT };
static const char *const LFM_MODE_NAME[LM_COUNT] = {
    "LOWREY", "THRIFT", "GLITCH", "SHAPES", "XYLO", "POCKET", "FARFISA", "OMNI", "HAMMOND", "RHYTHM", "DRUM SEQ", "SEQUENCER", "ARP",
    "REVERB", "ECHO", "TAPE", "WARMTH", "VIBRATO", "CRUSH", "ENVELOPE", "GLOBAL" };
LFM_API int lfm_mode_count(void) { return LM_COUNT; }
LFM_API const char *lfm_mode_name(int m) { return (m >= 0 && m < LM_COUNT) ? LFM_MODE_NAME[m] : ""; }
LFM_API int lfm_get_mode(void) {
    switch (g_view) {
    case VIEW_GLOBAL: return LM_GLOBAL;
    case VIEW_ENV_AD: return LM_ENV;
    case VIEW_FX_REVERB: return LM_REVERB;
    case VIEW_FX_DELAY: return LM_DELAY;
    case VIEW_FX_TAPE: return LM_TAPE;
    case VIEW_DSEQ: return LM_DSEQ;
    case VIEW_SEQ: return LM_SEQ;
    case VIEW_ARP: return LM_ARP;
    case VIEW_FX_WARM: return LM_WARM;
    case VIEW_FX_VIB: return LM_VIB;
    case VIEW_FX_CRUSH: return LM_CRUSH;
    default: break;
    }
    if (g_view != VIEW_HOME) return -1;               /* the start screen, a picture */
    switch (g_bank) {
    case 0: return g_hm ? (g_org ? LM_FARFISA : LM_HAMMOND) : LM_A;
    case 1: return LM_B; case 2: return LM_C; case BANK_SHAPES: return LM_SHAPES; case BANK_NES: return LM_XYLO;
    case BANK_POCKET: return LM_POCKET; case BANK_OMNI: return LM_OMNI; case BANK_RHYTHM: return LM_RHYTHM;
    default: return -1;
    }
}
LFM_API void lfm_set_mode(int m) {
    static const int BANK_OF[LM_HAMMOND + 1] = { 0, 1, 2, BANK_SHAPES, BANK_NES, BANK_POCKET, 0, BANK_OMNI, 0 };
    int snd = (g_bank == BANK_RHYTHM) ? g_snd_bank : g_bank;
    if (m >= LM_A && m <= LM_HAMMOND) {
        if (g_bank != BANK_OF[m]) switch_bank(BANK_OF[m]);
        if (m == LM_FARFISA || m == LM_HAMMOND) {        /* (bank A's organs: FARFISA as on SELECT, HAMMOND as hold EDIT) */
            int o = m == LM_FARFISA ? 1 : 0;
            if (g_hm) org_switch(o); else { g_org = o; hm_enter(); }
            g_orgs = (m == LM_HAMMOND);
            if (g_orgs) g_orgs_last = 0;
        } else if (m == LM_A && g_hm) { hm_exit(); g_orgs = 0; }   /* (the Lowrey: out of the organ) */
        g_view = VIEW_HOME;
    } else if (m == LM_RHYTHM || m == LM_DSEQ) {
        if (g_bank != BANK_RHYTHM) switch_bank(BANK_RHYTHM);
        g_view = (m == LM_DSEQ) ? VIEW_DSEQ : VIEW_HOME;
    } else if (m == LM_SEQ) {
        if (g_bank == BANK_RHYTHM) switch_bank(snd);
        g_view = VIEW_SEQ;
    } else if (m == LM_REVERB) g_view = VIEW_FX_REVERB;
    else if (m == LM_DELAY) g_view = VIEW_FX_DELAY;
    else if (m == LM_TAPE) g_view = VIEW_FX_TAPE;
    else if (m == LM_WARM) g_view = VIEW_FX_WARM;
    else if (m == LM_VIB) g_view = VIEW_FX_VIB;
    else if (m == LM_CRUSH) g_view = VIEW_FX_CRUSH;
    else if (m == LM_ARP) g_view = VIEW_ARP;
    else if (m == LM_ENV) g_view = VIEW_ENV_AD;
    else if (m == LM_GLOBAL) g_view = VIEW_GLOBAL;
    else return;
    g_need_full_clear = 1;
}

/* what each knob does right now (0..3: K1..K4) */
LFM_API const char *lfm_knob_label(int k) {
    static const char *const HOME_[4] = { "REVERB", "DELAY", "DECAY", "FILTER" };
    static const char *const RHY_[4] = { "REVERB", "DELAY", "DRUM VOL", "DRUM TONE" };
    static const char *const DSEQ_[4] = { "TEMPO", "LENGTH", "DRUM VOL", "DRUM TONE" };
    static const char *const SEQ_[4] = { "TEMPO", "LENGTH", "GATE", "SWING" };
    static const char *const REV_[4] = { "MIX", "SIZE", "TONE", "TYPE" };
    static const char *const DLY_[4] = { "MIX", "TIME", "REPEATS", "TONE" };
    static const char *const TAPE_[4] = { "DRIVE", "WOW", "FLUTTER", "HISS" };
    static const char *const ENV_[4] = { "MELLOTRON", "ATTACK", "DECAY", "FILTER" };
    static const char *const GLO_[4] = { "VALUE", "", "", "" };
    static const char *const WARM_[4] = { "AMOUNT", "", "", "" };
    static const char *const VIB_[4] = { "DEPTH", "RATE", "", "" };
    static const char *const CRUSH_[4] = { "BITS", "RATE", "", "" };
    static const char *const ARP_[4] = { "MODE", "RATE", "GATE", "OCTAVES" };
    static const char *const ARPG_[4] = { "MODE", "GLIDE", "VIBRATO", "" };   /* (GLIDE, POLYGLD) */
    static const char *const ORG_[4] = { "REVERB", "WARMTH", "DECAY", "FILTER" };
    static const char *const SHP_[4] = { "REVERB", "DELAY", "MODE", "FILTER" };
    if (k < 0 || k > 3) return "";
    switch (g_view) {
    case VIEW_GLOBAL: return GLO_[k];
    case VIEW_DSEQ: return DSEQ_[k];
    case VIEW_SEQ: return SEQ_[k];
    case VIEW_FX_REVERB: return REV_[k];
    case VIEW_FX_DELAY: return DLY_[k];
    case VIEW_FX_TAPE: return TAPE_[k];
    case VIEW_ENV_AD: return ENV_[k];
    case VIEW_FX_WARM: return WARM_[k];
    case VIEW_FX_VIB: return VIB_[k];
    case VIEW_FX_CRUSH: return CRUSH_[k];
    case VIEW_ARP: return ARP_IS_GLIDE(g_arp_mode) ? ARPG_[k] : ARP_[k];
    default: break;
    }
    if (g_bank == BANK_POCKET) {                     /* (1.4: POCKET's own four) */
        static const char *const PK_[4] = { "REVERB", "DELAY", "VOLUME", "FILTER" };
        return PK_[k];
    }
    if (g_bank == 0 && g_hm) return ORG_[k];
    if (g_bank == BANK_SHAPES) return SHP_[k];
    if (g_bank == BANK_OMNI) {
        static const char *const OMNI_[4] = { "REVERB", "SUSTAIN", "CHORD+BASS", "FILTER" };
        return OMNI_[k];
    }
    if (g_bank == BANK_RHYTHM) return RHY_[k];
    return HOME_[k];
}

/* clicking on the screen: the card under (x, y) - its button - or -1 */
LFM_API int lfm_card_button(int x, int y) {
    if (g_view != VIEW_HOME) return -1;
    static const int CX[4] = { 4, 62, 120, 178 }, CY[2] = { 20, 82 };
    for (int v = 0; v < (int)NUM_VOICES; v++) {
        int cx = CX[v % 4], cy = CY[v / 4];
        if (x >= cx && x < cx + 58 && y >= cy && y < cy + 60) return (int)VOICE_BTN_MAP[v];
    }
    return -1;
}
/* clicking on the drum sequencer: a drum's name picks it; a step turns it on or off */
LFM_API void lfm_click(int x, int y) {
    if (g_view == VIEW_DSEQ) {
        if (y < (int)DSEQ_Y0 - 1 || y >= (int)(DSEQ_Y0 + (uint32_t)NUM_DRUMS * DSEQ_RH) - 1) return;
        int d = (y - ((int)DSEQ_Y0 - 1)) / (int)DSEQ_RH;
        if (d < 0 || d >= NUM_DRUMS) return;
        g_dseq_cur = d;
        if (x >= 34) {
            int st = (x - 34) / 12;
            if (st >= 0 && st < g_dseq_len) { g_dseq[st] ^= (uint16_t)(1u << d); g_dseq_skip[st] = 0u; g_dseq_ver++; }
        }
    } else if (g_view == VIEW_SEQ) {
        for (int i = 0; i < SEQ_SHOWN && i < g_seq_len; i++)
            if (x >= (int)SEQ_CX(i) && x < (int)(SEQ_CX(i) + SEQ_CW) && y >= (int)SEQ_CY(i) && y < (int)(SEQ_CY(i) + SEQ_CH)) { g_seq_cur = i; break; }
    }
}

/* ================= (1.4) the new window: the FX and ARP monitors, the organs' buttons =================
 * The window reads these from its own thread (a glance at a number); everything that changes the
 * firmware (lfm_param_set, lfm_tab_toggle, lfm_boost_step) is called by the plugin between audio blocks. */
enum { LP_REV_MIX, LP_REV_SIZE, LP_REV_TONE, LP_REV_TYPE, LP_DLY_MIX, LP_DLY_TIME, LP_DLY_FB, LP_DLY_TONE,
       LP_TAPE_DRIVE, LP_TAPE_WOW, LP_TAPE_FLUT, LP_TAPE_HISS, LP_WARM, LP_VIB_DEPTH, LP_VIB_RATE, LP_CR_BITS, LP_CR_RATE,
       LP_ATTACK, LP_DECAY, LP_ARP_MODE, LP_ARP_RATE, LP_ARP_GATE, LP_ARP_OCT, LP_ARP_GLIDE, LP_ARP_VIB, LP_MELLO, LP_COUNT };
static const char *const LP_NAME[LP_COUNT] = { "MIX", "SIZE", "TONE", "TYPE", "MIX", "TIME", "REPEATS", "TONE",
    "DRIVE", "WOW", "FLUTTER", "HISS", "AMOUNT", "DEPTH", "RATE", "BITS", "RATE", "ATTACK", "DECAY",
    "MODE", "RATE", "GATE", "OCT", "GLIDE", "VIBRATO", "MELLO" };
LFM_API int lfm_param_count(void) { return LP_COUNT; }
LFM_API const char *lfm_param_name(int p) {
    if (p == LP_ARP_OCT && g_arp_mode == ARP_SWEEP) return "SPAN";
    return (p >= 0 && p < LP_COUNT) ? LP_NAME[p] : "";
}
/* how many steps it has (0: smooth) */
LFM_API int lfm_param_steps(int p) {
    switch (p) {
    case LP_REV_TYPE: return 2;
    case LP_CR_BITS: case LP_CR_RATE: return 9;
    case LP_ARP_MODE: return ARP_MODES - 1;          /* (UP .. POLYGLD: OFF is the ARP button) */
    case LP_ARP_RATE: return ARP_RATES;
    case LP_ARP_OCT: return 4;
    default: return 0;
    }
}
static int lp_arp_shown(void) { return g_arp_mode != ARP_OFF ? g_arp_mode : (g_arp_last != ARP_OFF ? g_arp_last : ARP_UP); }
static float lp_step01(int i, int n) { return n > 1 ? (float)i / (float)(n - 1) : 0.0f; }
static int lp_01step(float v, int n) { int i = (int)(clamp01(v) * (float)(n - 1) + 0.5f); return i < 0 ? 0 : (i >= n ? n - 1 : i); }
/* 0..1, as its bar shows it */
LFM_API float lfm_param_get(int p) {
    switch (p) {
    case LP_REV_MIX: return g_rev_mix;  case LP_REV_SIZE: return g_rev_decay;  case LP_REV_TONE: return g_rev_tone;
    case LP_REV_TYPE: return g_rev_type ? 1.0f : 0.0f;
    case LP_DLY_MIX: return g_dly_mix;  case LP_DLY_TIME: return g_dly_time;  case LP_DLY_FB: return g_dly_feedback;
    case LP_DLY_TONE: return g_dly_tone;
    case LP_TAPE_DRIVE: return tape_is_on() ? g_tape_drive : g_tape_last[0];
    case LP_TAPE_WOW: return tape_is_on() ? g_tape_wow : g_tape_last[1];
    case LP_TAPE_FLUT: return tape_is_on() ? g_tape_flut : g_tape_last[2];
    case LP_TAPE_HISS: return tape_is_on() ? g_tape_hiss : g_tape_last[3];
    case LP_WARM: return warm_is_on() ? g_warm : g_warm_last;
    case LP_VIB_DEPTH: return vib_is_on() ? g_vib : g_vib_last;
    case LP_VIB_RATE: return g_vib_rate;
    case LP_CR_BITS: return lp_step01(crush_is_on() ? g_cr_b : g_cr_bl, 9);
    case LP_CR_RATE: return lp_step01(crush_is_on() ? g_cr_r : g_cr_rl, 9);
    case LP_ATTACK: return g_attack;  case LP_DECAY: return g_decay;
    case LP_ARP_MODE: return lp_step01(lp_arp_shown() - 1, ARP_MODES - 1);
    case LP_ARP_RATE: return lp_step01(g_arp_rate, ARP_RATES);
    case LP_ARP_GATE: return (g_arp_gate - 0.1f) / 0.9f;
    case LP_ARP_OCT: return lp_step01(g_arp_oct - 1, 4);
    case LP_ARP_GLIDE: return g_arp_glide;  case LP_ARP_VIB: return g_arp_vib;
    case LP_MELLO: return g_mel_level;
    default: return 0.0f;
    }
}
/* (an effect switched off keeps its settings: dragging one of them changes what it comes back on with) */
LFM_API void lfm_param_set(int p, float v) {
    v = clamp01(v);
    switch (p) {
    case LP_REV_MIX: g_rev_mix = v; break;  case LP_REV_SIZE: g_rev_decay = v; break;  case LP_REV_TONE: g_rev_tone = v; break;
    case LP_REV_TYPE: g_rev_type = v >= 0.5f; break;
    case LP_DLY_MIX: g_dly_mix = v; break;  case LP_DLY_TIME: g_dly_time = v; break;  case LP_DLY_FB: g_dly_feedback = v; break;
    case LP_DLY_TONE: g_dly_tone = v; break;
    case LP_TAPE_DRIVE: case LP_TAPE_WOW: case LP_TAPE_FLUT: case LP_TAPE_HISS: {
        int k = p - LP_TAPE_DRIVE;
        if (tape_is_on()) {
            float *t[4] = { &g_tape_drive, &g_tape_wow, &g_tape_flut, &g_tape_hiss };
            *t[k] = v;
            if (!tape_is_on()) { g_tape_last[0] = g_tape_last[1] = g_tape_last[2] = g_tape_last[3] = 0.0f; }   /* (all down: off) */
        } else g_tape_last[k] = v;
        break;
    }
    case LP_WARM: if (warm_is_on()) { g_warm = v; if (v > 0.004f) g_warm_last = v; } else if (v > 0.004f) g_warm_last = v; break;
    case LP_VIB_DEPTH: if (vib_is_on()) { g_vib = v; if (v > 0.004f) g_vib_last = v; } else if (v > 0.004f) g_vib_last = v; break;
    case LP_VIB_RATE: g_vib_rate = v; break;
    case LP_CR_BITS: if (crush_is_on()) { g_cr_b = lp_01step(v, 9); if (crush_is_on()) { g_cr_bl = g_cr_b; g_cr_rl = g_cr_r; } } else g_cr_bl = lp_01step(v, 9); break;
    case LP_CR_RATE: if (crush_is_on()) { g_cr_r = lp_01step(v, 9); if (crush_is_on()) { g_cr_bl = g_cr_b; g_cr_rl = g_cr_r; } } else g_cr_rl = lp_01step(v, 9); break;
    case LP_ATTACK: g_attack = v; break;  case LP_DECAY: g_decay = v; break;
    case LP_ARP_MODE: {
        int m = 1 + lp_01step(v, ARP_MODES - 1);
        if (g_arp_mode != ARP_OFF) { if (m != g_arp_mode) { g_arp_mode = m; g_arp_reset = 1; } }
        g_arp_last = m;
        break;
    }
    case LP_ARP_RATE: g_arp_rate = lp_01step(v, ARP_RATES); break;
    case LP_ARP_GATE: g_arp_gate = 0.1f + 0.9f * v; break;
    case LP_ARP_OCT: g_arp_oct = 1 + lp_01step(v, 4); break;
    case LP_ARP_GLIDE: g_arp_glide = v; break;  case LP_ARP_VIB: g_arp_vib = v; break;
    case LP_MELLO: g_mel_level = v; if (v > 0.005f) g_mel_last = v; break;
    default: break;
    }
}
static void lp_pct(char *b, float v) { int n = (int)(clamp01(v) * 100.0f + 0.5f); b[0] = (char)('0' + n / 100); b[1] = (char)('0' + (n / 10) % 10); b[2] = (char)('0' + n % 10); b[3] = '%'; b[4] = 0; }
/* its value, as words */
LFM_API const char *lfm_param_text(int p) {
    static char b[16];
    switch (p) {
    case LP_REV_TYPE: return g_rev_type ? "PLATE" : "HALL";
    case LP_CR_BITS: { int i = crush_is_on() ? g_cr_b : g_cr_bl; if (!i) return "OFF"; b[0] = (char)('0' + CR_BITS[i] / 10); b[1] = (char)('0' + CR_BITS[i] % 10); b[2] = 0; return CR_BITS[i] < 10 ? b + 1 : b; }
    case LP_CR_RATE: return CR_RNAME[crush_is_on() ? g_cr_r : g_cr_rl];
    case LP_VIB_RATE: { int t = (int)(vib_hz() * 10.0f + 0.5f); b[0] = (char)('0' + t / 10); b[1] = '.'; b[2] = (char)('0' + t % 10); b[3] = 'H'; b[4] = 'Z'; b[5] = 0; return b; }
    case LP_ARP_MODE: return ARP_NAMES[lp_arp_shown()];
    case LP_ARP_RATE: return ARP_RATE_NAMES[g_arp_rate];
    case LP_ARP_OCT: b[0] = (char)('0' + g_arp_oct); b[1] = 0; return b;
    case LP_ARP_GLIDE: { int ms = (int)((0.002f + g_arp_glide * g_arp_glide * 0.6f) * 1000.0f + 0.5f); int i = 0; if (ms >= 100) b[i++] = (char)('0' + ms / 100); if (ms >= 10) b[i++] = (char)('0' + (ms / 10) % 10); b[i++] = (char)('0' + ms % 10); b[i++] = 'M'; b[i++] = 'S'; b[i] = 0; return b; }
    default: lp_pct(b, lfm_param_get(p)); return b;
    }
}

/* the monitors' tabs: REV ECHO TAPE WARM VIB CRUSH ENV in the FX monitor, then the ARP's */
enum { LT_REV, LT_ECHO, LT_TAPE, LT_WARM, LT_VIB, LT_CRUSH, LT_ENV, LT_ARP, LT_COUNT };
static const char *const LT_NAME[LT_COUNT] = { "REV", "ECHO", "TAPE", "WARM", "VIB", "CRUSH", "ENV", "ARP" };
LFM_API int lfm_tab_count(void) { return LT_COUNT; }
LFM_API const char *lfm_tab_name(int t) { return (t >= 0 && t < LT_COUNT) ? LT_NAME[t] : ""; }
/* the parameter in each of a tab's four rows (-1: none) */
LFM_API int lfm_tab_param(int t, int row) {
    static const int8_t P[LT_COUNT][4] = {
        { LP_REV_MIX, LP_REV_SIZE, LP_REV_TONE, LP_REV_TYPE }, { LP_DLY_MIX, LP_DLY_TIME, LP_DLY_FB, LP_DLY_TONE },
        { LP_TAPE_DRIVE, LP_TAPE_WOW, LP_TAPE_FLUT, LP_TAPE_HISS }, { LP_WARM, -1, -1, -1 }, { LP_VIB_DEPTH, LP_VIB_RATE, -1, -1 },
        { LP_CR_BITS, LP_CR_RATE, -1, -1 }, { LP_ATTACK, LP_DECAY, -1, -1 }, { LP_ARP_MODE, LP_ARP_RATE, LP_ARP_GATE, LP_ARP_OCT } };
    if (t < 0 || t >= LT_COUNT || row < 0 || row > 3) return -1;
    if (t == LT_ARP && ARP_IS_GLIDE(lp_arp_shown())) { static const int8_t G[4] = { LP_ARP_MODE, LP_ARP_GLIDE, LP_ARP_VIB, -1 }; return G[row]; }
    return P[t][row];
}
static float lt_rev_last = 0.25f, lt_dly_last = 0.3f;
/* on (1), off (0), or no switch (-1: the envelope) */
LFM_API int lfm_tab_on(int t) {
    switch (t) {
    case LT_REV: return g_rev_mix > 0.004f;  case LT_ECHO: return g_dly_mix > 0.004f;
    case LT_TAPE: return tape_is_on();  case LT_WARM: return warm_is_on();  case LT_VIB: return vib_is_on();
    case LT_CRUSH: return crush_is_on();  case LT_ARP: return g_arp_mode != ARP_OFF;
    default: return -1;
    }
}
LFM_API void lfm_tab_toggle(int t) {
    switch (t) {
    case LT_REV: if (g_rev_mix > 0.004f) { lt_rev_last = g_rev_mix; g_rev_mix = 0.0f; } else g_rev_mix = lt_rev_last > 0.02f ? lt_rev_last : 0.25f; break;
    case LT_ECHO: if (g_dly_mix > 0.004f) { lt_dly_last = g_dly_mix; g_dly_mix = 0.0f; } else g_dly_mix = lt_dly_last > 0.02f ? lt_dly_last : 0.3f; break;
    case LT_TAPE: tape_toggle(); break;  case LT_WARM: warm_toggle(); break;  case LT_VIB: vib_toggle(); break;
    case LT_CRUSH: crush_toggle(); break;
    case LT_ARP:                                     /* (as tapping ARP in its window) */
        if (g_arp_mode != ARP_OFF) { g_arp_last = g_arp_mode; g_arp_mode = ARP_OFF; }
        else g_arp_mode = g_arp_last != ARP_OFF ? g_arp_last : ARP_UP;
        g_arp_reset = 1;
        break;
    default: break;
    }
}

/* the organs' own buttons: 1 FARFISA (VIB, BOOSTER), 2 HAMMOND (LESLIE), 0 none */
LFM_API int lfm_ctx(void) { return (g_view == VIEW_HOME && g_bank == 0 && g_hm) ? (g_org ? 1 : 2) : 0; }
LFM_API const char *lfm_ctx_text(int k) {
    static const char *const VIB[4] = { "LIGHT FAST", "LIGHT SLOW", "HEAVY FAST", "HEAVY SLOW" };
    static const char *const LES[3] = { "OFF", "SLOW", "FAST" };
    static const char *const BOO[4] = { "OFF", "MTB", "MTB+", "ALL" };
    if (lfm_ctx() == 1) return k == 0 ? VIB[(g_ff_deep ? 2 : 0) + (g_ff_fast ? 0 : 1)] : BOO[g_ff_boost & 3];
    if (lfm_ctx() == 2) return k == 0 ? LES[g_hm_les < 0 ? 0 : (g_hm_les > 2 ? 2 : g_hm_les)] : "";
    return "";
}
/* BOOSTER: OFF, MTB, MTB+, ALL (as tapping HOME on the FARFISA) */
LFM_API void lfm_boost_step(void) { if (lfm_ctx() == 1) g_ff_boost = (g_ff_boost + 1) & 3; }
/* what the TEMPO knob (ALGORITHM) does here */
LFM_API const char *lfm_algo_label(void) {
    if (lfm_ctx() == 1) return "PRESET";
    if (g_view == VIEW_HOME && g_bank == BANK_OMNI) return "BANK";
    return "TEMPO";
}
/* OCT - / OCT +: the notes from the DAW (and the window's keyboard) moved by as many octaves - but not OMNI's
 * (its keys are its chords and strings: OCT moves its chord itself) or the RHYTHM bank's (its keys are its drums) */
LFM_API int lfm_midi_shift(void) {
    if (g_bank == BANK_OMNI || g_bank == BANK_RHYTHM || g_rhythm_ui) return 0;
    return 12 * g_octave_shift;
}
/* PLAY: the RHYTHM bank's beats stopped, or the last ones started again (the first beat, if none yet) */
static int lb_last[2] = { 0, -1 };
LFM_API int lfm_beat_on(void) { return g_beat_sel[0] >= 0 || g_beat_sel[1] >= 0; }
LFM_API void lfm_beat_toggle(void) {
    if (lfm_beat_on()) { lb_last[0] = g_beat_sel[0]; lb_last[1] = g_beat_sel[1]; g_beat_sel[0] = g_beat_sel[1] = -1; }
    else { g_beat_sel[0] = lb_last[0] >= 0 ? lb_last[0] : 0; g_beat_sel[1] = lb_last[1]; }
}
/* back to the bank's own screen (the plugin keeps it there: the effects and the ARP are in their monitors) */
LFM_API void lfm_home(void) { if (g_view != VIEW_HOME && g_view != VIEW_SPLASH) { g_view = VIEW_HOME; g_need_full_clear = 1; } }
