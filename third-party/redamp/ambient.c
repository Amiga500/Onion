/* Offline ambient synthesis at 48 kHz, stereo float output in (-1, 1).
 * All state belongs to one decoder instance; each session uses a fresh random seed.
 *
 * The Miyoo Mini speaker reproduces little below ~250 Hz, so every preset keeps
 * its character in the 250 Hz - 6 kHz range and treats deep bass as optional
 * weight for headphones. Levels are matched to roughly -20 dBFS RMS. */
#include "ambient.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>

#define RATE 48000
#define TWO_PI 6.283185307179586
#define TBITS 12
#define TABLE (1 << TBITS)
#define FRAC_BITS (32 - TBITS)
#define CTRL 32                  /* control-rate block (samples) */
#define VOICES 20
#define PARTIALS 4
#define GRAINS 48                /* bubbles, raindrops */
#define ECHO_LEN 32768           /* 0.68 s, power of two */
#define WAVES 2
#define FOAM_F 0.4541525f      /* svf_f(3500 Hz) */
#define BIRD_LP 0.6427876f    /* svf_f(5000 Hz) */

/* ------------------------------------------------------------------ basics */
static float sine_table[TABLE + 1];
static pthread_once_t table_once = PTHREAD_ONCE_INIT;
static void init_table(void) {
    for (int i = 0; i <= TABLE; i++) sine_table[i] = (float)sin(TWO_PI * i / TABLE);
}
/* 32-bit phase accumulator, linear interpolation. */
static inline float sine32(uint32_t ph) {
    uint32_t i = ph >> FRAC_BITS;
    float f = (float)(ph & ((1u << FRAC_BITS) - 1)) * (1.0f / (float)(1u << FRAC_BITS));
    float a = sine_table[i];
    return a + (sine_table[i + 1] - a) * f;
}
static inline uint32_t hz_inc(double hz) {
    if (hz < 0) hz = 0;
    if (hz > RATE * 0.45) hz = RATE * 0.45;
    return (uint32_t)(hz / RATE * 4294967296.0);
}
static inline double midi_hz(double m) { return 440.0 * pow(2.0, (m - 69.0) / 12.0); }
/* Multiplier that decays by 60 dB over `seconds`. */
static float t60(float seconds) {
    if (seconds <= 0) return 0;
    return (float)pow(0.001, 1.0 / (seconds * RATE));
}
/* One-pole coefficient for a cutoff in Hz. */
static float onepole(float hz) { return 1.0f - (float)exp(-TWO_PI * hz / RATE); }

typedef struct { float lp, bp; } svf;   /* Chamberlin state-variable filter */
/* f = 2 sin(pi fc / fs), q = 1 / Q. Returns band-pass; low-pass is in s->lp. */
static inline float svf_tick(svf *s, float in, float f, float q) {
    float hp = in - s->lp - q * s->bp;
    s->bp += f * hp;
    s->lp += f * s->bp;
    return s->bp;
}
static inline float svf_f(float hz) {
    if (hz > 7000) hz = 7000;
    return 2.0f * sinf((float)(3.141592653589793 * hz / RATE));
}

/* --------------------------------------------------------------- voices */
enum { T_BELL, T_GLASS, T_KEYS, T_PIANO, T_PAD, T_DRONE, T_SOFT };
typedef struct {
    float ratio[PARTIALS], amp[PARTIALS], decay_s[PARTIALS]; /* decay 0 = sustain */
    float attack, release;
} timbre;
static const timbre TIMBRES[] = {
    /* Bell: inharmonic partials, upper ones fade first. */
    [T_BELL]  = {{1.0f, 2.76f, 5.40f, 8.93f}, {1.0f, 0.45f, 0.22f, 0.10f}, {5.0f, 2.2f, 0.9f, 0.4f}, 0.003f, 1.5f},
    [T_GLASS] = {{1.0f, 2.32f, 4.25f, 6.63f}, {1.0f, 0.32f, 0.14f, 0.06f}, {4.0f, 1.6f, 0.7f, 0.3f}, 0.008f, 1.5f},
    /* Electric piano: harmonic body with a short bright tine. */
    [T_KEYS]  = {{1.0f, 2.0f, 3.0f, 7.0f}, {1.0f, 0.30f, 0.10f, 0.12f}, {3.0f, 1.4f, 0.6f, 0.06f}, 0.004f, 0.6f},
    [T_PIANO] = {{1.0f, 2.003f, 3.008f, 4.016f}, {1.0f, 0.42f, 0.18f, 0.08f}, {4.0f, 1.8f, 0.9f, 0.5f}, 0.005f, 0.8f},
    /* Pad: slightly detuned pair for slow beating, plus soft harmonics. */
    [T_PAD]   = {{1.0f, 1.0035f, 2.0f, 2.997f}, {1.0f, 0.75f, 0.30f, 0.14f}, {0, 0, 0, 0}, 2.5f, 3.5f},
    /* Drone: rich enough in harmonics to be heard on a small speaker. */
    [T_DRONE] = {{1.0f, 1.002f, 2.0f, 3.0f}, {0.75f, 0.6f, 0.6f, 0.35f}, {0, 0, 0, 0}, 5.0f, 6.0f},
    [T_SOFT]  = {{1.0f, 2.0f, 3.0f, 1.0f}, {1.0f, 0.10f, 0.03f, 0.0f}, {0, 0, 0, 0}, 0.35f, 2.5f},
};
typedef struct {
    uint32_t ph[PARTIALS], inc[PARTIALS];
    float g[PARTIALS], gd[PARTIALS];      /* partial gain and its decay multiplier */
    float env, att_inc, rel_mul;
    float gain_l, gain_r;
    uint32_t gate, age;                   /* samples until release */
    int active, releasing;
} voice;

