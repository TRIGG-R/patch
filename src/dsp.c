/* Signals: audio -1..1, pitch in octaves (1.0 = one octave up), gates 0 / 1.
   Every sample, modules run sources first; in a feedback loop the cable carries the previous sample. */
#include "dsp.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TAU 6.2831853f

const Type TYPES[M_COUNT] = {
  [M_OUT]    = {"OUTPUT", "1-2: speaker. With an Outbox 8: jacks 1 to 8", 8, 0, 1, {"1  L", "2  R", "3", "4", "5", "6", "7", "8"}, {0}, {"VOLUME"}, {0.7f}, {0}},
  [M_OSC]    = {"VCO", "classic oscillator: sine, triangle, saw, pulse", 2, 1, 5, {"PITCH", "FM"}, {"OUT"}, {"NOTE", "WAVE", "FINE", "FM AMT", "WIDTH"}, {0.4f, 0.0f, 0.5f, 0.3f, 0.5f}, {61, 4, 0, 0, 0}},
  [M_LFO]    = {"LFO", "slow wave that moves other knobs", 0, 1, 3, {0}, {"OUT"}, {"RATE", "SHAPE", "DEPTH"}, {0.35f, 0.0f, 0.5f}, {0, 4, 0}},
  [M_NOISE]  = {"NOISE", "hiss, wind, percussion", 0, 1, 1, {0}, {"OUT"}, {"COLOR"}, {1.0f}, {0}},
  [M_FILTER] = {"VCF", "clean filter: low, band, high, notch", 2, 1, 4, {"IN", "CUT"}, {"OUT"}, {"CUTOFF", "RESO", "MODE", "CUT AMT"}, {0.55f, 0.3f, 0.0f, 0.6f}, {0, 0, 4, 0}},
  [M_VCA]    = {"VCA", "volume driven by a signal", 2, 1, 1, {"IN", "CV"}, {"OUT"}, {"GAIN"}, {0.8f}, {0}},
  [M_ENV]    = {"ENV", "shape of a note, started by a gate", 1, 1, 2, {"GATE"}, {"OUT"}, {"ATTACK", "DECAY"}, {0.05f, 0.6f}, {0, 0}},
  [M_CLOCK]  = {"CLOCK", "steady pulses (tempo)", 0, 1, 3, {0}, {"GATE"}, {"BPM", "DIV", "SYNC"}, {0.12f, 0.6f, 0}, {1001, 6, 2}},
  [M_SEQ]    = {"SEQ", "8 step melody, needs a CLOCK", 1, 2, 9, {"CLOCK"}, {"PITCH", "GATE"},
                {"STEP 1", "STEP 2", "STEP 3", "STEP 4", "STEP 5", "STEP 6", "STEP 7", "STEP 8", "SCALE"},
                {0.0f, 0.1667f, 0.2917f, 0.1667f, 0.375f, 0.0f, 0.2083f, 0.5f, 0.25f}, {25, 25, 25, 25, 25, 25, 25, 25, 5}},
  [M_BUTTON] = {"BUTTON", "gate while you hold R2", 0, 1, 0, {0}, {"GATE"}, {0}, {0}, {0}},
  [M_RANDOM] = {"RANDOM", "new random value on each gate", 1, 1, 2, {"GATE"}, {"OUT"}, {"RANGE", "GLIDE"}, {0.5f, 0.0f}, {0, 0}},
  [M_MIXER]  = {"MIXER", "adds 2 to 8 signals, with an effect send and return", 10, 3, 18, {"1", "2", "3", "4", "5", "6", "7", "8", "RET L", "RET R"}, {"OUT L", "SEND", "OUT R"},
                {"LVL1", "LVL2", "LVL3", "LVL4", "LVL5", "LVL6", "LVL7", "LVL8", "INPUTS",
                 "SND1", "SND2", "SND3", "SND4", "SND5", "SND6", "SND7", "SND8", "RETURN LEVEL"},
                {0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 1 / 6.0f, 0, 0, 0, 0, 0, 0, 0, 0, 0.7f}, {0, 0, 0, 0, 0, 0, 0, 0, 7}},
  [M_DELAY]  = {"DELAY", "stereo ping-pong echo", 2, 2, 3, {"IN", "TIME"}, {"OUT L", "OUT R"}, {"TIME", "FEEDBK", "MIX"}, {0.45f, 0.45f, 0.4f}, {0, 0, 0}},
  [M_FOLD]   = {"FOLD", "wave folder: adds harmonics", 2, 1, 1, {"IN", "CV"}, {"OUT"}, {"DRIVE"}, {0.3f}, {0}},
  [M_SUPER]  = {"SUPERSAW", "seven detuned saws, wide and thick", 1, 1, 3, {"PITCH"}, {"OUT"}, {"NOTE", "DETUNE", "SPREAD"}, {0.4f, 0.35f, 0.7f}, {61, 0, 0}},
  [M_FM]     = {"FM VCO", "two sines: bells, metal, electric piano", 2, 1, 3, {"PITCH", "INDEX"}, {"OUT"}, {"NOTE", "RATIO", "INDEX"}, {0.4f, 0.333f, 0.3f}, {61, 7, 0}},
  [M_PLUCK]  = {"PLUCK", "plucked string, struck by a gate", 2, 1, 3, {"PITCH", "GATE"}, {"OUT"}, {"NOTE", "DECAY", "BRIGHT"}, {0.4f, 0.7f, 0.6f}, {61, 0, 0}},
  [M_LADDER] = {"LADDER", "fat 24 dB low-pass, sings when pushed", 2, 1, 4, {"IN", "CUT"}, {"OUT"}, {"CUTOFF", "RESO", "DRIVE", "CUT AMT"}, {0.5f, 0.5f, 0.2f, 0.6f}, {0, 0, 0, 0}},
  [M_VOWEL]  = {"VOWEL", "formant filter: A E I O U", 2, 1, 2, {"IN", "MOD"}, {"OUT"}, {"VOWEL", "SHARP"}, {0.0f, 0.6f}, {0, 0}},
  [M_COMB]   = {"COMB", "tuned short echo: flutes, metal", 2, 1, 2, {"IN", "PITCH"}, {"OUT"}, {"NOTE", "FEEDBK"}, {0.4f, 0.7f}, {61, 0}},
  [M_SAMPLER] = {"SAMPLER", "records the mic (or IN) and plays it back", 4, 1, 5, {"GATE", "PITCH", "IN", "REC"}, {"OUT"},
                 {"REC", "TUNE", "START", "LENGTH", "MODE"}, {0.0f, 0.5f, 0.0f, 1.0f, 0.0f}, {2, 49, 0, 0, 3}},
  [M_SEQ16]  = {"SEQ 16", "16 step melody, needs a CLOCK", 1, 2, 17, {"CLOCK"}, {"PITCH", "GATE"},
                {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "SCALE"},
                {0.0f, 0.1667f, 0.2917f, 0.5f, 0.2917f, 0.1667f, 0.375f, 0.2917f, 0.0f, 0.2083f, 0.375f, 0.5f, 0.4583f, 0.375f, 0.2917f, 0.0833f, 0.25f},
                {25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 5}},
  [M_TURING] = {"RANDOM SEQ", "invents a loop and slowly changes it", 1, 2, 5, {"CLOCK"}, {"PITCH", "GATE"},
                {"CHANGE", "LENGTH", "RANGE", "DENSITY", "SCALE"}, {0.1f, 0.4286f, 0.45f, 0.75f, 0.75f}, {0, 15, 0, 0, 5}},
  [M_SPIN]   = {"SPINNER", "balls fall in a turning shape, each bounce plays", 0, 2, 5, {0}, {"PITCH", "GATE"},
                {"SPIN", "SIDES", "BALLS", "GRAVITY", "SCALE"}, {0.7f, 0.6f, 0.4f, 0.5f, 0.75f}, {0, 6, NBALL, 0, 5}},
  [M_MIDIIN]  = {"MIDI IN", "notes and controllers from a keyboard", 0, 4, 2, {0}, {"PITCH", "GATE", "VEL", "CC"}, {"CHANNEL", "CC NUM"}, {0, 1 / 127.0f}, {17, 128}},
  [M_MIDIOUT] = {"MIDI OUT", "plays external instruments", 3, 0, 3, {"PITCH", "GATE", "CC"}, {0}, {"CHANNEL", "VELOCITY", "CC NUM"}, {0, 0.8f, 74 / 127.0f}, {16, 0, 128}},
  [M_SCOPE]   = {"SCOPE", "shows the signal that goes through it", 1, 1, 2, {"IN"}, {"THRU"}, {"TIME", "ZOOM"}, {0.3f, 0}, {0, 0}},
  [M_DRUMS]   = {"DRUMS", "kick, snare and hat on 16 steps", 4, 4, 52, {"CLOCK", "TR KICK", "TR SNR", "TR HAT"}, {"MIX", "KICK", "SNARE", "HAT"}, {[48] = "LEVEL", "TUN", "TUN", "TUN"},
                 {[0] = 1, [4] = 1, [8] = 1, [12] = 1, [20] = 1, [28] = 1, [34] = 1, [38] = 1, [42] = 1, [46] = 1, [48] = 0.8f, 0.5f, 0.5f, 0.5f}, {[0 ... 47] = 2, [49 ... 51] = 25}},
};

