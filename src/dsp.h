/* The patch: modules, cables and their sound. */
#pragma once
#include <stdint.h>
#define SR 44100
#define MAXN 32
#define NJACK 8                    /* the OUTPUT has one input per jack */
#define MAXIN 10                   /* MIXER: 8 channels and the two returns */
#define MAXOUT 4
#define MAXK 52                    /* DRUMS: 3 x 16 steps, the level and 3 tunes */
#define NBALL 6
#define WAVE 192
#define WFAST 4                     /* samples per point: 192 points = 17 ms */
#define WSLOW 384                   /* 192 points = 1.7 s */
#define DLY (SR * 2)
#define SMAX (SR * 8)              /* longest sample: 8 s */

enum { M_OUT, M_OSC, M_LFO, M_NOISE, M_FILTER, M_VCA, M_ENV, M_CLOCK, M_SEQ, M_BUTTON, M_RANDOM, M_MIXER, M_DELAY, M_FOLD, M_SUPER, M_FM, M_PLUCK, M_LADDER, M_VOWEL, M_COMB, M_SAMPLER, M_SEQ16, M_TURING, M_SPIN, M_MIDIIN, M_MIDIOUT, M_SCOPE, M_DRUMS, M_COUNT };

typedef struct {
  const char *name, *desc;
  int nin, nout, nk;
  const char *in[MAXIN], *out[MAXOUT], *k[MAXK];
  float def[MAXK];
  int steps[MAXK];                 /* 0 = continuous, n = n positions */
} Type;
extern const Type TYPES[M_COUNT];

typedef struct {
  int used, type, x, y;
  float k[MAXK];
  int src[MAXIN], sport[MAXIN];    /* cable arriving on each input, src = -1 if none */
  float wfast[MAXOUT][WAVE], wslow[MAXOUT][WAVE];   /* recent signal, drawn along the cables */
  float out[MAXOUT], act[MAXOUT];     /* act: how much signal is leaving, for the cables */
  /* state */
  double ph, ph2;
  float s[8], sm[MAXK], uni[7];
  int i, gate;
  float *buf; int wp;
  float *smp; int smp_len, smp_dirty;
  double pos;
  float reg[16];                   /* RANDOM SEQ: its loop */
  float bx[NBALL], by[NBALL], vx[NBALL], vy[NBALL], th; int hit, edge;   /* SPINNER */
} Node;

extern Node N[MAXN];
extern int button_gate;            /* R2, read by the BUTTON module */
extern int mute_all;               /* Start */
extern unsigned wave_fast, wave_slow;   /* write positions of the cable histories */
extern float peak;                 /* output level, for the meter */

void mic_push(const float *x, int n);                  /* from the capture thread */
int node_nin(const Node *n);                           /* the MIXER has as many inputs as asked */
void midi_event(int status, int d1, int d2);           /* from the MIDI thread, lock held */
int midi_out_pop(unsigned char msg[3]);
void midi_all_off(void);                               /* release the notes the patch is sending */
extern unsigned midi_count;                            /* messages received and sent */
float scope_seconds(float knob);                       /* width of a SCOPE's screen */
void dsp_init(void);
int node_add(int type, int x, int y);                  /* -1 if full */
void node_del(int i);                                  /* the output cannot be removed */
void cable(int src, int sport, int dst, int dport);
void uncable(int dst, int dport);
void patch_clear(void);                                /* leaves only the output */
void patch_save(const char *path);
int patch_load(const char *path);
void render(float *out, int frames, int nch);
int spin_sides(const Node *n);
int spin_balls(const Node *n);
int turing_len(const Node *n);
void knob_text(int type, int k, float v, char *buf, int n);