/* ----------------------------------------------------------- grain voices */
/* A short damped sine with a pitch glide: bubbles, raindrops, plinks. */
typedef struct {
    uint32_t ph, inc;
    float glide;          /* per-sample multiplier on inc */
    float env, decay, gl, gr;
    float attack, peak;
    int life;
} grain;

/* --------------------------------------------------------------- reverb */
#define RV_LINES 4
static const int RV_LEN[RV_LINES] = {1687, 2053, 2459, 2917};
static const int AP_LEN[4] = {142, 379, 107, 277};
typedef struct {
    float line[RV_LINES][2917];
    int pos[RV_LINES];
    float fb[RV_LINES], damp_state[RV_LINES], damp;
    float ap[4][379];
    int ap_pos[4];
} reverb;
static void reverb_init(reverb *r, float rt60, float damp_hz) {
    for (int i = 0; i < RV_LINES; i++) r->fb[i] = (float)pow(0.001, RV_LEN[i] / (rt60 * RATE));
    r->damp = onepole(damp_hz);
}
static inline float allpass(reverb *r, int k, float x) {
    float *b = r->ap[k];
    int p = r->ap_pos[k];
    float y = b[p];
    float w = x + 0.6f * y;
    b[p] = w;
    if (++r->ap_pos[k] >= AP_LEN[k]) r->ap_pos[k] = 0;
    return y - 0.6f * w;
}
/* Small feedback-delay network with a Hadamard matrix and damped loops. */
static inline void reverb_tick(reverb *r, float inl, float inr, float *outl, float *outr) {
    float a = allpass(r, 1, allpass(r, 0, inl));
    float b = allpass(r, 3, allpass(r, 2, inr));
    float y[RV_LINES];
    for (int i = 0; i < RV_LINES; i++) {
        float v = r->line[i][r->pos[i]];
        r->damp_state[i] += r->damp * (v - r->damp_state[i]);
        y[i] = r->damp_state[i];
    }
    float h0 = 0.5f * (y[0] + y[1] + y[2] + y[3]);
    float h1 = 0.5f * (y[0] - y[1] + y[2] - y[3]);
    float h2 = 0.5f * (y[0] + y[1] - y[2] - y[3]);
    float h3 = 0.5f * (y[0] - y[1] - y[2] + y[3]);
    float in[RV_LINES] = {h0 * r->fb[0] + a, h1 * r->fb[1] + b, h2 * r->fb[2] + a, h3 * r->fb[3] + b};
    for (int i = 0; i < RV_LINES; i++) {
        r->line[i][r->pos[i]] = in[i];
        if (++r->pos[i] >= RV_LEN[i]) r->pos[i] = 0;
    }
    *outl = y[0] + 0.6f * y[2];
    *outr = y[1] + 0.6f * y[3];
}

/* ---------------------------------------------------------------- presets */
typedef struct {
    int key;                    /* MIDI note of the chord voicings' reference */
    int scale[8], scale_n;      /* melody scale, semitones above key */
    int chords[4][4];           /* voicings, semitones above key */
    float chord_s;              /* seconds per chord */
    int pad, lead;              /* timbres; -1 = none */
    float pad_amp, lead_amp;
    float beat_s;               /* melody grid */
    float note_prob;            /* chance of a note on each beat inside a phrase */
    int lo, hi;                 /* melody MIDI range */
    float rv_mix, rv_t60, rv_damp, echo_mix;
    float gain;                 /* level match */
} preset_def;