Node N[MAXN];
/* ---- MIDI state ---- */
#define HELD 32
static struct { uint8_t note, ch, vel; unsigned id; } held_notes[HELD];
static int nheld, transport = 1, mticks = -1;
static unsigned note_id;
static uint8_t cc_in[17][128];                          /* [16] = any channel */
#define MQ 256
static uint8_t mq[MQ][3];
static volatile unsigned mq_w, mq_r;
unsigned midi_count;
static void midi_send(int st, int d1, int d2) {
  if (mq_w - mq_r >= MQ) return;
  uint8_t *q = mq[mq_w % MQ]; q[0] = st; q[1] = d1; q[2] = d2; mq_w++; midi_count++;
}
int midi_out_pop(unsigned char msg[3]) { if (mq_r == mq_w) return 0; memcpy(msg, mq[mq_r % MQ], 3); mq_r++; return 1; }
static void note_release(int note, int ch) {
  int k = 0; for (int i = 0; i < nheld; i++) if (held_notes[i].note != note || held_notes[i].ch != ch) held_notes[k++] = held_notes[i];
  nheld = k;
}
void midi_event(int st, int d1, int d2) {
  midi_count++;
  if (st == 0xF8) { if (transport) mticks = (mticks + 1) % (24 * 64); return; }
  if (st == 0xFA) { transport = 1; mticks = -1; return; }
  if (st == 0xFB) { transport = 1; return; }
  if (st == 0xFC) { transport = 0; return; }
  int type = st & 0xF0, ch = st & 15;
  d1 &= 127; d2 &= 127;
  if (type == 0x90 && d2) {
    note_release(d1, ch);
    if (nheld == HELD) { memmove(held_notes, held_notes + 1, (HELD - 1) * sizeof held_notes[0]); nheld--; }
    held_notes[nheld].note = d1; held_notes[nheld].ch = ch; held_notes[nheld].vel = d2; held_notes[nheld].id = ++note_id; nheld++;
  } else if (type == 0x80 || type == 0x90) note_release(d1, ch);
  else if (type == 0xB0) { if (d1 == 123 || d1 == 120) nheld = 0; cc_in[ch][d1] = cc_in[16][d1] = d2; }
}
static void note_off(Node *n) { if (n->type == M_MIDIOUT && n->i) { midi_send(0x80 | (int)n->s[1], (int)n->s[0], 0); n->i = 0; } }
void midi_all_off(void) { for (int i = 0; i < MAXN; i++) if (N[i].used) note_off(&N[i]); }
int button_gate, mute_all;
unsigned wave_fast, wave_slow;
float peak;

static int order[MAXN], norder;
static unsigned wave_tick;
#define RING 16384
static float ring[RING], mic_now;
static volatile unsigned ring_w, ring_r;
static int mic_have;
void mic_push(const float *x, int n) { for (int i = 0; i < n; i++) { if (ring_w - ring_r >= RING) return; ring[ring_w % RING] = x[i]; ring_w++; } }
static float stab[4097];
static uint32_t rs = 22222;
static inline float noise(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (int32_t)rs * (1.0f / 2147483648.0f); }
static inline float fsin(double ph) { ph -= floor(ph); float x = (float)ph * 4096.0f; int i = (int)x; return stab[i] + (stab[i + 1] - stab[i]) * (x - i); }
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

