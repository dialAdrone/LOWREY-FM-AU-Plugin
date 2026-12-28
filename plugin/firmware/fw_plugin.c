/* Lowrey FM as a library for the plugin: main.c (the very firmware of the FM-1)
 * with the FM-1's API (fm1.h) done in memory, and a few functions for the plugin.
 * The plugin loads a private copy of this library for each instance, so each one
 * has its own firmware with its own settings. */
#include <stddef.h>
#include <string.h>
#define LOWREY_OWN_MASTER                 /* (no platform volume here: Lowrey FM follows MASTER itself) */
#include "main.c"

#define LFM_API __attribute__((visibility("default")))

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
LFM_API int lfm_version(void) { return 2; }   /* (2: Lowrey FM 1.4) */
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
    static const char *const ARP_[4] = { "MODE", "RATE", "GATE", "" };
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
    case VIEW_ARP: return ARP_[k];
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