static const preset_def PRESETS[8] = {
    /* 0 Soft Bells: E major pentatonic bells over airy major-seventh pads. */
    {52, {0, 2, 4, 7, 9}, 5, {{0, 7, 11, 16}, {-3, 4, 9, 12}, {5, 9, 12, 16}, {-5, 2, 7, 11}},
     11, T_PAD, T_BELL, 0.030f, 0.11f, 0.62f, 0.55f, 71, 88, 0.30f, 3.2f, 5000, 0, 1.48f},
    /* 1 Deep Drone: open fifths in C that shift slowly, rare high tones. */
    {48, {0, 3, 5, 7, 10}, 5, {{0, 7, 12, 19}, {0, 5, 12, 17}, {0, 7, 12, 15}, {-2, 5, 10, 17}},
     18, T_DRONE, T_SOFT, 0.036f, 0.035f, 2.2f, 0.35f, 72, 84, 0.35f, 4.5f, 3000, 0, 1.84f},
    /* 2 Tape Echo: dorian electric piano through a wobbling ping-pong tape delay. */
    {50, {0, 2, 3, 5, 7, 9, 10}, 7, {{0, 7, 10, 15}, {5, 9, 12, 15}, {8, 12, 15, 19}, {7, 10, 14, 19}},
     9, T_PAD, T_KEYS, 0.018f, 0.12f, 0.36f, 0.55f, 62, 79, 0.18f, 2.0f, 4000, 0.42f, 2.00f},
    /* 3 Glass Lake: high glassy tones in G lydian with a long, bright reverb. */
    {55, {0, 2, 4, 6, 7, 9, 11}, 7, {{0, 7, 11, 18}, {-3, 4, 7, 11}, {5, 9, 12, 16}, {7, 11, 14, 19}},
     12, T_PAD, T_GLASS, 0.024f, 0.10f, 0.80f, 0.45f, 76, 91, 0.42f, 4.5f, 6500, 0, 1.33f},
    /* 4 Quiet Space: very sparse tones, wide pads and a faint shimmering air. */
    {48, {0, 2, 7, 9, 14}, 5, {{0, 7, 14, 19}, {-4, 3, 7, 14}, {5, 9, 16, 19}, {3, 10, 14, 19}},
     16, T_PAD, T_SOFT, 0.032f, 0.050f, 1.6f, 0.30f, 72, 88, 0.50f, 6.0f, 4500, 0, 1.24f},
    /* 5 Warm Pads: lush F major sevenths with an occasional soft lead. */
    {53, {0, 2, 4, 7, 9}, 5, {{0, 7, 11, 16}, {-3, 4, 7, 11}, {5, 9, 12, 16}, {7, 11, 14, 16}},
     10, T_PAD, T_SOFT, 0.048f, 0.040f, 1.2f, 0.30f, 67, 81, 0.32f, 3.5f, 3500, 0, 1.07f},
    /* 6 Night Rain: soft minor piano and pads behind steady rain. */
    {50, {0, 2, 3, 5, 7, 10}, 6, {{0, 7, 14, 15}, {-4, 3, 7, 12}, {5, 8, 12, 15}, {7, 12, 14, 17}},
     12, T_PAD, T_PIANO, 0.020f, 0.075f, 0.9f, 0.40f, 62, 77, 0.28f, 2.8f, 3500, 0, 2.57f},
    /* 7 Slow Keys: unhurried piano phrases in C major. */
    {48, {0, 2, 4, 5, 7, 9, 11}, 7, {{0, 7, 11, 16}, {-3, 4, 7, 12}, {5, 9, 12, 16}, {7, 11, 14, 16}},
     10, T_PAD, T_PIANO, 0.014f, 0.12f, 0.75f, 0.60f, 60, 79, 0.24f, 2.6f, 4500, 0, 2.72f},
};

/* -------------------------------------------------------------- the synth */
typedef struct {
    float t, period, build, intensity, pan;
    float e, foam, f;                     /* control-rate envelope, foam, filter */
    int active;
    svf fl, fr;
    float foam_l, foam_r;
} wave;

struct ambient_synth {
    int preset;
    uint32_t rng;
    const preset_def *def;
    /* music */
    voice v[VOICES];
    int chord, chord_step, until_chord, until_beat, phrase_left, rest_beats, mel;
    float tempo_scale;
    /* noise sources */
    float pink_l[3], pink_r[3], brown_l, brown_r;
    float lp1_l, lp1_r, lp2_l, lp2_r, hp_in_l, hp_in_r;
    float mod, mod_target, mod2, mod2_target;
    int ctrl;
    float ctrl_f1, ctrl_f2;
    svf s1l, s1r, s2l, s2r;
    /* grains */
    grain gr[GRAINS];
    int grain_wait, plink_wait;
    float burst;
    /* birds */
    grain bird;
    int bird_wait, bird_syllables, bird_species, bird_gap;
    float bird_pan;
    float bird_trill_ph, bird_trill;
    svf bird_lp;
    /* ocean */
    wave waves[WAVES];
    int next_wave;
    /* output */
    float dc_l, dc_r, dc_in_l, dc_in_r;
    float send_l, send_r;
    uint32_t wow_ph, flutter_ph;
    float echo_lp_l, echo_lp_r, echo_hp_l, echo_hp_r;
    int echo_pos;
    float echo[ECHO_LEN][2];
    reverb rv;
};

static uint32_t rnd(ambient_synth *s) {
    uint32_t x = s->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return s->rng = x;
}
static float unit(ambient_synth *s) { return (rnd(s) >> 8) * (1.0f / 16777216.0f); }
static float white(ambient_synth *s) { return (float)(int32_t)rnd(s) * (1.0f / 2147483648.0f); }
static float range(ambient_synth *s, float a, float b) { return a + (b - a) * unit(s); }
/* Paul Kellet's economy pink filter. */
static float pink(float *b, float w) {
    b[0] = 0.99765f * b[0] + w * 0.0990460f;
    b[1] = 0.96300f * b[1] + w * 0.2965164f;
    b[2] = 0.57000f * b[2] + w * 1.0526913f;
    return (b[0] + b[1] + b[2] + w * 0.1848f) * 0.22f;
}
static void pan_gains(float pan, float *l, float *r) {
    float a = pan * 1.5707964f;
    *l = cosf(a); *r = sinf(a);
}