/* ---- knob meanings (shared with the display) ---- */
static float osc_note(float k) { return 24 + roundf(k * 60); }
static float lfo_hz(float k) { return 0.03f * powf(1000.0f, k); }
static float cut_hz(float k) { return 30.0f * powf(500.0f, k); }
static float env_s(float k) { return 0.002f * powf(2000.0f, k); }
static float bpm_of(float k) { return roundf(k * 1000); }
float scope_seconds(float k) { return 0.003f * powf(600.0f, k); }       /* 3 ms to 1.8 s */
static float dly_s(float k) { return 0.01f * powf(150.0f, k); }
static const float ratios[7] = {0.5f, 1, 2, 3, 4, 5, 7};
static const int divs[6] = {1, 2, 3, 4, 6, 8};
static int pick(float k, int n) { int i = (int)roundf(k * (n - 1)); return i < 0 ? 0 : i >= n ? n - 1 : i; }
static const char *scn[5] = {"CHROM", "MAJOR", "MINOR", "PENTA", "PHRYG"};
static const int scl[5] = {0xFFF, 0xAB5, 0x5AD, 0x4A9, 0x5AB};
int node_nin(const Node *n) { return n->type == M_MIXER ? 2 + pick(n->k[8], 7) : TYPES[n->type].nin; }   /* MIXER: channels, RETURN apart */
int spin_sides(const Node *n) { return 3 + pick(n->k[1], 6); }
int spin_balls(const Node *n) { return 1 + pick(n->k[2], NBALL); }
int turing_len(const Node *n) { return 2 + pick(n->k[1], 15); }
static int degree(int d, int sc) {                    /* d-th note of the scale, in semitones */
  int s = 0; while (d > 0) { s++; if (scl[sc] >> (s % 12) & 1) d--; }
  return s;
}
static int quant(int semi, int sc) { while (semi > 0 && !(scl[sc] >> (semi % 12) & 1)) semi--; return semi; }
static const char *note_nm[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

void knob_text(int t, int k, float v, char *b, int n) {
  static const char *wv[4] = {"SINE", "TRI", "SAW", "SQUARE"}, *md[4] = {"LOW", "BAND", "HIGH", "NOTCH"}, *sh[4] = {"SINE", "TRI", "RAMP", "SQUARE"};
  if ((t == M_OSC || t == M_SUPER || t == M_FM || t == M_PLUCK || t == M_COMB) && k == 0) { int m = (int)osc_note(v); snprintf(b, n, "%s%d", note_nm[m % 12], m / 12 - 1); }
  else if (t == M_OSC && k == 1) snprintf(b, n, "%s", wv[pick(v, 4)]);
  else if (t == M_OSC && k == 2) snprintf(b, n, "%+.0f ct", (v - 0.5f) * 100);
  else if (t == M_LFO && k == 0) snprintf(b, n, "%.2f Hz", lfo_hz(v));
  else if (t == M_LFO && k == 1) snprintf(b, n, "%s", sh[pick(v, 4)]);
  else if (t == M_DRUMS && k > 48) snprintf(b, n, "%+.0f", (v - 0.5f) * 24);   /* semitones */
  else if (t == M_SAMPLER && k == 0) snprintf(b, n, "%s", v > 0.5f ? "ON" : "OFF");
  else if (t == M_SAMPLER && k == 1) snprintf(b, n, "%+d st", pick(v, 49) - 24);
  else if (t == M_SAMPLER && k == 4) { static const char *md2[3] = {"HIT", "LOOP", "HOLD"}; snprintf(b, n, "%s", md2[pick(v, 3)]); }
  else if (t == M_FM && k == 1) snprintf(b, n, "x%g", ratios[pick(v, 7)]);
  else if (t == M_VOWEL && k == 0) { static const char *vw[5] = {"A", "E", "I", "O", "U"}; snprintf(b, n, "%s", vw[pick(v, 5)]); }
  else if (t == M_LADDER && k == 0) snprintf(b, n, "%.0f Hz", cut_hz(v));
  else if (t == M_FILTER && k == 0) snprintf(b, n, "%.0f Hz", cut_hz(v));
  else if (t == M_FILTER && k == 2) snprintf(b, n, "%s", md[pick(v, 4)]);
  else if (t == M_ENV) { float s = env_s(v); if (s < 1) snprintf(b, n, "%.0f ms", s * 1000); else snprintf(b, n, "%.1f s", s); }
  else if (t == M_CLOCK && k == 0) snprintf(b, n, "%.0f", bpm_of(v));
  else if (t == M_CLOCK && k == 1) snprintf(b, n, "x%d", divs[pick(v, 6)]);
  else if (t == M_SEQ && k == 8) snprintf(b, n, "%s", scn[pick(v, 5)]);
  else if (t == M_MIXER && k == 8) snprintf(b, n, "%d", 2 + pick(v, 7));
  else if (t == M_CLOCK && k == 2) snprintf(b, n, "%s", v > 0.5f ? "MIDI" : "INT");
  else if (t == M_MIDIIN && k == 0) { int c = pick(v, 17); if (c) snprintf(b, n, "%d", c); else snprintf(b, n, "ALL"); }
  else if (t == M_MIDIOUT && k == 0) snprintf(b, n, "%d", 1 + pick(v, 16));
  else if ((t == M_MIDIIN && k == 1) || (t == M_MIDIOUT && k == 2)) snprintf(b, n, "%d", pick(v, 128));
  else if (t == M_SCOPE && k == 0) { float s = scope_seconds(v); if (s < 1) snprintf(b, n, "%.0f ms", s * 1000); else snprintf(b, n, "%.1f s", s); }
  else if (t == M_SCOPE) snprintf(b, n, "x%.1f", powf(8.0f, v));
  else if (t == M_SEQ) snprintf(b, n, "+%d", pick(v, 25));     /* semitones above the oscillator's note */
  else if ((t == M_SEQ16 && k == 16) || ((t == M_TURING || t == M_SPIN) && k == 4)) snprintf(b, n, "%s", scn[pick(v, 5)]);
  else if (t == M_SEQ16) snprintf(b, n, "+%d", pick(v, 25));
  else if (t == M_TURING && k == 1) snprintf(b, n, "%d", 2 + pick(v, 15));
  else if (t == M_SPIN && k == 0) snprintf(b, n, "%+.0f", (v - 0.5f) * 200);
  else if (t == M_SPIN && k == 1) snprintf(b, n, "%d", 3 + pick(v, 6));
  else if (t == M_SPIN && k == 2) snprintf(b, n, "%d", 1 + pick(v, NBALL));
  else if (t == M_DELAY && k == 0) snprintf(b, n, "%.0f ms", dly_s(v) * 1000);
  else snprintf(b, n, "%.0f", v * 100);
}

/* ---- graph ---- */
static void visit(int i, int *seen) {
  if (seen[i]) return;
  seen[i] = 1;
  for (int p = 0; p < TYPES[N[i].type].nin; p++) if (N[i].src[p] >= 0) visit(N[i].src[p], seen);
  order[norder++] = i;
}
static void sort(void) {
  int seen[MAXN] = {0}; norder = 0;
  for (int i = 0; i < MAXN; i++) if (N[i].used) visit(i, seen);
}
int node_add(int type, int x, int y) {
  for (int i = 0; i < MAXN; i++) {
    if (N[i].used) continue;
    float *buf = N[i].buf, *smp = N[i].smp;
    memset(&N[i], 0, sizeof N[i]);
    if (type == M_DELAY || type == M_PLUCK || type == M_COMB || type == M_SCOPE) { if (!buf) buf = malloc(2 * DLY * sizeof(float)); memset(buf, 0, 2 * DLY * sizeof(float)); }
    if (type == M_SAMPLER) { if (!smp) smp = calloc(SMAX, sizeof(float)); N[i].smp_dirty = 1; }
    N[i].smp = smp; N[i].buf = buf; for (int u = 0; u < 7; u++) N[i].uni[u] = u * 0.137f; N[i].used = 1; N[i].type = type; N[i].x = x; N[i].y = y;
    for (int k = 0; k < MAXK; k++) N[i].k[k] = N[i].sm[k] = TYPES[type].def[k];
    for (int p = 0; p < MAXIN; p++) N[i].src[p] = -1;
    for (int s = 0; s < 16; s++) N[i].reg[s] = noise() * 0.5f + 0.5f;
    for (int b = 0; b < NBALL; b++) { N[i].bx[b] = 0.45f * cosf(b * 2.4f); N[i].by[b] = 0.45f * sinf(b * 2.4f); N[i].vx[b] = 0.3f * cosf(b * 1.7f); N[i].vy[b] = 0; }
    sort();
    return i;
  }
  return -1;
}
void node_del(int i) {
  if (!N[i].used || N[i].type == M_OUT) return;
  note_off(&N[i]);
  N[i].used = 0;
  for (int j = 0; j < MAXN; j++) for (int p = 0; p < MAXIN; p++) if (N[j].src[p] == i) N[j].src[p] = -1;
  sort();
}
void cable(int src, int sport, int dst, int dport) { N[dst].src[dport] = src; N[dst].sport[dport] = sport; sort(); }
void uncable(int dst, int dport) { N[dst].src[dport] = -1; sort(); }
void patch_clear(void) {
  midi_all_off();
  for (int i = 0; i < MAXN; i++) N[i].used = 0;
  node_add(M_OUT, 740, 250);
}
void dsp_init(void) {
  for (int i = 0; i < 4097; i++) stab[i] = sinf(TAU * i / 4096.0f);
  patch_clear();
}

/* ---- file: "n slot type x y k0..k8" then "c src sport dst dport" ---- */
void patch_save(const char *path) {
  char tmp[512]; snprintf(tmp, sizeof tmp, "%s.tmp", path);
  FILE *f = fopen(tmp, "w"); if (!f) return;
  fprintf(f, "v 2\n");
  for (int i = 0; i < MAXN; i++) if (N[i].used) {
    char nm[16]; snprintf(nm, sizeof nm, "%s", TYPES[N[i].type].name);
    for (char *c = nm; *c; c++) if (*c == ' ') *c = '_';
    fprintf(f, "n %d %s %d %d", i, nm, N[i].x, N[i].y);
    for (int k = 0; k < MAXK; k++) fprintf(f, " %.4f", N[i].k[k]);
    fprintf(f, "\n");
  }
  for (int i = 0; i < MAXN; i++) if (N[i].used) for (int p = 0; p < TYPES[N[i].type].nin; p++)
    if (N[i].src[p] >= 0) fprintf(f, "c %d %d %d %d\n", N[i].src[p], N[i].sport[p], i, p);
  if (fclose(f) == 0) rename(tmp, path);
  for (int i = 0; i < MAXN; i++) {                            /* recordings live next to the patch */
    Node *n = &N[i];
    if (!n->used || n->type != M_SAMPLER || !n->smp_dirty || n->k[0] > 0.5f) continue;
    snprintf(tmp, sizeof tmp, "%s.s%d.raw", path, i);
    FILE *g = fopen(tmp, "wb"); if (!g) continue;
    size_t w = fwrite(n->smp, sizeof(float), n->smp_len, g);
    if (fclose(g) == 0 && w == (size_t)n->smp_len) n->smp_dirty = 0;
  }
}
int patch_load(const char *path) {
  FILE *f = fopen(path, "r"); if (!f) return 0;
  int map[MAXN]; for (int i = 0; i < MAXN; i++) map[i] = -1;
  for (int i = 0; i < MAXN; i++) N[i].used = 0;
  midi_all_off();
  char line[1024], name[16]; int has_out = 0, ver = 1;
  while (fgets(line, sizeof line, f)) {
    if (line[0] == 'v') sscanf(line + 1, "%d", &ver);
    else if (line[0] == 'n') {
      int s, x, y, used = 0; float k[MAXK];
      if (sscanf(line + 1, "%d %15s %d %d%n", &s, name, &x, &y, &used) != 4) continue;
      for (char *c = name; *c; c++) if (*c == '_') *c = ' ';
      int nk = 0; char *p = line + 1 + used, *end;
      while (nk < MAXK) { float v = strtof(p, &end); if (end == p) break; k[nk++] = v; p = end; }
      int t = 0; while (t < M_COUNT && strcmp(TYPES[t].name, name)) t++;
      if (t == M_COUNT || s < 0 || s >= MAXN || (t == M_OUT && has_out)) continue;
      int i = node_add(t, x, y); if (i < 0) break;
      for (int q = 0; q < nk; q++) N[i].k[q] = N[i].sm[q] = clampf(k[q], 0, 1);
      map[s] = i; has_out |= t == M_OUT;
      if (ver < 2 && t == M_CLOCK && nk) N[i].k[0] = N[i].sm[0] = (40 + roundf(clampf(k[0], 0, 1) * 200)) / 1000;
      if (t == M_SAMPLER) {
        char p[540]; snprintf(p, sizeof p, "%s.s%d.raw", path, s);
        FILE *g = fopen(p, "rb");
        if (g) { N[i].smp_len = (int)fread(N[i].smp, sizeof(float), SMAX, g); fclose(g); }
        N[i].k[0] = N[i].sm[0] = 0; N[i].smp_dirty = i != s;
      }
    } else if (line[0] == 'c') {
      int a, ap, b, bp;
      if (sscanf(line + 1, "%d %d %d %d", &a, &ap, &b, &bp) != 4) continue;
      if (a < 0 || a >= MAXN || b < 0 || b >= MAXN || map[a] < 0 || map[b] < 0) continue;
      if (ap < 0 || ap >= TYPES[N[map[a]].type].nout || bp < 0 || bp >= TYPES[N[map[b]].type].nin) continue;
      cable(map[a], ap, map[b], bp);
      Node *t = &N[map[b]]; if (t->type == M_MIXER && bp < 8 && bp >= node_nin(t)) t->k[8] = t->sm[8] = (bp - 1) / 6.0f;
    }
  }
  fclose(f);
  if (!has_out) node_add(M_OUT, 740, 250);
  return 1;
}

/* ---- sound ---- */
static inline float polyblep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1; }
  if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
  return 0;
}
static float in(const Node *n, int p, float dflt) { return n->src[p] >= 0 ? N[n->src[p]].out[n->sport[p]] : dflt; }
static float smp_read(const float *x, int len, double pos) {     /* 4 point Hermite: much cleaner than a straight line */
  int a = (int)pos; float f = (float)(pos - a);
#define AT(i) x[(i) < 0 ? 0 : (i) >= len ? len - 1 : (i)]
  float p0 = AT(a - 1), p1 = AT(a), p2 = AT(a + 1), p3 = AT(a + 2);
#undef AT
  return p1 + 0.5f * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0)));
}
static void mic_clean(Node *n) {          /* after a microphone take: no offset nor rumble (25 Hz), then brought up */
  float x1 = n->smp[0], y1 = 0, pk = 1e-4f;
  for (int i = 0; i < n->smp_len; i++) { float x = n->smp[i]; y1 = x - x1 + 0.9964f * y1; x1 = x; n->smp[i] = y1; if (fabsf(y1) > pk) pk = fabsf(y1); }
  float g = 0.9f / pk; if (g > 30) g = 30; for (int i = 0; i < n->smp_len; i++) n->smp[i] *= g;
}