/* ---------------------------------------------------------------- music */
static void note_on(ambient_synth *s, int type, double midi, float amp, float hold_s, float pan) {
    int slot = -1;
    for (int i = 0; i < VOICES; i++) if (!s->v[i].active) { slot = i; break; }
    if (slot < 0) {   /* steal the quietest releasing voice; never cut a sounding pad */
        float best = 1e9f;
        for (int i = 0; i < VOICES; i++)
            if (s->v[i].releasing && s->v[i].env < best) { best = s->v[i].env; slot = i; }
        if (slot < 0 || best > 0.05f) return;
    }
    const timbre *t = &TIMBRES[type];
    voice *v = &s->v[slot];
    double hz = midi_hz(midi);
    for (int k = 0; k < PARTIALS; k++) {
        v->ph[k] = rnd(s);   /* random phases avoid identical-onset buzz in chords */
        v->inc[k] = t->amp[k] > 0 && hz * t->ratio[k] < RATE * 0.45 ? hz_inc(hz * t->ratio[k]) : 0;
        v->g[k] = v->inc[k] ? t->amp[k] : 0;
        v->gd[k] = t->decay_s[k] > 0 ? t60(t->decay_s[k]) : 1.0f;
    }
    v->env = 0;
    v->att_inc = 1.0f / (t->attack * RATE);
    v->rel_mul = t60(t->release);
    pan_gains(pan, &v->gain_l, &v->gain_r);
    v->gain_l *= amp; v->gain_r *= amp;
    v->gate = (uint32_t)(hold_s * RATE);
    v->age = 0;
    v->active = 1; v->releasing = 0;
}
static inline void voices_tick(ambient_synth *s, float *l, float *r) {
    for (int i = 0; i < VOICES; i++) {
        voice *v = &s->v[i];
        if (!v->active) continue;
        if (!v->releasing) {
            if (v->env < 1.0f) { v->env += v->att_inc; if (v->env > 1.0f) v->env = 1.0f; }
            if (++v->age >= v->gate) v->releasing = 1;
        } else {
            v->env *= v->rel_mul;
            if (v->env < 0.0002f) { v->active = 0; continue; }
        }
        float x = 0;
        for (int k = 0; k < PARTIALS; k++) {
            if (!v->inc[k]) continue;
            x += v->g[k] * sine32(v->ph[k]);
            v->ph[k] += v->inc[k];
            v->g[k] *= v->gd[k];
        }
        x *= v->env;
        *l += x * v->gain_l; *r += x * v->gain_r;
    }
}
/* Index into an endless scale (all octaves). */
static int scale_note(const preset_def *d, int idx) {
    int n = d->scale_n, oct = idx >= 0 ? idx / n : -((-idx + n - 1) / n);
    int deg = idx - oct * n;
    return d->key + 12 * oct + d->scale[deg];
}
static int scale_index_near(const preset_def *d, int midi) {
    int best = 0, dist = 1000;
    for (int i = -20; i < 40; i++) {
        int m = scale_note(d, i), e = abs(m - midi);
        if (e < dist) { dist = e; best = i; }
    }
    return best;
}
static void music_control(ambient_synth *s) {
    const preset_def *d = s->def;
    int p = s->preset;
    if (--s->until_chord <= 0) {
        s->chord = (s->chord + s->chord_step + 4) & 3;
        const int *c = d->chords[s->chord];
        float span = d->chord_s + TIMBRES[d->pad].release * 0.25f;
        for (int j = 0; j < 4; j++)
            note_on(s, d->pad, d->key + c[j] + (p == 1 ? 0 : 12), d->pad_amp * (j == 0 ? 1.1f : 1.0f), span,
                    0.2f + 0.6f * (j / 3.0f));
        if (p == 1)   /* upper layer: the same open fifth two octaves up, very soft */
            for (int j = 1; j < 3; j++)
                note_on(s, T_PAD, d->key + c[j] + 24, d->pad_amp * 0.55f, span, j == 1 ? 0.3f : 0.7f);
        if (p == 7 || p == 6)   /* a soft left-hand bass note on the piano presets */
            note_on(s, T_PIANO, d->key + c[0] - 12, d->lead_amp * 0.55f, 2.5f, 0.45f);
        s->until_chord = (int)(d->chord_s * s->tempo_scale * RATE / CTRL);
    }
    if (--s->until_beat > 0) return;
    s->until_beat = (int)(d->beat_s * s->tempo_scale * RATE / CTRL);
    if (s->rest_beats > 0) { s->rest_beats--; return; }
    if (s->phrase_left <= 0) {
        /* Start a phrase on a chord tone near the middle of the range. */
        s->phrase_left = 3 + (int)(rnd(s) % 5);
        const int *c = s->def->chords[s->chord];
        int target = (d->lo + d->hi) / 2 + (int)(rnd(s) % 7) - 3;
        int tone = d->key + c[rnd(s) % 4];
        while (tone < target - 6) tone += 12;
        while (tone > target + 6) tone -= 12;
        s->mel = scale_index_near(d, tone);
    } else {
        static const int steps[] = {-2, -1, -1, 1, 1, 2, -3, 3};
        int step = steps[rnd(s) % (p == 7 || p == 6 ? 6 : 8)];
        int m = scale_note(d, s->mel + step);
        if (m < d->lo || m > d->hi) step = -step;
        s->mel += step;
    }
    if (unit(s) < d->note_prob) {
        int m = scale_note(d, s->mel);
        float amp = d->lead_amp * range(s, 0.7f, 1.0f);
        float hold = d->beat_s * (1 + (int)(rnd(s) % 3));
        float pan = range(s, 0.25f, 0.75f);
        note_on(s, d->lead, m, amp, hold, pan);
        /* Bells and glass occasionally ring a harmony a third or so below. */
        if ((p == 0 || p == 3) && unit(s) < 0.25f)
            note_on(s, d->lead, scale_note(d, s->mel - 2), amp * 0.6f, hold, 1 - pan);
    }
    if (--s->phrase_left <= 0) s->rest_beats = 2 + (int)(rnd(s) % 5);
}