static float note_hz(float semi) { return 440.0f * exp2f((semi - 69) / 12.0f); }
static float tap_buf(const Node *n, float len) {          /* len samples behind the write head */
  float rp = n->wp - len; while (rp < 0) rp += DLY;
  int i = (int)rp; float f = rp - i; i %= DLY; return n->buf[i] * (1 - f) + n->buf[(i + 1) % DLY] * f;
}

static float bus[NJACK];           /* what reaches each output jack */
static void step(Node *n) {
  for (int k = 0; k < TYPES[n->type].nk; k++) n->sm[k] += (n->k[k] - n->sm[k]) * 0.002f;
  switch (n->type) {
  case M_OUT: {
    float v = n->sm[0] * n->sm[0] * 1.6f;
    for (int c = 0; c < NJACK; c++) bus[c] = in(n, c, 0) * v;
  } break;
  case M_OSC: {
    float semi = osc_note(n->k[0]) + (n->sm[2] - 0.5f) + 12 * in(n, 0, 0);
    float hz = 440.0f * exp2f((semi - 69) / 12.0f);
    hz += in(n, 1, 0) * n->sm[3] * n->sm[3] * 4000;          /* linear FM */
    float dt = clampf(hz / SR, -0.45f, 0.45f);
    n->ph += dt; n->ph -= floor(n->ph);
    float t = (float)n->ph, a = clampf(fabsf(dt), 1e-5f, 0.45f), y;
    switch (pick(n->k[1], 4)) {
      case 0: y = fsin(t); break;
      case 1: y = 4 * fabsf(t - 0.5f) - 1; break;
      case 2: y = 2 * t - 1 - polyblep(t, a); break;
      default: { float w = 0.05f + 0.9f * n->sm[4]; y = (t < w ? 1 : -1) + polyblep(t, a) - polyblep(fmodf(t + 1 - w, 1), a) - (2 * w - 1); } break;
    }
    n->out[0] = y * 0.6f;
  } break;
  case M_LFO: {
    n->ph += lfo_hz(n->sm[0]) / SR; n->ph -= floor(n->ph);
    float t = (float)n->ph, y;
    switch (pick(n->k[1], 4)) { case 0: y = fsin(t); break; case 1: y = 4 * fabsf(t - 0.5f) - 1; break; case 2: y = 2 * t - 1; break; default: y = t < 0.5f ? 1 : -1; }
    n->out[0] = y * n->sm[2];
  } break;
  case M_NOISE: {
    float w = noise(); n->s[0] += 0.04f * (w - n->s[0]);
    n->out[0] = (n->s[0] * 3.0f * (1 - n->sm[0]) + w * n->sm[0]) * 0.6f;
  } break;
  case M_FILTER: {
    float fc = clampf(cut_hz(n->sm[0]) * exp2f(in(n, 1, 0) * n->sm[3] * 6), 20, 16000);
    float g = tanf(3.14159265f * fc / SR), kq = 2.0f - 1.96f * n->sm[1];
    float a1 = 1 / (1 + g * (g + kq)), a2 = g * a1, a3 = g * a2, x = in(n, 0, 0);
    float v3 = x - n->s[1], v1 = a1 * n->s[0] + a2 * v3, v2 = n->s[1] + a2 * n->s[0] + a3 * v3;
    n->s[0] = 2 * v1 - n->s[0]; n->s[1] = 2 * v2 - n->s[1];
    if (!isfinite(n->s[0] + n->s[1])) n->s[0] = n->s[1] = 0;
    int m = pick(n->k[2], 4);
    n->out[0] = clampf(m == 0 ? v2 : m == 1 ? v1 : m == 2 ? x - kq * v1 - v2 : x - kq * v1, -4, 4);
  } break;
  case M_VCA: {
    float cv = n->src[1] >= 0 ? clampf(in(n, 1, 0), 0, 1) : 1;
    n->out[0] = in(n, 0, 0) * cv * n->sm[0] * 1.25f;
  } break;
  case M_ENV: {
    int g = in(n, 0, 0) > 0.5f;
    if (g && !n->gate) n->i = 1;                              /* 1 = attack */
    n->gate = g;
    if (n->i == 1) { n->s[0] += 1.0f / (env_s(n->k[0]) * SR); if (n->s[0] >= 1) { n->s[0] = 1; n->i = 0; } }
    else n->s[0] *= expf(-4.6f / (env_s(n->k[1]) * SR));
    n->out[0] = n->s[0];
  } break;
  case M_CLOCK: {
    if (n->k[2] > 0.5f) { n->out[0] = transport && mticks >= 0 && (mticks * divs[pick(n->k[1], 6)]) % 24 < 12; break; }   /* follows MIDI clock */
    n->ph += bpm_of(n->k[0]) / 60.0 * divs[pick(n->k[1], 6)] / SR; n->ph -= floor(n->ph);
    n->out[0] = bpm_of(n->k[0]) > 0 && n->ph < 0.5 ? 1 : 0;      /* 0 BPM: stopped */
  } break;
  case M_SEQ: {
    int g = in(n, 0, 0) > 0.5f;
    if (g && !n->gate) { n->i = (n->i + 1) % 8; n->s[1] = 1; }
    n->gate = g;
    if (!n->s[1]) { n->out[0] = 0; n->out[1] = 0; break; }    /* silent until the first pulse */
    int st = (n->i + 7) % 8;                                  /* first pulse plays step 1 */
    n->out[0] = quant(pick(n->k[st], 25), pick(n->k[8], 5)) / 12.0f;
    n->out[1] = g;
  } break;
  case M_BUTTON: n->out[0] = button_gate; break;
  case M_RANDOM: {
    int g = in(n, 0, 0) > 0.5f;
    if (g && !n->gate) n->s[1] = noise() * n->sm[0];
    n->gate = g;
    n->s[0] += (n->s[1] - n->s[0]) * (1.0f - 0.9997f * powf(n->sm[1], 0.1f));
    n->out[0] = n->s[0];
  } break;
  case M_MIXER: {
    float y = 0, s = 0;
    for (int c = 0, nc = node_nin(n); c < nc; c++) { float v = in(n, c, 0) * n->sm[c]; y += v; s += v * n->sm[9 + c]; }   /* send is after the level */
    float rl = in(n, 8, 0), rr = n->src[9] >= 0 ? in(n, 9, 0) : rl;     /* one return alone feeds both sides */
    n->out[0] = clampf(y + rl * n->sm[17], -4, 4); n->out[1] = clampf(s, -4, 4); n->out[2] = clampf(y + rr * n->sm[17], -4, 4);
  } break;
  case M_DELAY: {
    float sec = clampf(dly_s(n->sm[0]) * exp2f(in(n, 1, 0)), 0.001f, 1.9f);
    n->s[0] += (sec * SR - n->s[0]) * 0.0008f;
    /* ping-pong on one line: the left echo is read after TIME, the right one after twice TIME */
    float e[2], x = in(n, 0, 0), fb = n->sm[1] * 0.98f;
    for (int t = 0; t < 2; t++) {
      float rp = n->wp - n->s[0] * (t + 1); while (rp < 0) rp += 2 * DLY;
      int i = (int)rp % (2 * DLY); float f = rp - floorf(rp);
      e[t] = n->buf[i] * (1 - f) + n->buf[(i + 1) % (2 * DLY)] * f;
    }
    n->buf[n->wp] = clampf(x + e[1] * fb * fb, -2, 2); n->wp = (n->wp + 1) % (2 * DLY);
    n->out[0] = x * (1 - n->sm[2] * 0.5f) + e[0] * n->sm[2];
    n->out[1] = x * (1 - n->sm[2] * 0.5f) + e[1] * fb * n->sm[2];
  } break;
  case M_FOLD: {
    float d = 1 + 8 * clampf(n->sm[0] + in(n, 1, 0), 0, 1);
    n->out[0] = fsin(in(n, 0, 0) * d * 0.25) * 0.7f;
  } break;
  case M_SUPER: {
    static const float spread[7] = {-1, -0.62f, -0.3f, 0, 0.27f, 0.6f, 0.98f};
    float hz = note_hz(osc_note(n->k[0]) + 12 * in(n, 0, 0)), det = n->sm[1] * n->sm[1] * 0.08f, y = 0;
    for (int u = 0; u < 7; u++) {
      float dt = clampf(hz * (1 + spread[u] * det) / SR, 1e-5f, 0.45f);
      n->uni[u] += dt; if (n->uni[u] >= 1) n->uni[u] -= 1;
      float t = n->uni[u];
      y += (2 * t - 1 - polyblep(t, dt)) * (u == 3 ? 1.0f : n->sm[2]);
    }
    n->out[0] = y * 0.6f / (1 + 2.0f * n->sm[2]);
  } break;
  case M_FM: {
    float hz = note_hz(osc_note(n->k[0]) + 12 * in(n, 0, 0));
    float idx = clampf(n->sm[2] + in(n, 1, 0), 0, 1) * 1.6f;          /* in cycles */
    n->ph += clampf(hz / SR, 0, 0.45f); n->ph -= floor(n->ph);
    n->ph2 += clampf(hz * ratios[pick(n->k[1], 7)] / SR, 0, 0.45f); n->ph2 -= floor(n->ph2);
    n->out[0] = fsin(n->ph + idx * fsin(n->ph2)) * 0.6f;
  } break;
  case M_PLUCK: {
    float len = clampf(SR / note_hz(osc_note(n->k[0]) + 12 * in(n, 0, 0)), 4, DLY - 4);
    int g = in(n, 1, 0) > 0.5f;
    if (g && !n->gate) n->i = (int)len;                       /* one period of noise is the pluck */
    n->gate = g;
    float y = tap_buf(n, len - 0.5f), bright = 0.15f + 0.85f * n->sm[2];
    n->s[0] += bright * (y - n->s[0]);
    float x = n->s[0] * powf(0.001f, len / (SR * (0.1f * powf(100.0f, n->sm[1]))));
    if (n->i > 0) { n->i--; n->s[1] += bright * (noise() - n->s[1]); x += n->s[1] * 0.7f; }
    n->buf[n->wp] = clampf(x, -2, 2); n->wp = (n->wp + 1) % DLY;
    n->out[0] = y;
  } break;
  case M_LADDER: {
    float fc = clampf(cut_hz(n->sm[0]) * exp2f(in(n, 1, 0) * n->sm[3] * 6), 20, 14000);
    float g = 1 - expf(-TAU * fc / (2 * SR)), res = n->sm[1] * 4.1f, drive = 1 + 5 * n->sm[2];
    float x = in(n, 0, 0) * drive + noise() * 1e-5f;
    for (int os = 0; os < 2; os++) {                          /* 2x oversampled */
      float u = tanhf(x - res * (n->s[3] - 0.5f * x / drive));
      for (int p = 0; p < 4; p++) { n->s[p] += g * (u - n->s[p]); u = n->s[p]; }
    }
    n->out[0] = n->s[3] * (1.0f / sqrtf(drive)) * 1.2f;
  } break;
  case M_VOWEL: {
    static const float F[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}};
    static const float amp[3] = {1.0f, 0.6f, 0.3f};
    float pos = clampf(n->sm[0] + in(n, 1, 0) * 0.5f, 0, 1) * 4; int a = (int)pos; if (a > 3) a = 3; float f = pos - a;
    float q = 4 + 16 * n->sm[1], x = in(n, 0, 0), y = 0;
    for (int j = 0; j < 3; j++) {
      float g = tanf(3.14159265f * (F[a][j] + (F[a + 1][j] - F[a][j]) * f) / SR), kq = 1 / q;
      float a1 = 1 / (1 + g * (g + kq)), a2 = g * a1, a3 = g * a2, *s = &n->s[j * 2];
      float v3 = x - s[1], v1 = a1 * s[0] + a2 * v3, v2 = s[1] + a2 * s[0] + a3 * v3;
      s[0] = 2 * v1 - s[0]; s[1] = 2 * v2 - s[1];
      y += v1 * kq * amp[j];
    }
    n->out[0] = clampf(y * (1.5f + n->sm[1] * 1.5f), -4, 4);
  } break;
  case M_COMB: {
    float len = clampf(SR / note_hz(osc_note(n->k[0]) + 12 * in(n, 1, 0)), 4, DLY - 4);
    float x = in(n, 0, 0), y = tap_buf(n, len);
    n->buf[n->wp] = clampf(x + y * n->sm[1] * 0.98f, -2, 2); n->wp = (n->wp + 1) % DLY;
    n->out[0] = (x + y) * 0.5f;
  } break;
  case M_SEQ16: {
    int g = in(n, 0, 0) > 0.5f;
    if (g && !n->gate) { n->i = (n->i + 1) % 16; n->s[1] = 1; }
    n->gate = g;
    if (!n->s[1]) { n->out[0] = 0; n->out[1] = 0; break; }
    n->out[0] = quant(pick(n->k[(n->i + 15) % 16], 25), pick(n->k[16], 5)) / 12.0f;
    n->out[1] = g;
  } break;
  case M_TURING: {
    int g = in(n, 0, 0) > 0.5f, len = turing_len(n);
    if (g && !n->gate) {
      n->i = (int)n->s[1] % len; n->s[1] = n->i + 1;           /* s[1] = next step */
      if (noise() * 0.5f + 0.5f < n->k[0] * n->k[0]) n->reg[n->i] = noise() * 0.5f + 0.5f;
    }
    n->gate = g;
    if (!n->s[1]) { n->out[0] = 0; n->out[1] = 0; break; }
    float v = n->reg[n->i], on = v * 7.31f - floorf(v * 7.31f);
    n->out[0] = quant((int)(v * n->k[2] * 36), pick(n->k[4], 5)) / 12.0f;
    n->out[1] = g && on <= n->k[3];
  } break;
  case M_SPIN: {
    if (++n->i >= 64) {                                        /* physics at about 690 Hz */
      n->i = 0;
      const float dt = 64.0f / SR, rad = 0.09f;
      int sides = spin_sides(n), balls = spin_balls(n);
      float om = (n->k[0] - 0.5f) * 6, grav = n->k[3] * 5, ap = cosf(3.14159265f / sides) - rad;
      n->th += om * dt; if (n->th > TAU) n->th -= TAU; if (n->th < 0) n->th += TAU;
      for (int b = 0; b < balls; b++) {
        n->vy[b] += grav * dt; n->bx[b] += n->vx[b] * dt; n->by[b] += n->vy[b] * dt;
        for (int e = 0; e < sides; e++) {
          float a = n->th + (e + 0.5f) * TAU / sides, nx = cosf(a), ny = sinf(a), over = n->bx[b] * nx + n->by[b] * ny - ap;
          if (over <= 0) continue;
          n->bx[b] -= over * nx; n->by[b] -= over * ny;
          float wx = -om * n->by[b], wy = om * n->bx[b], vn = (n->vx[b] - wx) * nx + (n->vy[b] - wy) * ny;
          if (vn <= 0) continue;
          float push = vn * 1.92f; if (vn > 0.25f && push < vn + 0.9f) push = vn + 0.9f;   /* keeps the balls lively */
          n->vx[b] -= push * nx; n->vy[b] -= push * ny;
          if (vn > 0.25f && n->hit < SR / 100) { n->hit = SR / 25; n->edge = e; }
        }
        float v2 = n->vx[b] * n->vx[b] + n->vy[b] * n->vy[b];
        if (v2 > 9) { float k = 3 / sqrtf(v2); n->vx[b] *= k; n->vy[b] *= k; }
      }
    }
    int sc = pick(n->k[4], 5);
    n->out[0] = degree(n->edge, sc) / 12.0f;
    n->out[1] = n->hit > SR / 200;                             /* a short gap retriggers envelopes */
    if (n->hit > 0) n->hit--;
  } break;
  case M_MIDIIN: {
    int want = pick(n->k[0], 17) - 1, last = -1;
    for (int i = nheld - 1; i >= 0; i--) if (want < 0 || held_notes[i].ch == want) { last = i; break; }
    if (last >= 0) {
      if ((unsigned)n->i != held_notes[last].id) {
        if (n->gate && held_notes[last].id > (unsigned)n->i) n->hit = SR / 200;   /* short gap: a new note retriggers envelopes */
        n->i = held_notes[last].id;
      }
      n->s[0] = (held_notes[last].note - 48) / 12.0f; n->s[1] = held_notes[last].vel / 127.0f;   /* C3 = VCO's own C3 */
    }
    n->gate = last >= 0;
    n->out[0] = n->s[0]; n->out[1] = n->gate && !n->hit; n->out[2] = n->s[1];
    n->out[3] = cc_in[want < 0 ? 16 : want][pick(n->k[1], 128)] / 127.0f;
    if (n->hit > 0) n->hit--;
  } break;
  case M_MIDIOUT: {
    int g = in(n, 1, 0) > 0.5f, ch = pick(n->k[0], 16);
    if (g && !n->gate) {
      note_off(n);
      int note = 48 + (int)lroundf(in(n, 0, 0) * 12); note = note < 0 ? 0 : note > 127 ? 127 : note;
      int vel = 1 + (int)(n->k[1] * 126);
      midi_send(0x90 | ch, note, vel); n->s[0] = note; n->s[1] = ch; n->i = 1;
    } else if (!g && n->gate) note_off(n);
    n->gate = g;
    if (n->src[2] >= 0 && ++n->hit >= SR / 100) {               /* CC at most 100 times a second, only when it moves */
      n->hit = 0; int v = (int)(clampf(in(n, 2, 0), 0, 1) * 127 + 0.5f);
      if (v + 1 != (int)n->s[2]) { midi_send(0xB0 | ch, pick(n->k[2], 128), v); n->s[2] = v + 1; }
    }
  } break;
  case M_DRUMS: {                  /* step in i; s: 1 running, 2 kick, 3 kick pitch, 4 snare, 5 hat, 6 last noise, 7 hat noise; uni: 1..3 trig inputs, 4 hat phase, 5 last slope */
    int hit = 0;
    if (n->src[0] >= 0) { int g = in(n, 0, 0) > 0.5f; hit = g && !n->gate; n->gate = g; }
    else if (n->src[1] < 0 && n->src[2] < 0 && n->src[3] < 0 && (n->uni[0] -= 1) <= 0) { n->uni[0] += SR * 60 / 120.0f / 4; hit = 1; }    /* no CLOCK: 120 BPM */
    if (hit) {
      int st = n->i & 15; n->i = (st + 1) & 15; n->s[1] = 1;
      if (n->k[st] > 0.5f) { n->s[2] = 1; n->s[3] = 1; n->ph = 0; }
      if (n->k[16 + st] > 0.5f) { n->s[4] = 1; n->ph2 = 0; }
      if (n->k[32 + st] > 0.5f) n->s[5] = 1;
    }
    for (int p = 1; p < 4; p++) {                                  /* a trig fires its part, whatever the grid says */
      int g = n->src[p] >= 0 && in(n, p, 0) > 0.5f, was = n->uni[p] > 0.5f; n->uni[p] = g;
      if (!g || was) continue;
      if (p == 1) { n->s[2] = 1; n->s[3] = 1; n->ph = 0; } else if (p == 2) { n->s[4] = 1; n->ph2 = 0; } else n->s[5] = 1;
    }
    float tk = exp2f((n->k[49] - 0.5f) * 2), ts = exp2f((n->k[50] - 0.5f) * 2), th = exp2f((n->k[51] - 0.5f) * 2);   /* one octave each way */
    float w = noise();
    n->uni[4] += th < 1 ? th : 1; if (n->uni[4] >= 1) { n->uni[4] -= 1; n->s[7] = w; }   /* HAT down: slower noise, darker */
    float slope = n->s[7] - n->s[6], hp = th > 1 ? slope - n->uni[5] * (th - 1) * 0.5f : slope;   /* HAT up: brighter */
    n->s[6] = n->s[7]; n->uni[5] = slope;
    n->ph += (45 + 120 * n->s[3]) * tk / SR; if (n->ph >= 1) n->ph -= 1;
    n->ph2 += 185.0f * ts / SR; if (n->ph2 >= 1) n->ph2 -= 1;
    float kick = sinf(6.2831853f * n->ph) * n->s[2], snare = (w * 0.6f + sinf(6.2831853f * n->ph2) * 0.5f) * n->s[4], hat = hp * 0.35f * n->s[5];
    n->s[2] *= 1 - 1.0f / (0.11f * SR); n->s[3] *= 1 - 1.0f / (0.025f * SR);
    n->s[4] *= 1 - 1.0f / (0.06f * SR); n->s[5] *= 1 - 1.0f / (0.018f * SR);
    float lv = n->sm[48];
    n->out[1] = kick * lv; n->out[2] = snare * lv; n->out[3] = hat * lv;
    n->out[0] = clampf((kick + snare * 0.8f + hat) * lv, -1.5f, 1.5f);
  } break;
  case M_SCOPE: n->out[0] = in(n, 0, 0); n->buf[n->wp] = n->out[0]; n->wp = (n->wp + 1) % DLY; break;
  case M_SAMPLER: {                /* s: 2 was recording, 3 declick tail, 4 last sample; uni[1]: REC jack */
    int r = n->src[3] >= 0 && in(n, 3, 0) > 0.5f, r0 = n->uni[1] > 0.5f; n->uni[1] = r;
    if (r != r0) n->k[0] = r;                                  /* the REC jack records for as long as it is high */
    int rec = n->k[0] > 0.5f, was = n->s[2] > 0.5f;
    if (rec && !was) { n->smp_len = 0; n->i = 0; n->smp_dirty = 1; }
    if (!rec && was && n->src[2] < 0 && n->smp_len) mic_clean(n);
    n->s[2] = rec;
    if (rec) {
      if (n->src[2] >= 0 || mic_have) n->smp[n->smp_len++] = n->src[2] >= 0 ? in(n, 2, 0) : mic_now;
      if (n->smp_len >= SMAX) n->k[0] = 0;                     /* full: stop */
      n->out[0] = 0; n->s[3] = n->s[4] = 0;                    /* silent while recording: no feedback */
      break;
    }
    int gated = n->src[0] >= 0, g = in(n, 0, 0) > 0.5f, mode = gated ? pick(n->k[4], 3) : 1;
    int cut = 0, playing = n->i;
    if (g && !n->gate) { cut = playing; n->pos = 0; n->i = 1; }
    n->gate = g;
    if (!gated) n->i = 1;                                      /* no gate cable: loops by itself */
    else if (mode == 2 && !g) { cut |= n->i; n->i = 0; }
    int start = (int)(n->k[2] * n->smp_len), len = (int)(n->k[3] * (n->smp_len - start));
    if (len < 64) len = n->smp_len - start < 64 ? n->smp_len - start : 64;
    if (cut) n->s[3] = n->s[4];                                /* what was sounding dies away instead of clicking */
    float y = 0;
    if (n->i && len > 1) {
      if (n->pos >= len) { if (mode == 0) n->i = 0; n->pos = fmod(n->pos, len); }
      if (n->i) {
        double step = exp2f((pick(n->k[1], 49) - 24) / 12.0f + in(n, 1, 0));
        int sub = step > 1.001 ? (step > 3 ? 4 : (int)ceil(step)) : 1;    /* pitched up: several reads, less aliasing */
        for (int q = 0; q < sub; q++) y += smp_read(n->smp + start, len, n->pos + step * q / sub);
        y /= sub;
        int a = (int)n->pos, edge = len < 400 ? len / 2 : 200;
        float fade = (float)(a < len - a ? a : len - a) / edge; if (fade < 1) y *= fade;
        n->pos += step;
      }
    }
    y += n->s[3]; n->s[3] *= 0.97f; n->s[4] = y;
    n->out[0] = y * 0.8f;
  } break;
  }
}