/* --------------------------------------------------------------- grains */
static grain *grain_slot(ambient_synth *s) {
    for (int i = 0; i < GRAINS; i++) if (s->gr[i].life <= 0) return &s->gr[i];
    return NULL;
}
/* freq in Hz, glide = total pitch ratio over the grain, dur in seconds */
static void grain_start(ambient_synth *s, grain *g, float hz, float glide, float dur, float amp, float pan) {
    (void)s;
    if (!g) return;
    g->ph = 0;
    g->inc = hz_inc(hz);
    g->life = (int)(dur * RATE);
    if (g->life < 8) g->life = 8;
    g->glide = powf(glide, 1.0f / g->life);
    g->decay = t60(dur);
    g->attack = 1.0f / (0.0006f * RATE);
    g->env = 0; g->peak = 1;
    pan_gains(pan, &g->gl, &g->gr);
    g->gl *= amp; g->gr *= amp;
}
static inline float grain_tick(grain *g) {
    if (g->life <= 0) return 0;
    if (g->peak > 0) { g->env += g->attack; if (g->env >= 1) { g->env = 1; g->peak = 0; } }
    else g->env *= g->decay;
    float x = sine32(g->ph) * g->env;
    g->ph += g->inc;
    g->inc = (uint32_t)(g->inc * g->glide);
    g->life--;
    return x;
}
static inline void grains_tick(ambient_synth *s, float *l, float *r) {
    for (int i = 0; i < GRAINS; i++) {
        grain *g = &s->gr[i];
        if (g->life <= 0) continue;
        float x = grain_tick(g);
        *l += x * g->gl; *r += x * g->gr;
    }
}
/* Slow random walk used for natural, non-periodic modulation. */
static void wander(ambient_synth *s, float *v, float *target, float lo, float hi, float speed) {
    if (unit(s) < 0.004f) *target = range(s, lo, hi);
    *v += speed * (*target - *v);
}

/* -------------------------------------------------------------- forest */
static void forest_control(ambient_synth *s) {
    /* The stream's flow and its bubbling density drift independently. */
    wander(s, &s->mod, &s->mod_target, 0.55f, 1.0f, 0.004f);
    wander(s, &s->mod2, &s->mod2_target, 0.4f, 1.0f, 0.01f);
    s->ctrl_f1 = svf_f(900 + 500 * s->mod);
    s->ctrl_f2 = svf_f(2600 + 900 * s->mod2);
    /* Bubbles: many tiny rising chirps; density comes in gurgling bursts. */
    if (unit(s) < 0.002f) s->burst = range(s, 1.5f, 3.0f);
    s->burst += 0.02f * (1.0f - s->burst);
    float per_block = 70.0f * s->mod2 * s->burst * CTRL / RATE;
    while (unit(s) < per_block) {
        per_block -= 1.0f;
        float size = unit(s);                     /* small bubbles are common */
        float hz = 550 + 1700 * size * size + range(s, -100, 100);
        float dur = 0.006f + (1 - size) * 0.022f;
        float amp = 0.028f + 0.095f * unit(s) * unit(s);
        grain_start(s, grain_slot(s), hz, range(s, 1.3f, 2.0f), dur, amp, range(s, 0.1f, 0.9f));
    }
    /* Birds: each species has its own motif; songs are separated by water. */
    if (s->bird.life > 0) return;
    if (s->bird_gap > 0) { s->bird_gap--; return; }
    if (s->bird_syllables > 0) {
        static const float base[3] = {3300, 2400, 4200};
        static const float glide[3] = {0.72f, 1.45f, 0.85f};
        static const float dur[3] = {0.11f, 0.16f, 0.06f};
        int sp = s->bird_species;
        float hz = base[sp] * range(s, 0.95f, 1.05f) * (s->bird_syllables == 1 && sp == 1 ? 0.8f : 1.0f);
        grain_start(s, &s->bird, hz, glide[sp], dur[sp] * range(s, 0.9f, 1.15f), 1.0f, s->bird_pan);
        s->bird_trill = sp == 2 ? 0 : (sp == 0 ? 28.0f : 0);
        s->bird_syllables--;
        s->bird_gap = (int)(range(s, 0.05f, 0.10f) * RATE / CTRL) + (sp == 2 ? 0 : 2);
        return;
    }
    if (--s->bird_wait > 0) return;
    s->bird_species = (int)(rnd(s) % 3);
    s->bird_syllables = s->bird_species == 2 ? 5 + (int)(rnd(s) % 5) : 2 + (int)(rnd(s) % 3);
    s->bird_pan = range(s, 0.15f, 0.85f);
    s->bird_wait = (int)(range(s, 7, 18) * RATE / CTRL);
}
static void forest_sample(ambient_synth *s, float *l, float *r) {
    float wl = white(s), wr = white(s), wc = white(s);
    float nl = 0.7f * wl + 0.3f * wc, nr = 0.7f * wr + 0.3f * wc;
    /* Running water: two band-passed noise layers, the upper one sparkling. */
    float body_l = svf_tick(&s->s1l, nl, s->ctrl_f1, 0.7f);
    float body_r = svf_tick(&s->s1r, nr, s->ctrl_f1, 0.7f);
    float hiss_l = svf_tick(&s->s2l, nl, s->ctrl_f2, 0.8f);
    float hiss_r = svf_tick(&s->s2r, nr, s->ctrl_f2, 0.8f);
    /* Keep the spray below ~5 kHz; small speakers make it harsh. */
    s->lp2_l += 0.48f * (hiss_l - s->lp2_l); s->lp2_r += 0.48f * (hiss_r - s->lp2_r);
    s->lp1_l += 0.48f * (s->lp2_l - s->lp1_l); s->lp1_r += 0.48f * (s->lp2_r - s->lp1_r);
    hiss_l = s->lp1_l; hiss_r = s->lp1_r;
    float flow = 0.070f * s->mod;
    *l = flow * body_l + 0.014f * s->mod2 * hiss_l;
    *r = flow * body_r + 0.014f * s->mod2 * hiss_r;
    grains_tick(s, l, r);
    /* Bird: a whistled syllable with a sine-squared envelope and optional trill. */
    grain *g = &s->bird;
    if (g->life > 0) {
        float x = sine32(g->ph);
        g->ph += g->inc;
        g->inc = (uint32_t)(g->inc * g->glide);
        g->env += 1.0f;                           /* env counts samples here */
        float pos = g->env / (g->env + g->life);
        float w = sinf(3.14159265f * pos);
        w *= w;
        if (s->bird_trill > 0) {
            s->bird_trill_ph += s->bird_trill / RATE;
            if (s->bird_trill_ph >= 1) s->bird_trill_ph -= 1;
            w *= 0.55f + 0.45f * sinf(6.2831853f * s->bird_trill_ph);
        }
        g->life--;
        /* Distance: soften the top end and send more to the reverb than direct. */
        svf_tick(&s->bird_lp, x * w, BIRD_LP, 1.2f);
        float y = s->bird_lp.lp;
        *l += y * g->gl * 0.055f; *r += y * g->gr * 0.055f;
        s->send_l += y * g->gl * 0.06f; s->send_r += y * g->gr * 0.06f;
    }
}

/* -------------------------------------------------------------- ocean */
/* Wave level: a slow swell, a quick break, then a long receding wash. */
static float wave_env(const wave *w, float *foam) {
    float t = w->t, b = w->build;
    *foam = 0;
    if (t < b) { float x = t / b; return 0.12f + 0.33f * x * x * x; }
    float c = t - b;
    if (c < 0.7f) { float x = c / 0.7f; x = x * x * (3 - 2 * x); return 0.45f + 0.55f * x; }
    c -= 0.7f;
    *foam = c < 0.6f ? c / 0.6f : expf(-(c - 0.6f) / 2.8f);
    if (c < 0.5f) return 1.0f;               /* the break holds briefly */
    return 0.08f + 0.92f * expf(-(c - 0.5f) / 2.2f);
}
static void wave_start(ambient_synth *s, int first) {
    wave *w = &s->waves[s->next_wave];
    s->next_wave = (s->next_wave + 1) % WAVES;
    w->active = 1;
    w->t = 0;
    w->period = first ? 9.5f : range(s, 8.0f, 13.5f);
    w->build = w->period * range(s, 0.40f, 0.52f);
    w->intensity = first ? 0.9f : range(s, 0.55f, 1.0f);
    w->pan = range(s, 0.3f, 0.7f);
    w->e = wave_env(w, &w->foam) * w->intensity;
    w->f = svf_f(300 + 2900 * powf(w->e, 1.6f));
}
static void ocean_control(ambient_synth *s) {
    float dt = (float)CTRL / RATE;
    wave *newest = &s->waves[(s->next_wave + WAVES - 1) % WAVES];
    if (newest->t >= newest->period) wave_start(s, 0);
    for (int i = 0; i < WAVES; i++) {
        wave *w = &s->waves[i];
        if (!w->active) continue;
        w->t += dt;
        if (w->t > w->period + 9) { w->active = 0; continue; }
        w->e = wave_env(w, &w->foam) * w->intensity;
        /* The water brightens as the wave rises and breaks. */
        w->f = svf_f(300 + 2900 * powf(w->e, 1.6f));
    }
    wander(s, &s->mod, &s->mod_target, 0.7f, 1.0f, 0.002f);
}
static void ocean_sample(ambient_synth *s, float *l, float *r) {
    float wl = white(s), wr = white(s), wc = white(s);
    float pl = pink(s->pink_l, 0.6f * wl + 0.4f * wc), pr = pink(s->pink_r, 0.6f * wr + 0.4f * wc);
    /* Distant surf bed so the shore is never silent. */
    s->lp1_l += 0.12f * (pl - s->lp1_l); s->lp1_r += 0.12f * (pr - s->lp1_r);
    s->lp2_l += 0.004f * (s->lp1_l - s->lp2_l); s->lp2_r += 0.004f * (s->lp1_r - s->lp2_r);
    *l = 0.075f * s->mod * (s->lp1_l - s->lp2_l); *r = 0.075f * s->mod * (s->lp1_r - s->lp2_r);
    /* Brown rumble for headphones, following the waves. */
    s->brown_l = 0.995f * s->brown_l + 0.02f * wl;
    s->brown_r = 0.995f * s->brown_r + 0.02f * wr;
    float rumble = 0;
    for (int i = 0; i < WAVES; i++) {
        wave *w = &s->waves[i];
        if (!w->active) continue;
        float foam = w->foam, e = w->e, f = w->f;
        rumble += e;
        svf_tick(&w->fl, pl, f, 0.9f);
        svf_tick(&w->fr, pr, f, 0.9f);
        float gl = 1.15f - 0.3f * w->pan, gr = 0.85f + 0.3f * w->pan;
        float body = 0.55f * e;
        float bl = w->fl.bp + 0.35f * w->fl.lp, br = w->fr.bp + 0.35f * w->fr.lp;
        *l += body * gl * bl; *r += body * gr * br;
        /* Foam: fizzing high noise in random bursts as the wash recedes. */
        if (foam > 0.01f) {
            /* Bursty amplitude: smoothed fourth power of noise. */
            float cl = wc * wc, cr = wr * wl;
            w->foam_l += 0.004f * (cl * cl * 5.0f - w->foam_l);
            w->foam_r += 0.004f * (cr * cr * 5.0f - w->foam_r);
            float hl = svf_tick(&s->s2l, wl - s->hp_in_l, FOAM_F, 0.8f);
            float hr = svf_tick(&s->s2r, wr - s->hp_in_r, FOAM_F, 0.8f);
            float fizz = 0.035f * foam * w->intensity;
            *l += fizz * gl * hl * w->foam_l * 2.0f;
            *r += fizz * gr * hr * w->foam_r * 2.0f;
        }
    }
    s->hp_in_l = wl; s->hp_in_r = wr;
    *l += 0.04f * rumble * s->brown_l; *r += 0.04f * rumble * s->brown_r;
}