void render(float *out, int frames, int nch) {
  for (int x = 0; x < frames; x++) {
    mic_have = ring_r != ring_w; if (mic_have) { mic_now = ring[ring_r % RING]; ring_r++; }
    for (int i = 0; i < norder; i++) {
      Node *n = &N[order[i]]; step(n);
      for (int p = 0; p < TYPES[n->type].nout; p++) { float v = fabsf(n->out[p]), f = n->act[p] * 0.9995f; n->act[p] = v > f ? v : f;
        if (!(wave_tick % WFAST)) n->wfast[p][wave_fast % WAVE] = n->out[p];
        if (!(wave_tick % WSLOW)) n->wslow[p][wave_slow % WAVE] = n->out[p]; }
    }
    if (!(wave_tick % WFAST)) wave_fast++;
    if (!(wave_tick % WSLOW)) wave_slow++;
    wave_tick++;
    static float g = 1; g += ((mute_all ? 0.0f : 1.0f) - g) * 0.003f;
    float *o = out + x * nch, L = 0, R = 0;
    if (nch > 2) {                                             /* multi out: input k goes to jack k */
      for (int c = 0; c < nch; c++) { o[c] = c < NJACK ? tanhf(bus[c]) * 0.95f * g : 0; if (c & 1) { if (fabsf(o[c]) > fabsf(R)) R = o[c]; } else if (fabsf(o[c]) > fabsf(L)) L = o[c]; }
    } else {                                                   /* stereo: odd inputs left, even inputs right */
      int only1 = 1, outn = 0;
      while (outn < MAXN - 1 && !(N[outn].used && N[outn].type == M_OUT)) outn++;
      for (int c = 1; c < NJACK; c++) only1 &= N[outn].src[c] < 0;
      for (int c = 0; c < NJACK; c += 2) { L += bus[c]; R += bus[c + 1]; }
      if (only1) R = L;                                        /* one cable fills both sides */
      else if (N[outn].src[0] < 0 && N[outn].src[2] < 0 && N[outn].src[4] < 0 && N[outn].src[6] < 0) L = R;
      L = tanhf(L) * 0.95f * g; R = tanhf(R) * 0.95f * g;
      o[0] = L; if (nch > 1) o[1] = R;
    }
    float a = fabsf(L) > fabsf(R) ? fabsf(L) : fabsf(R);
    if (a > peak) peak = a;
    peak *= 0.9998f;
  }
}