/* ---------------------------------------------------------------- rain */
static void rain_control(ambient_synth *s) {
    wander(s, &s->mod, &s->mod_target, 0.6f, 1.0f, 0.003f);
    float per_block = 55.0f * s->mod * CTRL / RATE;
    while (unit(s) < per_block) {
        per_block -= 1.0f;
        float a = unit(s);
        grain_start(s, grain_slot(s), range(s, 2200, 6500), range(s, 0.85f, 1.0f),
                    range(s, 0.003f, 0.010f), 0.012f + 0.060f * a * a * a, range(s, 0.05f, 0.95f));
    }
    if (--s->plink_wait <= 0) {     /* heavier drops into a puddle */
        grain_start(s, grain_slot(s), range(s, 900, 1800), range(s, 1.3f, 1.8f),
                    range(s, 0.025f, 0.05f), range(s, 0.025f, 0.06f), range(s, 0.2f, 0.8f));
        s->plink_wait = (int)(range(s, 0.3f, 2.0f) * RATE / CTRL);
    }
}
static void rain_sample(ambient_synth *s, float *l, float *r) {
    float wl = white(s), wr = white(s);
    /* Hiss: high-passed, then gently low-passed white noise. */
    float hl = wl - s->hp_in_l, hr = wr - s->hp_in_r;
    s->hp_in_l = wl; s->hp_in_r = wr;
    s->lp2_l += 0.30f * (hl - s->lp2_l); s->lp2_r += 0.30f * (hr - s->lp2_r);
    /* Patter on surfaces: pink noise around 1-2 kHz. */
    float pl = pink(s->pink_l, wl), pr = pink(s->pink_r, wr);
    float body_l = svf_tick(&s->s1l, pl, svf_f(1400), 1.2f);
    float body_r = svf_tick(&s->s1r, pr, svf_f(1400), 1.2f);
    float m = s->mod;
    *l += m * (0.055f * s->lp2_l + 0.110f * body_l);
    *r += m * (0.055f * s->lp2_r + 0.110f * body_r);
    grains_tick(s, l, r);
}

/* ------------------------------------------------------------- shimmer */
static void space_sample(ambient_synth *s, float *l, float *r) {
    float wl = white(s), wr = white(s);
    float a = svf_tick(&s->s1l, wl, s->ctrl_f1, 0.25f);
    float b = svf_tick(&s->s1r, wr, s->ctrl_f1 * 1.07f, 0.25f);
    float lvl = 0.006f * s->mod;
    s->send_l += a * lvl * 3; s->send_r += b * lvl * 3;
    *l += a * lvl; *r += b * lvl;
}

/* --------------------------------------------------------------- output */
#define WOW_INC 40265u          /* 0.45 Hz as a 32-bit phase increment */
#define FLUTTER_INC 563714u     /* 6.3 Hz */
/* Cheap tanh-like curve for the tape loop (exact enough below |x| = 3). */
static inline float saturate(float x) {
    if (x > 3) x = 3; else if (x < -3) x = -3;
    return x * (27 + x * x) / (27 + 9 * x * x);
}
/* Linear below 0.6, then a smooth knee that never reaches 1. */
static inline float limit(float x) {
    float a = fabsf(x);
    if (a <= 0.6f) return x;
    float y = 0.6f + 0.38f * tanhf((a - 0.6f) / 0.38f);
    return x < 0 ? -y : y;
}

ambient_synth *ambient_open_seeded(int preset, uint32_t seed) {
    if (!ambient_valid_id(preset)) return NULL;
    pthread_once(&table_once, init_table);
    ambient_synth *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    /* Synthesis profiles retain their internal numbering. Public IDs follow
     * the alphabetical picker and are used by playlists and the decoder. */
    static const int profiles[AMBIENT_PRESETS]={1,9,3,6,10,4,7,0,2,5};
    s->preset = preset = profiles[preset];
    s->rng = seed ? seed : 0x9e3779b9u;
    s->chord = (int)(rnd(s)%4);
    s->chord_step = (rnd(s)&1) ? 1 : -1;
    s->tempo_scale = range(s,0.86f,1.14f);
    s->mod = s->mod_target = s->mod2 = s->mod2_target = 0.8f;
    s->burst = 1;
    if (preset < 8) {
        s->def = &PRESETS[preset];
        reverb_init(&s->rv, s->def->rv_t60, s->def->rv_damp);
        s->until_chord = 1;
        s->until_beat = (int)(range(s,0.7f,2.1f) * RATE / CTRL);
        s->rest_beats = 1;
    } else if (preset == 9) {
        reverb_init(&s->rv, 1.3f, 5000);
        s->bird_wait = (int)(3.0f * RATE / CTRL);
    } else {
        reverb_init(&s->rv, 1.6f, 3000);
        wave_start(s, 1);
    }
    s->ctrl_f1 = svf_f(3500);
    s->plink_wait = 1;
    return s;
}

/* Prefer the OS random source. Mix clocks, process ID and a counter if it
 * is unavailable during early boot. No wall-clock date is required. */
static uint32_t session_seed(void) {
    static uint32_t counter;
    uint32_t seed=0;
    int fd=open("/dev/urandom",O_RDONLY|O_CLOEXEC);
    if(fd>=0) {
        if(read(fd,&seed,sizeof seed)!=(ssize_t)sizeof seed)seed=0;
        close(fd);
    }
    struct timespec ts={0,0};
    clock_gettime(CLOCK_MONOTONIC,&ts);
    seed^=(uint32_t)ts.tv_sec^(uint32_t)ts.tv_nsec^(uint32_t)getpid();
    seed^=__atomic_add_fetch(&counter,0x9e3779b9u,__ATOMIC_RELAXED);
    seed^=seed>>16;seed*=0x7feb352du;seed^=seed>>15;
    seed*=0x846ca68bu;seed^=seed>>16;
    return seed ? seed : 1;
}
ambient_synth *ambient_open(int preset) {
    return ambient_open_seeded(preset,session_seed());
}

int ambient_read(ambient_synth *s, float *out, int frames) {
    if (!s || !out || frames <= 0) return 0;
    const int p = s->preset;
    const preset_def *d = s->def;
    float rv_mix = d ? d->rv_mix : (p == 9 ? 0.10f : 0.12f);
    float echo_mix = d ? d->echo_mix : 0;
    float gain = d ? d->gain : (p == 9 ? 5.2f : 2.5f);
    for (int n = 0; n < frames; n++) {
        if (s->ctrl-- <= 0) {
            s->ctrl = CTRL - 1;
            if (d) music_control(s);
            if (p == 9) forest_control(s);
            else if (p == 10) ocean_control(s);
            else if (p == 6) rain_control(s);
            else if (p == 4) {
                wander(s, &s->mod, &s->mod_target, 0.2f, 1.0f, 0.002f);
                wander(s, &s->mod2, &s->mod2_target, 2500, 5000, 0.002f);
                s->ctrl_f1 = svf_f(s->mod2);
            }
        }
        float l = 0, r = 0;
        s->send_l = s->send_r = 0;
        if (d) voices_tick(s, &l, &r);
        if (p == 9) forest_sample(s, &l, &r);
        else if (p == 10) ocean_sample(s, &l, &r);
        else if (p == 6) rain_sample(s, &l, &r);
        else if (p == 4) space_sample(s, &l, &r);
        /* Tape echo: modulated ping-pong delay, darkened and thinned each pass. */
        if (echo_mix > 0) {
            s->wow_ph += WOW_INC; s->flutter_ph += FLUTTER_INC;
            float dly = 0.36f * RATE + 90.0f * sine32(s->wow_ph) + 6.0f * sine32(s->flutter_ph);
            float rp = (float)s->echo_pos - dly;
            while (rp < 0) rp += ECHO_LEN;
            int i0 = (int)rp, i1 = (i0 + 1) & (ECHO_LEN - 1);
            float fr = rp - i0;
            float el = s->echo[i0][0] + (s->echo[i1][0] - s->echo[i0][0]) * fr;
            float er = s->echo[i0][1] + (s->echo[i1][1] - s->echo[i0][1]) * fr;
            s->echo_lp_l += 0.30f * (el - s->echo_lp_l); s->echo_lp_r += 0.30f * (er - s->echo_lp_r);
            s->echo_hp_l += 0.02f * (s->echo_lp_l - s->echo_hp_l);
            s->echo_hp_r += 0.02f * (s->echo_lp_r - s->echo_hp_r);
            float fl = s->echo_lp_l - s->echo_hp_l, fr2 = s->echo_lp_r - s->echo_hp_r;
            /* Ping-pong: each side feeds the other, with mild tape saturation. */
            s->echo[s->echo_pos][0] = saturate(l + 0.48f * fr2);
            s->echo[s->echo_pos][1] = saturate(r + 0.48f * fl);
            s->echo_pos = (s->echo_pos + 1) & (ECHO_LEN - 1);
            l += echo_mix * fl; r += echo_mix * fr2;
        }
        float rl, rr;
        reverb_tick(&s->rv, l * 0.5f + s->send_l, r * 0.5f + s->send_r, &rl, &rr);
        l += rv_mix * rl; r += rv_mix * rr;
        /* DC blocker, level match and soft limiting. */
        float yl = l - s->dc_in_l + 0.9985f * s->dc_l, yr = r - s->dc_in_r + 0.9985f * s->dc_r;
        s->dc_in_l = l; s->dc_in_r = r; s->dc_l = yl; s->dc_r = yr;
        out[n * 2] = limit(yl * gain);
        out[n * 2 + 1] = limit(yr * gain);
    }
    return frames;
}

void ambient_close(ambient_synth *s) { free(s); }
