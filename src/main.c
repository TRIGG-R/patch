/* PATCH - a modular synth you build one module at a time.  TrimUI Brick Pro 1024x768, SDL2.
   The patch starts with the OUTPUT alone: add modules (X), join ports with cables (A). */
#define _GNU_SOURCE
#include <SDL.h>
#include <SDL_ttf.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aout.h"
#include "dsp.h"
#include "midi.h"

#define SW 1024
#define SH 768
#define TOP 40
#define BOT 76
/* the canvas has no edges: module positions may be negative */
#define NW 210         /* node width */
#define TH 30          /* title height */
#define RH 30          /* row height */
#define DRH 24         /* a DRUMS step */
typedef struct { uint8_t r, g, b; } Col;
static const Col BG = {9, 9, 11}, PANEL = {18, 18, 21}, FG = {236, 232, 224}, MID = {150, 148, 144}, DIM = {128, 126, 123}, LINE = {48, 48, 52}, ACC = {255, 102, 76};
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

/* ================= text, drawing ================= */
static SDL_Renderer *ren; static TTF_Font *fnt[3]; static const int fsz[3] = {18, 22, 30};
static SDL_Texture *gtex[3][128]; static int gw[3][128], gh[3][128], gadv[3][128];
static void glyph(int s, int c) {
  if (gtex[s][c]) return;
  SDL_Color w = {255, 255, 255, 255}; Uint16 u[2] = {(Uint16)c, 0};
  SDL_Surface *sf = TTF_RenderUNICODE_Blended(fnt[s], u, w); if (!sf) return;
  gtex[s][c] = SDL_CreateTextureFromSurface(ren, sf); SDL_SetTextureBlendMode(gtex[s][c], SDL_BLENDMODE_BLEND);
  gw[s][c] = sf->w; gh[s][c] = sf->h; int mn, a; TTF_GlyphMetrics(fnt[s], (Uint16)c, &mn, &mn, &mn, &mn, &a); gadv[s][c] = a; SDL_FreeSurface(sf);
}
static int tw(int s, const char *t) { int w = 0; for (; *t; t++) { int c = *t & 127; glyph(s, c); w += gadv[s][c]; } return w; }
static void txt(int x, int y, int s, Col c, const char *fmt, ...) {
  char b[200]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  for (char *p = b; *p; p++) {
    int ch = *p & 127; glyph(s, ch);
    if (gtex[s][ch]) { SDL_SetTextureColorMod(gtex[s][ch], c.r, c.g, c.b); SDL_Rect d = {x, y, gw[s][ch], gh[s][ch]}; SDL_RenderCopy(ren, gtex[s][ch], NULL, &d); }
    x += gadv[s][ch];
  }
}
static void txtz(float x, float y, int s, Col c, float z, const char *t) {   /* canvas text, scaled with the zoom */
  for (; *t; t++) {
    int ch = *t & 127; glyph(s, ch);
    if (gtex[s][ch]) { SDL_SetTextureColorMod(gtex[s][ch], c.r, c.g, c.b); SDL_FRect d = {x, y, gw[s][ch] * z, gh[s][ch] * z}; SDL_RenderCopyF(ren, gtex[s][ch], NULL, &d); }
    x += gadv[s][ch] * z;
  }
}
static void color(Col c, int a) { SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, a); }
static void rect(int x, int y, int w, int h, Col c, int a) { color(c, a); SDL_Rect r = {x, y, w, h}; SDL_RenderFillRect(ren, &r); }
static void frame(int x, int y, int w, int h, Col c) { color(c, 255); SDL_Rect r = {x, y, w, h}; SDL_RenderDrawRect(ren, &r); }
static void line(float x0, float y0, float x1, float y1, Col c, int a) { color(c, a); SDL_RenderDrawLine(ren, (int)x0, (int)y0, (int)x1, (int)y1); }
static void disc(int cx, int cy, int r, Col c) { color(c, 255); for (int y = -r; y <= r; y++) { int w = (int)(sqrtf((float)(r * r - y * y)) + 0.5f); SDL_RenderDrawLine(ren, cx - w, cy + y, cx + w, cy + y); } }
static void rrect(int x, int y, int w, int h, int r, Col c, int a) {   /* rounded rectangle */
  if (r > w / 2) r = w / 2;
  if (r > h / 2) r = h / 2;
  if (r < 1) { rect(x, y, w, h, c, a); return; }
  rect(x, y + r, w, h - 2 * r, c, a);
  for (int i = 0; i < r; i++) {
    float d = r - i - 0.5f; int in = (int)(r - sqrtf(r * r - d * d) + 0.5f);
    rect(x + in, y + i, w - 2 * in, 1, c, a); rect(x + in, y + h - 1 - i, w - 2 * in, 1, c, a);
  }
}
static void bez(float x0, float y0, float x1, float y1, float t, float *x, float *y) {
  float d = clampf(fabsf(x1 - x0) * 0.5f, 40, 220), u = 1 - t;
  *x = u * u * u * x0 + 3 * u * u * t * (x0 + d) + 3 * u * t * t * (x1 - d) + t * t * t * x1;
  *y = u * u * u * y0 + 3 * u * u * t * y0 + 3 * u * t * t * y1 + t * t * t * y1;
}
static void cord(float x0, float y0, float x1, float y1, Col c, int a) {
  float px = x0, py = y0;
  for (int k = 1; k <= 40; k++) {
    float x, y; bez(x0, y0, x1, y1, k / 40.0f, &x, &y);
    line(px, py, x, y, c, a); line(px, py + 1, x, y + 1, c, a); line(px + 1, py, x + 1, y, c, a * 2 / 3); px = x; py = y;
  }
}
/* the cable is the waveform: audio shows a few periods, slow signals their last second */
static void wavecord(float x0, float y0, float x1, float y1, const Node *n, int p, float z, Col c, int a) {
  float lo = 9, hi = -9, slo = 9, shi = -9, jump = 0;
  for (int k = 0; k < WAVE; k++) {
    float f = n->wfast[p][k], s = n->wslow[p][k];
    if (f < lo) lo = f; if (f > hi) hi = f; if (s < slo) slo = s; if (s > shi) shi = s;
  }
  for (int k = 1; k < WAVE; k++) jump += fabsf(n->wfast[p][(wave_fast + k) % WAVE] - n->wfast[p][(wave_fast + k - 1) % WAVE]);
  int slow = hi - lo < 0.5f * (shi - slo) || jump < 0.3f * (shi - slo);        /* barely moves in 17 ms */
  const float *w = slow ? n->wslow[p] : n->wfast[p];
  unsigned pos = slow ? wave_slow : wave_fast;
  int shown = slow ? WAVE : WAVE / 2, start = 0;
  if (!slow) for (int k = 1; k < WAVE - shown; k++)                             /* rising edge: the shape holds still */
    if (w[(pos + k - 1) % WAVE] <= 0 && w[(pos + k) % WAVE] > 0) { start = k; break; }
  float amp = 14 * (z < 0.5f ? 0.5f : z), px = x0, py = y0;
  int seg = (int)(hypotf(x1 - x0, y1 - y0) / 3); seg = seg < 30 ? 30 : seg > 220 ? 220 : seg;
  for (int k = 1; k <= seg; k++) {
    float t = k / (float)seg, x, y, bx, by;
    bez(x0, y0, x1, y1, t, &x, &y); bez(x0, y0, x1, y1, t > 0.99f ? t - 0.01f : t + 0.01f, &bx, &by);
    float dx = t > 0.99f ? x - bx : bx - x, dy = t > 0.99f ? y - by : by - y, len = hypotf(dx, dy) + 1e-6f;
    float fade = fminf(1, fminf(t, 1 - t) * 8);                                 /* meets the ports cleanly */
    float v = clampf(w[(pos + start + (int)(t * (shown - 1))) % WAVE], -1, 1) * amp * fade;
    x += dy / len * v; y -= dx / len * v;
    line(px, py, x, y, c, a); line(px, py + 1, x, y + 1, c, a); px = x; py = y;
  }
}

/* ================= layout ================= */
/* ports on top (inputs left, outputs right), knobs below them, then a picture for some modules */
static int port_shown(const Node *n, int p) { return n->type != M_MIXER || p >= 8 || p < node_nin(n); }
static int port_row(const Node *n, int p) { return n->type == M_MIXER && p >= 8 ? node_nin(n) + p - 8 : p; }
static int port_rows(const Node *n) { int i = node_nin(n) + 2 * (n->type == M_MIXER), o = TYPES[n->type].nout; return i > o ? i : o; }
static int knob_shown(const Node *n, int k) { return n->type != M_MIXER || k == 8 || k == 17 || (k < 8 ? k : k - 9) < node_nin(n); }
static int node_rows(const Node *n) { return port_rows(n) + (n->type == M_SEQ16 ? 9 : n->type == M_MIXER ? node_nin(n) + 2 : TYPES[n->type].nk); }
static const char *drum_name[3] = {"KICK", "SNARE", "HAT"};
static int viz_h(int t) { return t == M_SPIN ? 190 : t == M_SCOPE ? 140 : t == M_TURING ? 56 : 0; }
static int node_h(const Node *n) { return n->type == M_DRUMS ? TH + (port_rows(n) + 2) * RH + 16 * DRH + 8 : TH + node_rows(n) * RH + 8 + viz_h(n->type); }
static void knob_pos(const Node *n, int k, int *x, int *y, int *w) {  /* inside the node; SEQ 16 has two columns */
  int pr = port_rows(n);
  *x = 0; *w = NW; *y = TH + (pr + k) * RH;
  if (n->type == M_DRUMS) {                                            /* the three names (they are the tunes), 16 steps in three columns, LEVEL */
    if (k < 48) { *w = NW / 3; *x = (k / 16) * (NW / 3); *y = TH + (pr + 1) * RH + (k % 16) * DRH; }
    else if (k > 48) { *w = NW / 3; *x = (k - 49) * (NW / 3); *y = TH + pr * RH; }
    else *y = TH + (pr + 1) * RH + 16 * DRH;
    return;
  }
  if (n->type == M_SEQ16) { if (k < 16) { *w = NW / 2; *x = (k / 8) * (NW / 2); *y = TH + (pr + k % 8) * RH; } else *y = TH + (pr + 8) * RH; }
  if (n->type == M_MIXER) {                                             /* INPUTS, then level and send side by side, then RETURN */
    int row = 0;
    if (k == 17) row = node_nin(n) + 1;
    else if (k != 8) { row = 1 + (k < 8 ? k : k - 9); *w = NW / 2; *x = k < 8 ? 0 : NW / 2; }
    *y = TH + (pr + row) * RH;
  }
}

enum { H_TITLE, H_IN, H_OUT, H_KNOB };
typedef struct { int kind, node, idx, x, y, w, h, ax, ay; } Hot;    /* rect + anchor point, world coords */
static Hot hot[MAXN * (1 + MAXIN + MAXOUT + MAXK)]; static int nhot;
static void layout(void) {
  nhot = 0;
  for (int i = 0; i < MAXN; i++) {
    if (!N[i].used) continue;
    const Type *T = &TYPES[N[i].type]; int x = N[i].x, y = N[i].y;
    hot[nhot++] = (Hot){H_TITLE, i, 0, x, y, NW, TH, x + NW / 2, y + TH / 2};
    for (int p = 0; p < T->nin; p++) if (port_shown(&N[i], p)) { int py = y + TH + port_row(&N[i], p) * RH; hot[nhot++] = (Hot){H_IN, i, p, x - 14, py, 90, RH, x, py + RH / 2}; }
    for (int p = 0; p < T->nout; p++) hot[nhot++] = (Hot){H_OUT, i, p, x + NW - 76, y + TH + p * RH, 90, RH, x + NW, y + TH + p * RH + RH / 2};
    for (int k = 0; k < T->nk; k++) if (knob_shown(&N[i], k)) { int kx, ky, kw; knob_pos(&N[i], k, &kx, &ky, &kw); int kh = N[i].type == M_DRUMS && k < 48 ? DRH : RH; hot[nhot++] = (Hot){H_KNOB, i, k, x + kx, y + ky, kw, kh, x + kx + kw / 2, y + ky + kh / 2}; }
  }
}
static int hot_find(int kind, int node, int idx) { for (int h = 0; h < nhot; h++) if (hot[h].kind == kind && hot[h].node == node && hot[h].idx == idx) return h; return -1; }

/* ================= state ================= */
static float cur_x = 700, cur_y = 300, cam_x, cam_y;
static int focus = -1;
static int grab = -1, grab_dx, grab_dy;
static struct { int on, kind, node, idx; } wire;
static int menu, menu_col, menu_row, help, quit, doomed = -1;
static const char *cat_name[3] = {"SOURCES / MIDI", "FILTERS / SHAPE", "CONTROL / FX"};
#define F_VCO -2                     /* families: the type is chosen at creation */
#define F_VCF -3
#define F_SEQ -4
#define NFAM 3
#define FAM(f) (-2 - (f))
typedef struct { const char *name, *desc; int type, knob; float val; } Var;
static const Var var[NFAM][7] = {
  {{"SINE", "pure and soft", M_OSC, 1, 0}, {"TRIANGLE", "soft, a little brighter", M_OSC, 1, 1 / 3.0f}, {"SAW", "bright and rich, good with a filter", M_OSC, 1, 2 / 3.0f},
   {"PULSE", "hollow, with adjustable width", M_OSC, 1, 1}, {"SUPERSAW", "seven detuned saws, wide and thick", M_SUPER, -1, 0},
   {"FM", "two sines: bells, metal, electric piano", M_FM, -1, 0}, {"PLUCK", "plucked string, needs a gate", M_PLUCK, -1, 0}},
  {{"LOW PASS", "keeps the lows", M_FILTER, 2, 0}, {"BAND PASS", "keeps a band in the middle", M_FILTER, 2, 1 / 3.0f}, {"HIGH PASS", "keeps the highs", M_FILTER, 2, 2 / 3.0f},
   {"NOTCH", "removes a band", M_FILTER, 2, 1}, {"LADDER", "fat 24 dB low-pass, sings when pushed", M_LADDER, -1, 0},
   {"VOWEL", "formant filter: A E I O U", M_VOWEL, -1, 0}, {"COMB", "tuned short echo: flutes, metal", M_COMB, -1, 0}},
  {{"8 STEPS", "a short melody, needs a CLOCK", M_SEQ, -1, 0}, {"16 STEPS", "a longer melody, needs a CLOCK", M_SEQ16, -1, 0},
   {"RANDOM", "invents a loop and slowly changes it, needs a CLOCK", M_TURING, -1, 0}, {"SPINNER", "balls fall in a turning shape, bounces play notes", M_SPIN, -1, 0}}};
static const int nvar[NFAM] = {7, 7, 4};
static const char *fam_title[NFAM] = {"VCO", "VCF", "SEQ"};
static const char *fam_desc[NFAM] = {"oscillators: sine, saw, pulse, supersaw, FM, pluck...", "filters: low, band, high, ladder, vowel, comb...", "sequencers: 8 or 16 steps, random, spinner..."};
static int fam, var_sel;                         /* fam: 0 none, else F_... */
static const int cat[3][9] = {
  {F_VCO, M_SAMPLER, M_DRUMS, M_NOISE, M_MIDIIN, M_MIDIOUT, -1},
  {F_VCF, M_FOLD, M_SCOPE, -1},
  {M_LFO, M_ENV, M_VCA, M_CLOCK, F_SEQ, M_BUTTON, M_RANDOM, M_MIXER, M_DELAY}};
static int cat_len(int c) { int n = 0; while (n < 9 && cat[c][n] != -1) n++; return n; }
#define ZMIN 0.02f       /* far enough to see modules spread over 40 screens */
#define ZMAX 1.6f
static float zoom = 1, zoom_t = 1;
static float doom_t, note_t; static char note[96];
static char savepath[400];
static int dirty;

static void say(const char *s) { snprintf(note, sizeof note, "%s", s); note_t = 2.5f; }

static void find_focus(void) {
  focus = -1; float best = 1e9f;
  for (int h = 0; h < nhot; h++) {
    Hot *o = &hot[h];
    if (cur_x < o->x || cur_x >= o->x + o->w || cur_y < o->y || cur_y >= o->y + o->h) continue;
    float d = hypotf(cur_x - o->ax, cur_y - o->ay);
    if (o->kind == H_IN || o->kind == H_OUT) d -= 200;          /* ports win where rectangles overlap */
    if (d < best) { best = d; focus = h; }
  }
}
/* d-pad: go to the nearest target in that direction */
static void jump(int dx, int dy) {
  float best = 1e9f; int to = -1;
  float fx = focus >= 0 ? hot[focus].ax : cur_x, fy = focus >= 0 ? hot[focus].ay : cur_y;
  for (int h = 0; h < nhot; h++) {
    if (h == focus) continue;
    float ex = hot[h].ax - fx, ey = hot[h].ay - fy, along = ex * dx + ey * dy, side = fabsf(ex * dy) + fabsf(ey * dx);
    if (along < 4 || side > along * 4 + 60) continue;
    float d = along + side * 2.0f;
    if (d < best) { best = d; to = h; }
  }
  if (to >= 0) { cur_x = hot[to].ax; cur_y = hot[to].ay; focus = to; }
}

static int overlaps(int x, int y, int h, int self) {
  for (int i = 0; i < MAXN; i++)
    if (i != self && N[i].used && x < N[i].x + NW + 40 && x + NW + 40 > N[i].x && y < N[i].y + node_h(&N[i]) + 20 && y + h + 20 > N[i].y) return 1;
  return 0;
}
static int add_module(int type) {
  Node tmp = {0}; tmp.type = type; for (int k = 0; k < MAXK; k++) tmp.k[k] = TYPES[type].def[k];
  int h = node_h(&tmp), bx = (int)cur_x - NW / 2, by = (int)cur_y - TH / 2, found = 0;
  for (int r = 0; r < 40 && !found; r++)                        /* free spot closest to the cursor, to the left first */
    for (int a = 0; a < 16 && !found; a++) {
      float an = 3.14159265f + a * 6.2831853f / 16;
      int x = bx + (int)(cosf(an) * r * 40), y = by + (int)(sinf(an) * r * 40);
      if (!overlaps(x, y, h, -1)) { bx = x; by = y; found = 1; }
    }
  aout_lock(); int i = node_add(type, bx, by); aout_unlock();
  if (i < 0) { say("patch is full (32 modules)"); return -1; }
  cur_x = bx + NW / 2; cur_y = by + TH / 2; dirty = 1; layout(); find_focus();
  return i;
}
static void add_variant(const Var *v) {
  int i = add_module(v->type);
  if (i >= 0 && v->knob >= 0) { aout_lock(); N[i].k[v->knob] = N[i].sm[v->knob] = v->val; aout_unlock(); }
}

static void turn(float steps);
static void press_a(void) {
  if (focus < 0) return;
  Hot o = hot[focus];
  if (o.kind == H_IN || o.kind == H_OUT) { wire.on = 1; wire.kind = o.kind; wire.node = o.node; wire.idx = o.idx; }
  else if (o.kind == H_TITLE) { grab = o.node; grab_dx = (int)cur_x - N[grab].x; grab_dy = (int)cur_y - N[grab].y; }
  else if (TYPES[N[o.node].type].steps[o.idx] == 2) turn(N[o.node].k[o.idx] > 0.5f ? -1 : 1);    /* on / off */
  else say("turn it with L1 / R1 or the right stick");
}
static void release_a(void) {        /* letting go of A: the cable plugs into the port under the cursor */
  wire.on = 0;
  if (focus < 0) { say("cable dropped"); return; }
  Hot o = hot[focus];
  if (o.kind == wire.kind && o.node == wire.node && o.idx == wire.idx) { say("hold A, move to the other end, release"); return; }
  if (o.kind != (wire.kind == H_OUT ? H_IN : H_OUT)) { say(wire.kind == H_OUT ? "release on an input (left side)" : "release on an output (right side)"); return; }
  int s = wire.kind == H_OUT ? wire.node : o.node, sp = wire.kind == H_OUT ? wire.idx : o.idx;
  int d = wire.kind == H_OUT ? o.node : wire.node, dp = wire.kind == H_OUT ? o.idx : wire.idx;
  aout_lock(); cable(s, sp, d, dp); aout_unlock(); dirty = 1;
}
static void press_b(void) {
  if (wire.on) { wire.on = 0; return; }
  if (grab >= 0) { grab = -1; return; }
  if (focus < 0) return;
  Hot o = hot[focus]; int cut = 0;
  aout_lock();
  if (o.kind == H_IN && N[o.node].src[o.idx] >= 0) { uncable(o.node, o.idx); cut = 1; }
  if (o.kind == H_OUT) for (int i = 0; i < MAXN; i++) if (N[i].used) for (int p = 0; p < TYPES[N[i].type].nin; p++) if (N[i].src[p] == o.node && N[i].sport[p] == o.idx) { uncable(i, p); cut = 1; }
  aout_unlock();
  if (cut) { dirty = 1; say("unplugged"); }
}
static void press_y(void) {
  if (focus < 0) return;
  int n = hot[focus].node;
  if (N[n].type == M_OUT) { say("the output stays"); return; }
  if (doomed != n) { doomed = n; doom_t = 2.0f; say("Y again to delete this module"); return; }
  aout_lock(); node_del(n); aout_unlock(); doomed = -1; wire.on = 0; grab = -1; dirty = 1; layout(); find_focus();
}
static void turn(float steps) {      /* 1 step = one position, or 2 % */
  if (focus < 0 || hot[focus].kind != H_KNOB) return;
  Node *n = &N[hot[focus].node]; int k = hot[focus].idx, st = TYPES[n->type].steps[k];
  float v = n->k[k];
  if (st) v = (roundf(v * (st - 1)) + (st > 100 ? roundf(steps) : steps > 0 ? 1 : -1)) / (st - 1); else v += steps * 0.02f;   /* long ranges (BPM) move by several */
  int before = node_nin(n);
  aout_lock(); n->k[k] = clampf(v, 0, 1);
  if (n->type == M_MIXER && k == 8) for (int p = node_nin(n); p < 8; p++) uncable(hot[focus].node, p);   /* removed inputs let go of their cable */
  aout_unlock(); dirty = 1;
  cur_y += (node_nin(n) - before) * RH;                      /* INPUTS moves down with the new ports: stay on it */
  layout(); find_focus();
}

/* ================= input ================= */
static SDL_GameController *pad;
enum { B_A = 1, B_B = 2, B_X = 4, B_Y = 8, B_L1 = 16, B_R1 = 32, B_SEL = 64, B_START = 128, B_UP = 256, B_DOWN = 512, B_LEFT = 1024, B_RIGHT = 2048, B_L2 = 4096, B_R2 = 8192, B_MENU = 65536, B_R3 = 131072 };
static uint32_t held, prev; static float rep_t[20], lx, ly, rx, ry, now_t, knob_acc;
static float axis(SDL_GameControllerAxis a) { float v = SDL_GameControllerGetAxis(pad, a) / 32767.0f; return fabsf(v) < 0.2f ? 0 : (v - (v > 0 ? 0.2f : -0.2f)) / 0.8f; }
static void poll_input(void) {
  held = 0; lx = ly = rx = ry = 0;
  const uint8_t *k = SDL_GetKeyboardState(NULL);
#define K(sc, bit) if (k[SDL_SCANCODE_##sc]) held |= bit;
  K(Z, B_A) K(X, B_B) K(C, B_X) K(V, B_Y) K(Q, B_L1) K(E, B_R1) K(RSHIFT, B_SEL) K(RETURN, B_START) K(ESCAPE, B_MENU) K(UP, B_UP) K(DOWN, B_DOWN) K(LEFT, B_LEFT) K(RIGHT, B_RIGHT) K(1, B_L2) K(3, B_R2) K(F, B_R3)
  if (k[SDL_SCANCODE_A]) lx = -1; if (k[SDL_SCANCODE_D]) lx = 1; if (k[SDL_SCANCODE_W]) ly = -1; if (k[SDL_SCANCODE_S]) ly = 1;
  if (k[SDL_SCANCODE_J]) rx = -1; if (k[SDL_SCANCODE_L]) rx = 1; if (k[SDL_SCANCODE_I]) ry = -1; if (k[SDL_SCANCODE_K]) ry = 1;
  if (!pad) for (int i = 0; i < SDL_NumJoysticks() && !pad; i++) if (SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);
  if (!pad) return;
  /* the TrimUI shows up as an Xbox pad: the engraved letters are crossed */
#define PB(btn, bit) if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_##btn)) held |= bit;
  PB(B, B_A) PB(A, B_B) PB(Y, B_X) PB(X, B_Y) PB(LEFTSHOULDER, B_L1) PB(RIGHTSHOULDER, B_R1) PB(BACK, B_SEL) PB(START, B_START) PB(GUIDE, B_MENU) PB(RIGHTSTICK, B_R3)
  PB(DPAD_UP, B_UP) PB(DPAD_DOWN, B_DOWN) PB(DPAD_LEFT, B_LEFT) PB(DPAD_RIGHT, B_RIGHT)
  if (SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 12000) held |= B_L2;
  if (SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 12000) held |= B_R2;
  SDL_Joystick *js = SDL_GameControllerGetJoystick(pad);
  if (SDL_JoystickGetButton(js, 11) || SDL_JoystickGetButton(js, 12)) held |= B_MENU;     /* F1 / F2 */
  lx = axis(SDL_CONTROLLER_AXIS_LEFTX); ly = axis(SDL_CONTROLLER_AXIS_LEFTY); rx = axis(SDL_CONTROLLER_AXIS_RIGHTX); ry = axis(SDL_CONTROLLER_AXIS_RIGHTY);
}
static int pressed(uint32_t b) { return (held & b) && !(prev & b); }
static int rep(uint32_t b) {
  int idx = __builtin_ctz(b);
  if (pressed(b)) { rep_t[idx] = now_t + 0.30f; return 1; }
  if ((held & b) && now_t >= rep_t[idx]) { rep_t[idx] = now_t + 0.07f; return 1; }
  return 0;
}

static void zoom_set(float z) {                     /* the cursor stays where it is on screen */
  z = clampf(z, ZMIN, ZMAX);
  cam_x = cur_x - (cur_x - cam_x) * zoom / z; cam_y = cur_y - (cur_y - cam_y) * zoom / z;
  zoom = z;
}
static void fit_all(void) {                          /* right stick click: see the whole patch */
  int x0 = 1 << 28, y0 = 1 << 28, x1 = -(1 << 28), y1 = -(1 << 28);
  for (int i = 0; i < MAXN; i++) if (N[i].used) {
    if (N[i].x < x0) x0 = N[i].x; if (N[i].y < y0) y0 = N[i].y;
    if (N[i].x + NW > x1) x1 = N[i].x + NW; if (N[i].y + node_h(&N[i]) > y1) y1 = N[i].y + node_h(&N[i]);
  }
  float vh = SH - TOP - BOT;
  zoom = zoom_t = clampf(fminf((SW - 60) / (float)(x1 - x0), (vh - 40) / (float)(y1 - y0)), ZMIN, 1);
  cur_x = (x0 + x1) / 2.0f; cur_y = (y0 + y1) / 2.0f;
  cam_x = cur_x - SW / 2.0f / zoom; cam_y = cur_y - vh / 2.0f / zoom;
}

/* ---- patch slots: PATCH.dat.p1 .. p8 ---- */
#define NSLOT 8
static int files, slot, ask, slot_mods[NSLOT];            /* ask: which button waits for a second press */
static void slot_path(int i, char *p, int n) { snprintf(p, n, "%s.p%d", savepath, i + 1); }
static void slot_scan(void) {
  for (int i = 0; i < NSLOT; i++) {
    char p[440], l[512]; slot_path(i, p, sizeof p); slot_mods[i] = 0;
    FILE *f = fopen(p, "r"); if (!f) continue;
    while (fgets(l, sizeof l, f)) slot_mods[i] += l[0] == 'n';
    fclose(f);
  }
}
static void all_samples_dirty(void) { for (int i = 0; i < MAXN; i++) if (N[i].used && N[i].type == M_SAMPLER) N[i].smp_dirty = 1; }
static void reset_view(void) {
  wire.on = 0; grab = -1; doomed = -1; focus = -1; layout();
  int c = 0; for (int i = 0; i < MAXN; i++) c += N[i].used;
  if (c > 1) fit_all(); else { zoom = zoom_t = 1; cam_x = cam_y = 0; cur_x = 700; cur_y = 300; }
}
static void slot_save(int i) {
  char p[440], msg[64]; slot_path(i, p, sizeof p);
  all_samples_dirty(); patch_save(p); all_samples_dirty(); slot_scan(); dirty = 1;
  snprintf(msg, sizeof msg, slot_mods[i] ? "saved in PATCH %d" : "could not save PATCH %d", i + 1); say(msg);
}
static void slot_load(int i) {                             /* i == NSLOT: a new, empty patch */
  char p[440]; slot_path(i, p, sizeof p);
  aout_lock();
  int ok = 1; if (i == NSLOT) patch_clear(); else ok = patch_load(p);
  all_samples_dirty();
  aout_unlock();
  if (ok) { files = 0; dirty = 1; reset_view(); say(i == NSLOT ? "new patch" : "patch loaded"); }
}
static void files_input(void) {
  int before = slot;
  if (rep(B_DOWN)) slot = (slot + 1) % (NSLOT + 1);
  if (rep(B_UP)) slot = (slot + NSLOT) % (NSLOT + 1);
  if (slot != before) ask = 0;
  if (pressed(B_A)) {
    if (slot < NSLOT && !slot_mods[slot]) say("empty: X saves here");
    else if (ask != B_A) { ask = B_A; say("A again: the patch on screen is replaced"); }
    else { ask = 0; slot_load(slot); }
  }
  if (pressed(B_X) && slot < NSLOT) {
    if (slot_mods[slot] && ask != B_X) { ask = B_X; say("X again to overwrite"); }
    else { ask = 0; slot_save(slot); }
  }
  if (pressed(B_B) || pressed(B_L2)) files = ask = 0;
}

static void stick_menu(void) {              /* in the module browser either stick acts as the d-pad */
  float x = fabsf(lx) > fabsf(rx) ? lx : rx, y = fabsf(ly) > fabsf(ry) ? ly : ry;
  if (fabsf(x) > fabsf(y)) { if (x > 0.5f) held |= B_RIGHT; else if (x < -0.5f) held |= B_LEFT; }
  else { if (y > 0.5f) held |= B_DOWN; else if (y < -0.5f) held |= B_UP; }
}
static void step(int dx, int dy) {          /* d-pad: next target, or nudge the module being held */
  if (grab >= 0) { cur_x += dx * 20; cur_y += dy * 20; } else jump(dx, dy);
}
static void update(float dt) {
  now_t += dt;
  if (note_t > 0) note_t -= dt;
  if (doomed >= 0 && (doom_t -= dt) <= 0) doomed = -1;
  button_gate = (held & B_R2) != 0;
  help = (held & B_SEL) != 0;
  layout(); find_focus();
  if (pressed(B_MENU)) quit = 1;
  /* Start alone mutes (on release); Select + Start held 2 s closes the app */
  static float both; static int combo;
  if ((held & B_START) && (held & B_SEL)) { combo = 1; both += dt; if (both >= 2) quit = 1; } else both = 0;
  if (!(held & B_START)) { if ((prev & B_START) && !combo) mute_all = !mute_all; combo = 0; }
  if (both > 0.2f) say("keep holding to quit");
  if (!menu && !files && pressed(B_L2)) { files = 1; ask = 0; wire.on = 0; grab = -1; slot_scan(); }
  else if (files) files_input();
  else if (menu && fam) {
    stick_menu();
    if (rep(B_DOWN)) var_sel = (var_sel + 1) % nvar[FAM(fam)];
    if (rep(B_UP)) var_sel = (var_sel + nvar[FAM(fam)] - 1) % nvar[FAM(fam)];
    if (pressed(B_A)) { menu = 0; add_variant(&var[FAM(fam)][var_sel]); fam = 0; }
    if (pressed(B_B)) fam = 0;
    if (pressed(B_X)) menu = fam = 0;
  } else if (menu) {
    stick_menu();
    if (rep(B_DOWN)) menu_row = (menu_row + 1) % cat_len(menu_col);
    if (rep(B_UP)) menu_row = (menu_row + cat_len(menu_col) - 1) % cat_len(menu_col);
    if (rep(B_RIGHT)) menu_col = (menu_col + 1) % 3;
    if (rep(B_LEFT)) menu_col = (menu_col + 2) % 3;
    if (menu_row >= cat_len(menu_col)) menu_row = cat_len(menu_col) - 1;
    if (pressed(B_A)) { int t = cat[menu_col][menu_row]; if (t < 0) { fam = t; var_sel = 0; } else { menu = 0; add_module(t); } }
    if (pressed(B_B) || pressed(B_X)) menu = 0;
  } else {
    if (ry) zoom_t = clampf(zoom_t * expf(-ry * dt * 1.6f), ZMIN, ZMAX);   /* right stick up = closer */
    if (pressed(B_R3)) fit_all();
    float sp = 620 * dt / zoom;
    if (lx || ly) { cur_x += lx * sp; cur_y += ly * sp; }
    if (rep(B_UP)) step(0, -1);
    if (rep(B_DOWN)) step(0, 1);
    if (rep(B_LEFT)) step(-1, 0);
    if (rep(B_RIGHT)) step(1, 0);
    find_focus();
    if (pressed(B_A)) press_a();
    if (pressed(B_B)) press_b();
    if (wire.on && !(held & B_A)) release_a();
    if (pressed(B_X)) { menu = 1; fam = 0; wire.on = 0; grab = -1; }
    if (pressed(B_Y)) press_y();
    static float hold;
    hold = held & (B_L1 | B_R1) ? hold + dt : 0;
    int big = focus >= 0 && hot[focus].kind == H_KNOB && TYPES[N[hot[focus].node].type].steps[hot[focus].idx] > 100;
    float by = big && hold > 1.0f ? 10 : 1;
    if (rep(B_L1)) turn(-by);
    if (rep(B_R1)) turn(by);
    float r = fabsf(rx) > fabsf(ry) ? rx : 0;                   /* right stick sideways: turns the knob */
    if (fabsf(r) > 0.01f && focus >= 0 && hot[focus].kind == H_KNOB) {
      Node *n = &N[hot[focus].node];
      if (TYPES[n->type].steps[hot[focus].idx] > 100) { knob_acc += r * fabsf(r) * dt * 350; if (fabsf(knob_acc) >= 1) { float w = truncf(knob_acc); turn(w); knob_acc -= w; } }
      else if (TYPES[n->type].steps[hot[focus].idx]) { knob_acc += r * dt * 9; if (fabsf(knob_acc) >= 1) { turn(knob_acc); knob_acc = 0; } }
      else turn(r * dt * 30);
    } else knob_acc = 0;
    if (grab >= 0) { N[grab].x = (int)cur_x - grab_dx; N[grab].y = (int)cur_y - grab_dy; layout(); }
    if (grab >= 0 && !(held & B_A)) { grab = -1; dirty = 1; }   /* A is held to move: letting go drops the module */
  }
  zoom_set(zoom + (zoom_t - zoom) * (1 - expf(-dt * 14)));
  /* the view follows the cursor */
  float vw = SW / zoom, vh = (SH - TOP - BOT) / zoom, mx = 180 / zoom, my0 = 80 / zoom, my1 = 140 / zoom;
  float tx = cam_x, ty = cam_y;
  if (cur_x - tx < mx) tx = cur_x - mx; if (cur_x - tx > vw - mx) tx = cur_x - (vw - mx);
  if (cur_y - ty < my0) ty = cur_y - my0; if (cur_y - ty > vh - my1) ty = cur_y - (vh - my1);
  float e = 1 - expf(-dt * 10);
  cam_x += (tx - cam_x) * e; cam_y += (ty - cam_y) * e;
  peak = peak < 1e-4f ? 0 : peak;
}

/* ================= microphone: open while a SAMPLER records it, or has its REC jack cabled ================= */
static SDL_AudioDeviceID cap;
static void cap_cb(void *u, Uint8 *s, int len) { mic_push((float *)s, len / 4); }
static void mic_update(void) {
  int want = 0;
  for (int i = 0; i < MAXN; i++) if (N[i].used && N[i].type == M_SAMPLER && (N[i].k[0] > 0.5f || N[i].src[3] >= 0) && N[i].src[2] < 0) want = 1;
  static int failed; if (!want) failed = 0;
  if (want && !cap && !failed) {
    SDL_AudioSpec w = {0}, have; w.freq = SR; w.format = AUDIO_F32SYS; w.channels = 1; w.samples = 512; w.callback = cap_cb;
    cap = SDL_OpenAudioDevice(NULL, 1, &w, &have, 0);
    for (int i = 0; !cap && i < SDL_GetNumAudioDevices(1); i++) cap = SDL_OpenAudioDevice(SDL_GetAudioDeviceName(i, 1), 1, &w, &have, 0);
    if (cap) SDL_PauseAudioDevice(cap, 0);
    else {
      failed = 1; fprintf(stderr, "mic: %s\n", SDL_GetError()); say("no microphone: cable something into IN instead");
      for (int i = 0; i < MAXN; i++) if (N[i].used && N[i].type == M_SAMPLER && N[i].src[2] < 0) N[i].k[0] = 0;
    }
  } else if (!want && cap) { SDL_CloseAudioDevice(cap); cap = 0; dirty = 1; }
}

static void midi_in_cb(int st, int d1, int d2) { aout_lock(); midi_event(st, d1, d2); aout_unlock(); }

/* ================= drawing ================= */
static void draw_frame(void) {
  layout();
  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
  color(BG, 255); SDL_RenderClear(ren);
  float z = zoom;
#define PX(v) (((v) - cam_x) * z)
#define PY(v) (TOP + ((v) - cam_y) * z)
#define BOX(x, y, w, h, c) rect((int)PX(x), (int)PY(y), (int)((w) * z + 0.5f) > 0 ? (int)((w) * z + 0.5f) : 1, (int)((h) * z + 0.5f) > 0 ? (int)((h) * z + 0.5f) : 1, c, 255)
#define TEXT(x, y, s, c, t) txtz(PX(x), PY(y), s, c, z, t)
  int step = 40; while (step * z < 20) step *= 2;                  /* the dot grid, only what is in view, never denser */
  for (int y = (int)floorf(cam_y / step) * step; PY(y) < SH; y += step) for (int x = (int)floorf(cam_x / step) * step; PX(x) < SW; x += step)
    if (PY(y) >= TOP) rect((int)PX(x), (int)PY(y), 2, 2, LINE, 255);

  for (int i = 0; i < MAXN; i++) {
    if (!N[i].used) continue;
    const Type *T = &TYPES[N[i].type]; int x = N[i].x, y = N[i].y, h = node_h(&N[i]);
    int f = focus >= 0 && hot[focus].node == i;
    int fx = (int)PX(x), fy = (int)PY(y), fw = (int)(NW * z), fh = (int)(h * z);
    int rad = (int)(14 * z), deep = (int)(8 * z + 0.5f), edge = i == doomed ? 2 : 1;
    for (int k = 4; k >= 1; k--) {                               /* soft shadow, down and to the right */
      int g = (int)(k * 3 * z);
      rrect(fx + (int)(10 * z) - g, fy + (int)(20 * z) - g, fw + 2 * g, fh + 2 * g, rad + g, (Col){0, 0, 0}, 55);
    }
    rrect(fx, fy + deep, fw, fh, rad, (Col){52, 52, 60}, 255);   /* the side of the box */
    rrect(fx, fy + deep - (deep > 2 ? 2 : 0), fw, fh, rad, (Col){34, 34, 40}, 255);
    rrect(fx, fy, fw, fh, rad, i == doomed ? ACC : f ? MID : (Col){62, 62, 70}, 255);
    rrect(fx + edge, fy + edge, fw - 2 * edge, fh - 2 * edge, rad - edge, PANEL, 255);
    if (fw > 4 * rad) rect(fx + rad, fy + 1, fw - 2 * rad, 1, (Col){92, 92, 102}, 255);   /* light on the top edge */
    TEXT(x + 12, y + 3, 1, N[i].type == M_OUT ? ACC : FG, T->name);
    if (N[i].type == M_SAMPLER) { char t[24]; snprintf(t, sizeof t, "%.1f s", N[i].smp_len / (float)SR); TEXT(x + NW - 12 - tw(0, t), y + 6, 0, N[i].k[0] > 0.5f ? ACC : MID, t); }
    if (focus >= 0 && hot[focus].kind == H_TITLE && hot[focus].node == i) BOX(x + 1, y + TH - 2, NW - 2, 2, ACC);
    line(PX(x), PY(y + TH), PX(x + NW) - 1, PY(y + TH), LINE, 255);
    for (int p = 0; p < T->nin; p++) if (port_shown(&N[i], p)) TEXT(x + 12, y + TH + port_row(&N[i], p) * RH + 5, 0, MID, T->in[p]);
    for (int p = 0; p < T->nout; p++) TEXT(x + NW - 12 - tw(0, T->out[p]), y + TH + p * RH + 5, 0, MID, T->out[p]);
    for (int k = 0; k < T->nk; k++) {
      if (!knob_shown(&N[i], k)) continue;
      int kx, ky, kw; knob_pos(&N[i], k, &kx, &ky, &kw); kx += x; ky += y;
      int on = focus >= 0 && hot[focus].kind == H_KNOB && hot[focus].node == i && hot[focus].idx == k;
      if (N[i].type == M_DRUMS && k < 48) {                        /* one cell of the grid; beats are lighter */
        int st = k % 16, now = N[i].s[1] && ((N[i].i + 15) & 15) == st;
        if (on) BOX(kx + 4, ky + 1, kw - 8, DRH - 2, FG);
        BOX(kx + 6, ky + 3, kw - 12, DRH - 6, N[i].k[k] > 0.5f ? (now ? FG : ACC) : now ? DIM : st % 4 ? BG : LINE);
        continue;
      }
      char v[24]; knob_text(N[i].type, k, N[i].k[k], v, sizeof v);
      if (N[i].type == M_DRUMS && k > 48) {                        /* the name of the part is its tune: value in the bottom line */
        const char *word = drum_name[k - 49]; float t = N[i].k[k] - 0.5f;
        if (on) BOX(kx + 1, ky, kw - 2, RH, LINE);
        TEXT(kx + (kw - tw(0, word)) / 2, ky + 4, 0, on ? FG : MID, word);
        BOX(kx + 8, ky + RH - 5, kw - 16, 2, LINE);                /* from the middle: up or down */
        if (fabsf(t) > 0.01f) BOX(kx + kw / 2 + (t < 0 ? t * (kw - 16) : 0), ky + RH - 5, fabsf(t) * (kw - 16), 2, on ? ACC : DIM);
        continue;
      }
      if (on) BOX(kx + 1, ky, kw - 2, RH, LINE);
      int playing = N[i].s[1] && ((N[i].type == M_SEQ && k < 8 && (N[i].i + 7) % 8 == k) || (N[i].type == M_SEQ16 && k < 16 && (N[i].i + 15) % 16 == k));
      int pad_ = kw < NW ? 8 : 12;
      TEXT(kx + pad_, ky + 4, 0, playing ? ACC : on ? FG : MID, T->k[k]);
      TEXT(kx + kw - pad_ - tw(0, v), ky + 4, 0, FG, v);
      BOX(kx + pad_, ky + RH - 5, kw - 2 * pad_, 2, LINE); if (N[i].k[k] > 0) BOX(kx + pad_, ky + RH - 5, (kw - 2 * pad_) * N[i].k[k], 2, on || playing ? ACC : DIM);
    }
    int vy0 = y + TH + node_rows(&N[i]) * RH + 4;
    if (N[i].type == M_TURING) {                                   /* the loop as bars */
      int len = turing_len(&N[i]); float bw = (NW - 24.0f) / len;
      for (int k = 0; k < len; k++) { float bh = 4 + 40 * N[i].reg[k]; BOX(x + 12 + k * bw, vy0 + 48 - bh, bw - 2, bh, N[i].s[1] && N[i].i == k ? ACC : DIM); }
    }
    if (N[i].type == M_SCOPE) {                                    /* a small screen; min and max of each column */
      const float *b = N[i].buf; int win = (int)(scope_seconds(N[i].k[0]) * SR), last = N[i].wp, w = NW - 24;
      if (win > DLY - 4000) win = DLY - 4000;
      int start = (last - win + DLY) % DLY;
      if (win < SR / 4)                                            /* short windows start on a rising edge, so they hold still */
        for (int k = 0; k < 3000; k++) { int q = (last - win - k + 2 * DLY) % DLY; if (b[(q + DLY - 1) % DLY] <= 0 && b[q] > 0) { start = q; break; } }
      float mid = vy0 + 68, amp = 62, gain = powf(8.0f, N[i].k[1]), plo = 0, phi = 0;
      BOX(x + 12, vy0 + 2, w, 132, BG);
      line(PX(x + 12), PY(mid), PX(x + 12 + w), PY(mid), LINE, 255);
      for (int c = 0; c < w; c++) {
        int a = (int)((int64_t)c * win / w), e = (int)((int64_t)(c + 1) * win / w); float lo = b[(start + a) % DLY], hi = lo;
        for (int q = a + 1; q < e; q++) { float v = b[(start + q) % DLY]; if (v < lo) lo = v; if (v > hi) hi = v; }
        lo = clampf(lo * gain, -1, 1); hi = clampf(hi * gain, -1, 1);
        float dlo = c && lo > phi ? phi : lo, dhi = c && hi < plo ? plo : hi;                  /* joins the columns */
        line(PX(x + 12 + c), PY(mid - dhi * amp), PX(x + 12 + c), PY(mid - dlo * amp) + 1, ACC, 255);
        plo = lo; phi = hi;
      }
    }
    if (N[i].type == M_SPIN) {                                     /* the turning shape and its balls */
      int sides = spin_sides(&N[i]), balls = spin_balls(&N[i]); float cx = x + NW / 2.0f, cy = vy0 + 94, R = 86;
      for (int e = 0; e < sides; e++) {
        float a = N[i].th + e * 6.2831853f / sides, b = a + 6.2831853f / sides;
        int lit = N[i].hit > 0 && N[i].edge == e;
        line(PX(cx + R * cosf(a)), PY(cy + R * sinf(a)), PX(cx + R * cosf(b)), PY(cy + R * sinf(b)), lit ? ACC : MID, 255);
        if (lit) line(PX(cx + (R - 2) * cosf(a)), PY(cy + (R - 2) * sinf(a)), PX(cx + (R - 2) * cosf(b)), PY(cy + (R - 2) * sinf(b)), ACC, 255);
      }
      for (int q = 0; q < balls; q++) disc((int)PX(cx + N[i].bx[q] * R), (int)PY(cy + N[i].by[q] * R), (int)(6 * z + 0.5f), FG);
    }
  }
  /* cables over the panels, ports over the cables */
  for (int i = 0; i < MAXN; i++) if (N[i].used) for (int p = 0; p < TYPES[N[i].type].nin; p++) {
    int src = N[i].src[p]; if (src < 0) continue;
    int a = hot_find(H_OUT, src, N[i].sport[p]), b = hot_find(H_IN, i, p); if (a < 0 || b < 0) continue;
    float lvl = clampf(N[src].act[N[i].sport[p]], 0, 1), x0 = PX(hot[a].ax), y0 = PY(hot[a].ay), x1 = PX(hot[b].ax), y1 = PY(hot[b].ay);
    if (lvl < 0.01f) cord(x0, y0, x1, y1, DIM, 130);                 /* nothing passes: the cable is off */
    else wavecord(x0, y0, x1, y1, &N[src], N[i].sport[p], z, ACC, 160 + (int)(lvl * 95));
  }
  if (wire.on) {
    int a = hot_find(wire.kind, wire.node, wire.idx);
    if (a >= 0) {
      float px = PX(hot[a].ax), py = PY(hot[a].ay), cx = PX(cur_x), cy = PY(cur_y);
      if (wire.kind == H_OUT) cord(px, py, cx, cy, FG, 220); else cord(cx, cy, px, py, FG, 220);
    }
  }
  float pz = z < 0.6f ? 0.6f : z;
  for (int h = 0; h < nhot; h++) {
    if (hot[h].kind != H_IN && hot[h].kind != H_OUT) continue;
    int x = (int)PX(hot[h].ax), y = (int)PY(hot[h].ay);
    int under = 0;                                           /* hidden by a module drawn on top of its own */
    for (int j = hot[h].node + 1; j < MAXN; j++) under |= N[j].used && hot[h].ax > N[j].x && hot[h].ax < N[j].x + NW && hot[h].ay > N[j].y && hot[h].ay < N[j].y + node_h(&N[j]);
    if (under && h != focus) continue;
    int plugged = hot[h].kind == H_IN && N[hot[h].node].src[hot[h].idx] >= 0;
    if (hot[h].kind == H_OUT) for (int i = 0; i < MAXN; i++) if (N[i].used) for (int p = 0; p < TYPES[N[i].type].nin; p++) plugged |= N[i].src[p] == hot[h].node && N[i].sport[p] == hot[h].idx;
    int ok = wire.on && hot[h].kind != wire.kind;
    if (h == focus) disc(x, y, (int)(12 * pz), FG); else if (ok) disc(x, y, (int)(10 * pz), MID);
    disc(x, y, (int)(7 * pz), plugged ? ACC : MID); disc(x, y, (int)(3 * pz), BG);
  }
  /* cursor */
  { int cx = (int)PX(cur_x), cy = (int)PY(cur_y);
    for (int d = -1; d <= 1; d++) { line(cx - 9, cy + d, cx + 9, cy + d, BG, 255); line(cx + d, cy - 9, cx + d, cy + 9, BG, 255); }
    line(cx - 9, cy, cx + 9, cy, FG, 255); line(cx, cy - 9, cx, cy + 9, FG, 255); }

  /* top bar */
  int used = 0; for (int i = 0; i < MAXN; i++) used += N[i].used;
  rect(0, 0, SW, TOP, BG, 255); line(0, TOP - 1, SW, TOP - 1, LINE, 255);
  txt(16, 3, 2, FG, "PATCH");
  txt(130, 10, 0, DIM, "%d module%s", used, used > 1 ? "s" : "");
  txt(330, 10, 0, DIM, "zoom %d%%", (int)(zoom * 100 + 0.5f));
  if (aout_channels() > 2) txt(455, 10, 0, ACC, "%.9s %dch", aout_name(), aout_channels());
  if (mute_all) txt(260, 10, 0, ACC, "MUTED");
  rect(SW - 136, 19, 120, 3, LINE, 255); rect(SW - 136, 19, (int)(120 * clampf(peak, 0, 1)), 3, ACC, 255);

  /* bottom bar: what the buttons do here */
  rect(0, SH - BOT, SW, BOT, BG, 255); line(0, SH - BOT, SW, SH - BOT, LINE, 255);
  const char *hint = "X  add     L2  save/load     right stick  zoom     Select  help";
  if (wire.on) hint = "keep A held, release on the other end      B  cancel";
  else if (grab >= 0) hint = "left stick or d-pad moves it      release A to drop";
  else if (focus >= 0) switch (hot[focus].kind) {
    case H_IN: hint = N[hot[focus].node].src[hot[focus].idx] >= 0 ? "hold A  new cable      B  unplug" : "hold A  pull a cable from this input"; break;
    case H_OUT: hint = "hold A  pull a cable from this output      B  unplug all"; break;
    case H_KNOB: if (N[hot[focus].node].type == M_DRUMS && hot[focus].idx > 48) {
        static char th[80]; int k = hot[focus].idx;
        snprintf(th, sizeof th, "%s tune %+.0f      L1 / R1  or right stick left/right", drum_name[k - 49], (N[hot[focus].node].k[k] - 0.5f) * 24); hint = th; break;
      }
      hint = N[hot[focus].node].type == M_DRUMS && hot[focus].idx < 48 ? "A  step on / off" : N[hot[focus].node].type == M_SAMPLER && hot[focus].idx == 0 ? "A  start / stop recording" : "L1 / R1  or right stick left/right  turn the knob"; break;
    default: hint = N[hot[focus].node].type == M_OUT ? "hold A  move      X  add a module" : "hold A  move      Y  delete      X  add a module";
  }
  txt(16, SH - BOT + 10, 1, FG, "%s", hint);
  const char *sub = "";
  if (note_t > 0) sub = note;
  else if (used == 1) sub = "Only the output is here. Press X, add a VCO, then join its OUT to L.";
  else if (focus >= 0) sub = TYPES[N[hot[focus].node].type].desc;
  txt(16, SH - BOT + 44, 0, note_t > 0 ? ACC : MID, "%s", sub);

  { static unsigned seen; static float lit; if (midi_count != seen) { seen = midi_count; lit = 0.15f; } else lit -= 1.0f / 60;
    if (midi_ports()) txt(SW - 70, SH - BOT + 44, 0, lit > 0 ? ACC : DIM, "MIDI"); }
  if (menu) {
    rect(0, TOP, SW, SH - TOP, BG, 180);
    int w = 960, h = 500, x = (SW - w) / 2, y = (SH - h) / 2, cw = (w - 40) / 3;
    rect(x, y, w, h, PANEL, 255); frame(x, y, w, h, MID);
    txt(x + 24, y + 12, 1, FG, "%s", !fam ? "ADD A MODULE" : "CHOOSE THE TYPE");
    if (fam) txt(x + 310, y + 12, 1, ACC, "%s", fam_title[FAM(fam)]);
    const char *keys = fam ? "A add    B back" : "A add    B close"; txt(x + w - 24 - tw(0, keys), y + 16, 0, DIM, "%s", keys);
    for (int r = 0; fam && r < nvar[FAM(fam)]; r++) {
      const Var *v = &var[FAM(fam)][r]; int ry_ = y + 56 + r * 56;
      if (r == var_sel) { rect(x + 1, ry_, w - 2, 52, LINE, 255); rect(x + 1, ry_, 4, 52, ACC, 255); }
      txt(x + 34, ry_ + 13, 1, r == var_sel ? ACC : FG, "%s", v->name);
      txt(x + 260, ry_ + 15, 0, r == var_sel ? FG : MID, "%s", v->desc);
    }
    for (int c = 0; !fam && c < 3; c++) {
      int cx = x + 20 + c * cw;
      txt(cx + 14, y + 52, 0, DIM, "%s", cat_name[c]);
      for (int r = 0; r < cat_len(c); r++) {
        int ry_ = y + 80 + r * 40, on = c == menu_col && r == menu_row;
        if (on) { rect(cx, ry_, cw - 10, 38, LINE, 255); rect(cx, ry_, 4, 38, ACC, 255); }
        int t = cat[c][r]; txt(cx + 14, ry_ + 6, 1, on ? ACC : FG, "%s", t == F_VCO ? "VCO  >" : t == F_VCF ? "VCF  >" : t == F_SEQ ? "SEQ  >" : TYPES[t].name);
      }
    }
    if (!fam) {
      int t = cat[menu_col][menu_row];
      line(x, y + h - 52, x + w, y + h - 52, LINE, 255);
      txt(x + 24, y + h - 38, 0, FG, "%s", t < 0 ? fam_desc[FAM(t)] : TYPES[t].desc);
    }
  }
  if (files) {
    rect(0, TOP, SW, SH - TOP - BOT, BG, 200);
    int w = 640, h = 128 + (NSLOT + 1) * 44, x = (SW - w) / 2, y = TOP + (SH - TOP - BOT - h) / 2;
    rect(x, y, w, h, PANEL, 255); frame(x, y, w, h, MID);
    txt(x + 24, y + 12, 1, FG, "SAVE / LOAD");
    for (int i = 0; i <= NSLOT; i++) {
      int ry_ = y + 56 + i * 44;
      if (i == slot) { rect(x + 1, ry_, w - 2, 42, LINE, 255); rect(x + 1, ry_, 4, 42, ACC, 255); }
      if (i == NSLOT) txt(x + 34, ry_ + 8, 1, i == slot ? ACC : FG, "NEW PATCH");
      else { txt(x + 34, ry_ + 8, 1, i == slot ? ACC : FG, "PATCH %d", i + 1);
             if (slot_mods[i]) txt(x + 260, ry_ + 10, 0, FG, "%d modules", slot_mods[i]); else txt(x + 260, ry_ + 10, 0, DIM, "empty"); }
    }
    txt(x + 24, y + h - 50, 0, MID, "A load      X save here      B close");
    if (note_t > 0) txt(x + 24, y + h - 26, 0, ACC, "%s", note);
  }
  if (help) {
    static const char *t[][2] = {{"d-pad", "jump to the next port, knob or title"}, {"left stick", "move around the patch"}, {"right stick", "up / down zoom, click: see all"}, {"X", "add a module"},
      {"hold A on a port", "pull a cable, release on the other end"}, {"hold A on a title", "move the module, release to drop it"}, {"B", "unplug, or cancel"},
      {"L1 / R1", "turn the knob under the cursor"}, {"right stick L/R", "turn it smoothly"}, {"Y twice", "delete the module"},
      {"R2", "plays the BUTTON module"}, {"Start", "mute"}, {"L2", "save / load patches"}, {"Menu", "save and quit"}, {"Select + Start", "hold 2 s: save and quit"}};
    rect(110, 70, 804, 580, PANEL, 252); frame(110, 70, 804, 580, MID);
    txt(140, 86, 2, FG, "PATCH");
    for (int i = 0; i < 15; i++) { txt(140, 132 + i * 33, 1, ACC, "%s", t[i][0]); txt(340, 132 + i * 33, 1, MID, "%s", t[i][1]); }
  }
  SDL_RenderPresent(ren);
}

#include "intro.h"

/* ================= offline test: drives the app with button presses ================= */
static const char *shotdir;
static void shot(const char *name) {
  if (!shotdir) return;
  char p[500]; snprintf(p, sizeof p, "%s/%s.bmp", shotdir, name);
  SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, SW, SH, 32, SDL_PIXELFORMAT_ARGB8888);
  SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch); SDL_SaveBMP(s, p); SDL_FreeSurface(s);
}
static FILE *wav; static int wavn; static float wav_pk;
static void tick(uint32_t b) {
  prev = held; held = b; update(1.0f / 60);
  float blk[735 * 2]; render(blk, 735, 2);
  for (int i = 0; i < 1470; i++) {
    if (!isfinite(blk[i])) { printf("FAIL: not finite\n"); exit(1); }
    if (fabsf(blk[i]) > wav_pk) wav_pk = fabsf(blk[i]);
    if (wav) { short v = (short)(clampf(blk[i], -1, 1) * 32000); fwrite(&v, 2, 1, wav); wavn++; }
  }
  if (shotdir) draw_frame();
}
static void tap(uint32_t b) { tick(b); tick(0); }
static void wait_s(float s) { for (int i = 0; i < (int)(s * 60); i++) tick(0); }
static int last_of(int type) { for (int i = MAXN - 1; i >= 0; i--) if (N[i].used && N[i].type == type) return i; return -1; }
static void go(int kind, int node, int idx) {
  layout(); int h = hot_find(kind, node, idx);
  if (h < 0) { printf("FAIL: no target %d %d %d\n", kind, node, idx); exit(1); }
  cur_x = hot[h].ax; cur_y = hot[h].ay; wait_s(0.3f);
}
static void add_by_menu(int type) {
  int want = type, v = -1;                       /* a family member: open the family, then pick it */
  for (int f = 0; f < NFAM; f++) for (int r = nvar[f] - 1; r >= 0; r--) if (var[f][r].type == type) { v = r; want = FAM(f); }
  tap(B_X);
  menu_col = menu_row = 0;
  for (int c = 0; c < 3; c++) for (int r = 0; r < cat_len(c); r++) if (cat[c][r] == want) {
    for (int i = 0; i < c; i++) tap(B_RIGHT);
    for (int i = 0; i < r; i++) tap(B_DOWN);
    if (menu_col != c || menu_row != r) { printf("FAIL: menu navigation\n"); exit(1); }
    tap(B_A);
    if (v >= 0) { if (type == M_OSC) shot("2b-types"); for (int i = 0; i < v; i++) tap(B_DOWN); tap(B_A); }
    wait_s(0.2f);
    if (menu || last_of(type) < 0) { printf("FAIL: module %d not created\n", type); exit(1); }
    return;
  }
  printf("FAIL: module %d not in the menu\n", type); exit(1);
}
static void join(int s, int sp, int d, int dp) {
  go(H_OUT, s, sp); tick(B_A);
  layout(); int h = hot_find(H_IN, d, dp); if (h < 0) { printf("FAIL: no input %d %d\n", d, dp); exit(1); }
  cur_x = hot[h].ax; cur_y = hot[h].ay; for (int i = 0; i < 18; i++) tick(B_A); tick(0);
  if (N[d].src[dp] != s) { printf("FAIL: cable %d.%d -> %d.%d\n", s, sp, d, dp); exit(1); }
}
static void level(const char *what, int want_sound) {
  wav_pk = 0; wait_s(2);
  printf("%-34s peak %.3f  %s\n", what, wav_pk, (wav_pk > 0.01f) == want_sound ? "ok" : "FAIL");
  if ((wav_pk > 0.01f) != want_sound) exit(1);
}
static void script(void) {
  int out = last_of(M_OUT);
  { intro_start(); float blk[735 * 2], pk = 0, bad = 0;                /* the intro: sound, pictures, and it ends */
    static const float at[] = {0.8f, 1.5f, 1.86f, 2.9f}; int a = 0;
    for (int f = 0; f < 260; f++) {
      intro_render(blk, 735, 2); for (int i = 0; i < 1470; i++) { bad += !isfinite(blk[i]); pk = fmaxf(pk, fabsf(blk[i])); }
      intro_step(1.0f / 60);
      if (shotdir && intro_t >= 0) { intro_draw(); if (a < 4 && intro_t >= at[a]) { char n[24]; snprintf(n, sizeof n, "0-intro%d", a++); shot(n); } }
    }
    printf("%-34s peak %.3f %s\n", "intro plays, then leaves", pk, !bad && pk > 0.1f && pk <= 1 && intro_t < 0 && intro_n < 0 ? "ok" : "FAIL");
    intro_start(); intro_render(blk, 735, 2); intro_skip(); for (int f = 0; f < 120; f++) intro_render(blk, 735, 2);
    printf("%-34s %s\n", "a button skips the intro", intro_t < 0 && intro_n < 0 ? "ok" : "FAIL"); }
  wait_s(0.2f); level("output alone is silent", 0); shot("1-start");
  tap(B_X); wait_s(0.2f); shot("2-menu"); tap(B_B);
  cur_x = 120; cur_y = 270; add_by_menu(M_OSC); int osc = last_of(M_OSC);
  join(osc, 0, out, 0); level("VCO -> OUTPUT", 1); shot("3-first-sound");
  go(H_IN, out, 0); tap(B_B); wait_s(0.1f); level("unplugged", 0);
  cur_x = 420; cur_y = 200; add_by_menu(M_FILTER); int flt = last_of(M_FILTER);
  cur_x = 420; cur_y = 560; add_by_menu(M_CLOCK); int ck = last_of(M_CLOCK);
  cur_x = 90; cur_y = 700; add_by_menu(M_SEQ); int sq = last_of(M_SEQ);
  cur_x = 760; cur_y = 600; add_by_menu(M_ENV); int env = last_of(M_ENV);
  cur_x = 760; cur_y = 200; add_by_menu(M_VCA); int vca = last_of(M_VCA);
  /* tidy positions for the picture */
  N[osc].x = 260; N[osc].y = 60; N[flt].x = 520; N[flt].y = 60; N[vca].x = 780; N[vca].y = 60; N[out].x = 1040; N[out].y = 60;
  N[ck].x = 30; N[ck].y = 420; N[sq].x = 30; N[sq].y = 40; N[env].x = 520; N[env].y = 380; cam_x = cam_y = 0;
  N[osc].k[1] = 2.0f / 3;
  join(ck, 0, sq, 0); join(sq, 0, osc, 0); join(sq, 1, env, 0); join(osc, 0, flt, 0); join(flt, 0, vca, 0); join(env, 0, vca, 1); join(env, 0, flt, 1); join(vca, 0, out, 0);
  level("sequence through filter and VCA", 1);
  { go(H_OUT, osc, 0); tap(B_A); int tapped = !wire.on && N[flt].src[0] == osc;           /* a tap leaves no cable hanging */
    go(H_OUT, ck, 0); tick(B_A); cur_x += 3000; tick(B_A); tick(0); int away = !wire.on;
    printf("%-34s %s\n", "releasing A elsewhere drops it", tapped && away ? "ok" : "FAIL"); }
  go(H_KNOB, flt, 0); float before = N[flt].k[0]; tap(B_L1); tap(B_L1);
  printf("%-34s %s\n", "L1 turns the knob", N[flt].k[0] < before ? "ok" : "FAIL");
  cam_x = 0; cur_x = 620; cur_y = 110; wait_s(0.6f); shot("4-patch");
  help = 1; held = B_SEL; tick(B_SEL); shot("5-help"); tick(0);
  go(H_TITLE, flt, 0); tap(B_Y); shot("6-delete"); tap(B_Y);
  printf("%-34s %s\n", "Y twice deletes", !N[flt].used && N[vca].src[0] < 0 ? "ok" : "FAIL");
  /* save, clear, reload */
  patch_save(savepath); int n0 = 0, c0 = 0, n1 = 0, c1 = 0;
  for (int i = 0; i < MAXN; i++) if (N[i].used) { n0++; for (int p = 0; p < TYPES[N[i].type].nin; p++) c0 += N[i].src[p] >= 0; }
  patch_clear(); patch_load(savepath);
  for (int i = 0; i < MAXN; i++) if (N[i].used) { n1++; for (int p = 0; p < TYPES[N[i].type].nin; p++) c1 += N[i].src[p] >= 0; }
  printf("%-34s %d/%d modules, %d/%d cables %s\n", "save and reload", n1, n0, c1, c0, n0 == n1 && c0 == c1 ? "ok" : "FAIL");
  /* sampler: record a cable, then the microphone, play, save, reload */
  { patch_clear(); int o = last_of(M_OUT), q = node_add(M_OSC, 100, 100), e = node_add(M_ENV, 500, 100);
    cable(q, 0, o, 0); cable(e, 0, o, 1); wait_s(0.5f);
    printf("%-34s %s\n", "cables light only with signal", N[q].act[0] > 0.3f && N[e].act[0] < 0.01f ? "ok" : "FAIL");
    cur_x = 500; cur_y = 300; wait_s(0.5f); shot("9-cables"); }
  { patch_clear(); int o = last_of(M_OUT);
    cur_x = 300; cur_y = 100; add_by_menu(M_SAMPLER); int sm = last_of(M_SAMPLER), v = node_add(M_OSC, 30, 400);
    cable(v, 0, sm, 2); go(H_KNOB, sm, 0); tap(B_A); wait_s(1); tap(B_A); uncable(sm, 2);
    cable(sm, 0, o, 0); level("SAMPLER plays what came in", 1);
    patch_save(savepath); patch_clear(); patch_load(savepath); level("SAMPLER kept after reload", 1);
    sm = last_of(M_SAMPLER); o = last_of(M_OUT);
    { int b = node_add(M_BUTTON, 40, 600), src = node_add(M_OSC, 40, 800); cable(b, 0, sm, 3); cable(src, 0, sm, 2); wait_s(0.1f);
      for (int f = 0; f < 60; f++) tick(B_R2); int on = N[sm].k[0] > 0.5f; wait_s(0.5f);
      float secs = N[sm].smp_len / (float)SR;
      printf("%-34s %.2f s %s\n", "REC jack records while high", secs, on && N[sm].k[0] < 0.5f && secs > 0.9f && secs < 1.1f ? "ok" : "FAIL");
      node_del(b); node_del(src); }
    float mic[735]; for (int i = 0; i < 735; i++) mic[i] = 0.02f * sinf(i * 6.2831853f * 6 / 735);
    N[sm].k[0] = 1; for (int f = 0; f < 60; f++) { mic_push(mic, 735); tick(0); } N[sm].k[0] = 0; wait_s(0.2f);
    printf("%-34s %.2f s %s\n", "SAMPLER records the microphone", N[sm].smp_len / (float)SR, N[sm].smp_len > SR / 2 ? "ok" : "FAIL");
    level("quiet mic is brought up", 1);
    cur_x = 300; cur_y = 100; wait_s(0.5f); shot("8-sampler");
  }
  /* each new source and filter is heard on its own */
  for (int t = M_SUPER; t <= M_COMB; t++) {
    patch_clear(); int o = last_of(M_OUT), n = node_add(t, 100, 100), ck = node_add(M_CLOCK, 100, 600), v = node_add(M_OSC, 400, 600);
    N[v].k[1] = 2.0f / 3;
    if (t == M_PLUCK) cable(ck, 0, n, 1);
    if (t == M_LADDER || t == M_VOWEL || t == M_COMB) cable(v, 0, n, 0);
    cable(n, 0, o, 0); level(TYPES[t].name, 1);
  }
  /* every type offered at creation is really created with that setting */
  for (int f = 0; f < NFAM; f++) for (int r = 0; r < nvar[f]; r++) {
    patch_clear(); tap(B_X); menu_col = f; menu_row = f == 2 ? 4 : 0; tap(B_A);
    for (int i = 0; i < r; i++) tap(B_DOWN);
    tap(B_A);
    const Var *v = &var[f][r]; int n = last_of(v->type);
    if (n < 0 || (v->knob >= 0 && fabsf(N[n].k[v->knob] - v->val) > 1e-3f)) { printf("FAIL: type %s\n", v->name); exit(1); }
  }
  printf("%-34s ok\n", "18 types chosen at creation");
  /* the new sequencers play a voice: SEQ -> pitch and envelope */
  for (int t = M_SEQ16; t <= M_SPIN; t++) {
    patch_clear(); int o = last_of(M_OUT), q = node_add(t, 40, 40), v = node_add(M_OSC, 300, 40), e = node_add(M_ENV, 300, 420), a = node_add(M_VCA, 560, 40);
    if (TYPES[t].nin) { int ck = node_add(M_CLOCK, 40, 700); cable(ck, 0, q, 0); }
    cable(q, 0, v, 0); cable(q, 1, e, 0); cable(v, 0, a, 0); cable(e, 0, a, 1); cable(a, 0, o, 0);
    level(TYPES[t].name, 1);
    int notes = 0, gates = 0, last = 0; float seen[64];
    for (int f = 0; f < 600; f++) { tick(0); float p = N[q].out[0]; int g = N[q].out[1] > 0.5f, k = 0; gates += g && !last; last = g; while (k < notes && seen[k] != p) k++; if (k == notes && notes < 64) seen[notes++] = p; }
    printf("%-34s %d notes, %d gates %s\n", "  in ten seconds", notes, gates, notes >= 3 && gates >= 5 ? "ok" : "FAIL");
  }
  /* the drum machine */
  { patch_clear(); int o = last_of(M_OUT); cur_x = 420; cur_y = 100; zoom = zoom_t = 1; add_by_menu(M_DRUMS); int dr = last_of(M_DRUMS);
    int ck = node_add(M_CLOCK, 40, 60); N[dr].x = 320; N[dr].y = 20; N[ck].k[1] = 0.6f; cable(ck, 0, dr, 0); cable(dr, 0, o, 0); level("DRUMS", 1);
    layout(); go(H_KNOB, dr, 1); tap(B_A); int on = N[dr].k[1] > 0.5f; tap(B_A);
    for (int k = 0; k < 48; k++) N[dr].k[k] = 0; wait_s(1); level("DRUMS with no step is silent", 0);
    printf("%-34s %s\n", "A toggles a drum step", on && N[dr].k[1] < 0.5f ? "ok" : "FAIL");
    { int b = node_add(M_BUTTON, 40, 500), ok = 1; uncable(dr, 0);
      for (int p = 1; p < 4; p++) {
        cable(b, 0, dr, p); wait_s(1); float blk[64 * 2], pk[4] = {0};
        tick(B_R2); for (int t = 0; t < 20; t++) { render(blk, 64, 2); for (int c = 1; c < 4; c++) pk[c] = fmaxf(pk[c], fabsf(N[dr].out[c])); } tick(0);
        for (int c = 1; c < 4; c++) ok &= (pk[c] > 0.02f) == (c == p);
        uncable(dr, p);
      }
      printf("%-34s %s\n", "each TRIG fires only its part", ok ? "ok" : "FAIL"); node_del(b); }
    { float blk[2], ph[2][2]; int flips[2][2];                       /* TUNE: kick and hat cross zero more, the snare tone runs faster */
      for (int r = 0; r < 2; r++) {
        for (int c = 0; c < 3; c++) N[dr].k[49 + c] = r;
        N[dr].s[2] = N[dr].s[4] = N[dr].s[5] = 1; N[dr].s[3] = 0; N[dr].ph = N[dr].ph2 = 0;
        float last[2] = {0}; flips[r][0] = flips[r][1] = 0;
        for (int t = 0; t < 4000; t++) {
          render(blk, 1, 1); if (t == 99) ph[r][0] = N[dr].ph2;
          for (int c = 0; c < 2; c++) { float v = N[dr].out[c ? 3 : 1]; flips[r][c] += v * last[c] < 0; if (v) last[c] = v; }
        }
      }
      for (int c = 0; c < 3; c++) N[dr].k[49 + c] = 0.5f;
      printf("%-34s %s\n", "TUNE raises each part", flips[1][0] > flips[0][0] && flips[1][1] > flips[0][1] && ph[1][0] > ph[0][0] ? "ok" : "FAIL"); }
    cable(ck, 0, dr, 0);
    for (int k = 0; k < 48; k++) N[dr].k[k] = TYPES[M_DRUMS].def[k];
    N[dr].k[35] = 1; N[dr].k[51] = 0.75f; patch_save(savepath); patch_clear(); patch_load(savepath);
    printf("%-34s %s\n", "drum pattern survives reload", N[last_of(M_DRUMS)].k[35] > 0.5f && N[last_of(M_DRUMS)].k[0] > 0.5f && N[last_of(M_DRUMS)].k[1] < 0.5f && fabsf(N[last_of(M_DRUMS)].k[51] - 0.75f) < 1e-3f ? "ok" : "FAIL");
    cam_x = cam_y = 0; N[last_of(M_DRUMS)].x = 320; go(H_KNOB, last_of(M_DRUMS), 49); tap(B_R1); tap(B_R1); tap(B_R1); printf("%-34s %s\n", "L1 / R1 on the word KICK tunes it", fabsf(N[last_of(M_DRUMS)].k[49] - 0.625f) < 1e-3f ? "ok" : "FAIL"); go(H_KNOB, last_of(M_DRUMS), 50); shot("19-drums"); }
  /* a saved patch comes back whole, with every kind of module */
  { patch_clear(); for (int t = 1; t < M_COUNT; t++) node_add(t, 40, 40);
    N[last_of(M_SEQ16)].k[15] = 0.75f;
    patch_save(savepath); patch_clear(); patch_load(savepath);
    int n = 0; for (int i = 0; i < MAXN; i++) n += N[i].used;
    printf("%-34s %d/%d %s\n", "every module survives reload", n, M_COUNT, n == M_COUNT && fabsf(N[last_of(M_SEQ16)].k[15] - 0.75f) < 1e-3f ? "ok" : "FAIL"); }
  { patch_clear(); node_add(M_SEQ16, 40, 60); int sp = node_add(M_SPIN, 300, 60), tu = node_add(M_TURING, 560, 60), ck = node_add(M_CLOCK, 560, 450);
    cable(ck, 0, tu, 0); cable(ck, 0, last_of(M_SEQ16), 0); N[last_of(M_OUT)].x = 800; (void)sp;
    cam_x = cam_y = 0; cur_x = 900; cur_y = 500; wait_s(3); shot("10-sequencers");
    tap(B_X); menu_col = 2; menu_row = 4; tap(B_A); shot("11-seq-types"); tap(B_X); }
  /* eight jacks: each input reaches its own channel, and nothing is lost in stereo */
  { patch_clear(); int o = last_of(M_OUT), q = node_add(M_OSC, 100, 100), ok = 1; float blk[512 * 8];
    for (int k = 0; k < 8; k++) {
      cable(q, 0, o, k);
      for (int r = 0; r < 20; r++) render(blk, 512, 8);
      for (int c = 0; c < 8; c++) { float pk = 0; for (int i = 0; i < 512; i++) pk = fmaxf(pk, fabsf(blk[i * 8 + c])); ok &= (pk > 0.01f) == (c == k); }
      for (int r = 0; r < 20; r++) render(blk, 512, 2);
      float l = 0, rr = 0; for (int i = 0; i < 512; i++) { l = fmaxf(l, fabsf(blk[i * 2])); rr = fmaxf(rr, fabsf(blk[i * 2 + 1])); }
      ok &= k == 0 ? l > 0.01f && rr > 0.01f : k & 1 ? rr > 0.01f : l > 0.01f;
      uncable(o, k);
    }
    printf("%-34s %s\n", "8 outputs, each on its jack", ok ? "ok" : "FAIL");
    cable(q, 0, o, 6); cur_x = 700; cur_y = 300; zoom = zoom_t = 1; cam_x = cam_y = 0; wait_s(0.5f); shot("14-outputs"); }
  /* the mixer grows to 8 inputs and drops the cables of the ones taken away */
  { patch_clear(); int o = last_of(M_OUT), mx = node_add(M_MIXER, 300, 60), q = node_add(M_OSC, 20, 60); cable(mx, 0, o, 0);
    int three = node_nin(&N[mx]) == 3;
    cur_x = 400; cur_y = 100; zoom = zoom_t = 1; go(H_KNOB, mx, 8); for (int i = 0; i < 8; i++) tap(B_R1);
    int eight = node_nin(&N[mx]) == 8; layout(); int has = hot_find(H_IN, mx, 7) >= 0 && hot_find(H_KNOB, mx, 7) >= 0;
    join(q, 0, mx, 7); level("MIXER input 8 is heard", 1); cam_x = cam_y = 0; cur_x = 420; cur_y = 300; wait_s(0.5f); shot("15-mixer");
    go(H_KNOB, mx, 8); for (int i = 0; i < 8; i++) tap(B_L1); layout();
    printf("%-34s %s\n", "MIXER inputs from 2 to 8", three && eight && has && node_nin(&N[mx]) == 2 && N[mx].src[7] < 0 && hot_find(H_IN, mx, 2) < 0 ? "ok" : "FAIL"); }
  /* mixer send and return */
  { patch_clear(); int o = last_of(M_OUT), mx = node_add(M_MIXER, 300, 60), q = node_add(M_OSC, 20, 60), fx = node_add(M_DELAY, 620, 420);
    cable(mx, 0, o, 0); cable(q, 0, mx, 0); wait_s(0.5f);
    int dry = N[mx].act[1] < 0.01f;
    N[mx].k[9] = 1; cable(mx, 1, fx, 0); cable(fx, 0, mx, 8); wait_s(1);
    printf("%-34s %s\n", "MIXER send follows its amount", dry && N[mx].act[1] > 0.2f && N[fx].act[0] > 0.1f ? "ok" : "FAIL");
    N[mx].k[0] = 0; N[mx].k[9] = 0; uncable(fx, 0); uncable(mx, 8); wait_s(1); cable(q, 0, mx, 8); level("MIXER return is heard", 1);
    N[mx].k[17] = 0; wait_s(1); level("RETURN LEVEL at zero is silent", 0);
    N[mx].k[0] = 0.7f; N[mx].k[9] = 0.5f; N[mx].k[17] = 0.7f; uncable(mx, 8); cable(mx, 1, fx, 0); cable(fx, 0, mx, 8);
    cable(fx, 1, mx, 9); cable(mx, 2, o, 1);
    cam_x = cam_y = 0; zoom = zoom_t = 1; cur_x = 250; cur_y = 400; wait_s(0.5f); shot("16-send"); }
  /* ping-pong: one click comes back on the left, then on the right */
  { patch_clear(); int fx = node_add(M_DELAY, 300, 60), bt = node_add(M_BUTTON, 40, 60); cable(bt, 0, fx, 0);
    N[fx].k[0] = 0.6f; N[fx].k[1] = 0.6f; N[fx].k[2] = 1; wait_s(3);
    float blk[64 * 2]; tick(B_R2); tick(0);
    int T = (int)(0.01f * powf(150, 0.6f) * SR), first[2] = {-1, -1};
    for (int t = 0; t < 3 * T; t += 64) { render(blk, 64, 2); for (int c = 0; c < 2; c++) if (first[c] < 0 && t > T / 2 && fabsf(N[fx].out[c]) > 0.2f) first[c] = t; }
    printf("%-34s %d %d %s\n", "DELAY ping-pong left then right", first[0], first[1], first[0] >= 0 && first[1] > first[0] + T / 2 ? "ok" : "FAIL"); }
  /* a SCOPE passes its input through and shows it */
  { patch_clear(); int o = last_of(M_OUT), q = node_add(M_OSC, 40, 60); cur_x = 420; cur_y = 100; zoom = zoom_t = 1;
    add_by_menu(M_SCOPE); int sc = last_of(M_SCOPE); N[sc].x = 340; N[sc].y = 60; N[q].k[1] = 2.0f / 3;
    cable(q, 0, sc, 0); cable(sc, 0, o, 0); level("SCOPE passes the signal", 1);
    cam_x = cam_y = 0; cur_x = 250; cur_y = 500; wait_s(0.5f); shot("18-scope"); }
  /* MIDI: keyboard in, clock in, notes out */
  { patch_clear(); unsigned char msg[3]; while (midi_out_pop(msg)) {}
    int o = last_of(M_OUT), mi = node_add(M_MIDIIN, 40, 40), q = node_add(M_OSC, 300, 40), e = node_add(M_ENV, 300, 420), a = node_add(M_VCA, 560, 40);
    cable(mi, 0, q, 0); cable(mi, 1, e, 0); cable(q, 0, a, 0); cable(e, 0, a, 1); cable(a, 0, o, 0);
    level("MIDI IN silent without notes", 0);
    midi_event(0x90, 60, 100); wav_pk = 0; wait_s(0.1f); int on = N[mi].out[0] == 1.0f && N[mi].out[1] == 1 && wav_pk > 0.01f;
    midi_event(0x80, 60, 0); wait_s(0.1f);
    midi_event(0xB0, 1, 127); wait_s(0.1f);
    printf("%-34s %s\n", "MIDI note and controller in", on && N[mi].out[1] == 0 && N[mi].out[3] == 1 ? "ok" : "FAIL");
    int ck = node_add(M_CLOCK, 40, 700); N[ck].k[2] = 1; N[ck].k[1] = 0; wait_s(0.1f);
    int idle = N[ck].out[0] == 0; midi_event(0xFA, 0, 0); float blk[64 * 2]; int pulses_ = 0, was = 0;
    for (int t = 0; t < 96; t++) { midi_event(0xF8, 0, 0); render(blk, 64, 2); int g = N[ck].out[0] > 0.5f; pulses_ += g && !was; was = g; }
    printf("%-34s %d pulses %s\n", "CLOCK follows MIDI (4 beats)", pulses_, idle && pulses_ == 4 ? "ok" : "FAIL");
    int bt = node_add(M_BUTTON, 600, 500), mo = node_add(M_MIDIOUT, 860, 500); cable(bt, 0, mo, 1); while (midi_out_pop(msg)) {}
    tick(B_R2); int s1 = midi_out_pop(msg) && msg[0] == 0x90 && msg[1] == 48 && msg[2] > 90;
    tick(0); int s2 = midi_out_pop(msg) && msg[0] == 0x80 && msg[1] == 48;
    tick(B_R2); midi_out_pop(msg); node_del(mo); int s3 = midi_out_pop(msg) && msg[0] == 0x80; tick(0);
    printf("%-34s %s\n", "MIDI OUT note on, off, on delete", s1 && s2 && s3 ? "ok" : "FAIL");
    cam_x = cam_y = 0; zoom = zoom_t = 1; node_add(M_MIDIOUT, 560, 340); wait_s(0.3f); shot("17-midi"); }
  /* Select + Start */
  { int was = mute_all;
    for (int i = 0; i < 90; i++) tick(B_SEL | B_START); int early = quit; tick(0);
    for (int i = 0; i < 130; i++) tick(B_SEL | B_START); int late = quit; tick(0); quit = 0;
    int same = mute_all == was; tap(B_START); int toggled = mute_all != was; tap(B_START);
    printf("%-34s %s\n", "Select + Start 2 s quits", !early && late && same && toggled ? "ok" : "FAIL"); }
  /* clock tempo from 0 to 1000 */
  { patch_clear(); int ck = node_add(M_CLOCK, 300, 100); char v[24];
    cur_x = 400; cur_y = 200; zoom = zoom_t = 1; wait_s(0.3f); go(H_KNOB, ck, 0);
    knob_text(M_CLOCK, 0, N[ck].k[0], v, sizeof v); int def = !strcmp(v, "120");
    tap(B_R1); knob_text(M_CLOCK, 0, N[ck].k[0], v, sizeof v); int one = !strcmp(v, "121");
    for (int i = 0; i < 600; i++) tick(B_R1); tick(0); knob_text(M_CLOCK, 0, N[ck].k[0], v, sizeof v); int top = !strcmp(v, "1000");
    rx = -1; for (int i = 0; i < 300; i++) tick(0); rx = 0; knob_text(M_CLOCK, 0, N[ck].k[0], v, sizeof v); int bottom = !strcmp(v, "0");
    int quiet = 1; for (int i = 0; i < 60; i++) { tick(0); quiet &= N[ck].out[0] == 0; }
    printf("%-34s %s\n", "BPM 0 to 1000", def && one && top && bottom && quiet ? "ok" : "FAIL");
    FILE *f = fopen(savepath, "w"); fprintf(f, "n 0 OUTPUT 10 10 0.7\nn 1 CLOCK 300 10 0.4 0.6\n"); fclose(f); patch_load(savepath);
    knob_text(M_CLOCK, 0, N[last_of(M_CLOCK)].k[0], v, sizeof v);
    printf("%-34s %s\n", "old patch keeps its tempo", !strcmp(v, "120") ? "ok" : "FAIL"); }
  /* save and load slots, with the buttons */
  { patch_clear(); int o = last_of(M_OUT), q = node_add(M_OSC, 100, 100), sm = node_add(M_SAMPLER, 100, 500);
    cable(q, 0, o, 0); for (int i = 0; i < 100; i++) N[sm].smp[i] = 0.5f; N[sm].smp_len = 100;
    tap(B_L2); tap(B_DOWN); tap(B_DOWN); tap(B_X); shot("13-files"); tap(B_B);
    patch_clear(); tap(B_L2); tap(B_UP); tap(B_DOWN); slot = 2; tap(B_A); tap(B_A);
    o = last_of(M_OUT); q = last_of(M_OSC); sm = last_of(M_SAMPLER);
    printf("%-34s %s\n", "save then load a slot", q >= 0 && sm >= 0 && N[o].src[0] == q && N[sm].smp_len == 100 && !files ? "ok" : "FAIL");
    tap(B_L2); slot = NSLOT; tap(B_A); tap(B_A);
    int c = 0; for (int i = 0; i < MAXN; i++) c += N[i].used;
    printf("%-34s %s\n", "new patch is output only", c == 1 ? "ok" : "FAIL"); }
  /* the canvas has no edges */
  { patch_clear(); cur_x = 300; cur_y = 300; lx = -1; ly = -1; for (int i = 0; i < 400; i++) tick(0); lx = ly = 0; wait_s(0.3f);
    int q = add_module(M_OSC); lx = -1; for (int i = 0; i < 60; i++) tick(B_A); lx = 0; tick(0);
    int dx = N[q].x; lx = -1; for (int i = 0; i < 20; i++) tick(0); lx = 0;
    printf("%-34s %s\n", "releasing A drops the module", grab < 0 && N[q].x == dx ? "ok" : "FAIL");
    go(H_TITLE, q, 0);
    int ok = N[q].x < -3000 && N[q].y < -2000; int qx = N[q].x, qy = N[q].y;
    patch_save(savepath); patch_clear(); patch_load(savepath); q = last_of(M_OSC);
    printf("%-34s %d,%d %s\n", "move and keep far modules", qx, qy, ok && N[q].x == qx && N[q].y == qy ? "ok" : "FAIL");
    tap(B_R3); wait_s(0.3f); shot("12-far");
    int seen = 1; for (int i = 0; i < MAXN; i++) if (N[i].used) { float x = (N[i].x - cam_x) * zoom, y = (N[i].y - cam_y) * zoom; seen &= x >= 0 && x < SW && y >= 0 && y < SH - TOP - BOT; }
    printf("%-34s zoom %.0f%% %s\n", "see all shows far modules", zoom * 100, seen ? "ok" : "FAIL"); zoom_t = 1; wait_s(0.3f); }
  /* sticks browse the module menu */
  { patch_clear(); tap(B_X); menu_col = menu_row = 0; float x0 = cur_x;
    ly = 1; tick(0); ly = 0; tick(0); int down = menu_row == 1 && menu_col == 0;
    lx = 1; tick(0); lx = 0; tick(0); int right = menu_col == 1;
    ry = -1; tick(0); ry = 0; tick(0); int up = menu_row == 0 && menu_col == 1;
    lx = -1; for (int i = 0; i < 5; i++) tick(0); lx = 0; tick(0); int once = menu_col == 0;
    printf("%-34s %s\n", "sticks browse the module menu", down && right && up && once && cur_x == x0 ? "ok" : "FAIL");
    tap(B_B); }
  /* sticks: right stick zooms, click shows everything */
  float z0 = zoom; ry = 1; for (int i = 0; i < 60; i++) tick(0); ry = 0; wait_s(0.5f);
  printf("%-34s %s\n", "right stick down zooms out", zoom < z0 * 0.7f ? "ok" : "FAIL");
  float x0 = cur_x; lx = 1; for (int i = 0; i < 20; i++) tick(0); lx = 0;
  printf("%-34s %s\n", "left stick moves", cur_x > x0 + 100 ? "ok" : "FAIL");
  patch_clear(); patch_load(savepath);
  N[node_add(M_SUPER, 40, 640)].k[1] = 0.5f; node_add(M_LADDER, 300, 640); node_add(M_VOWEL, 560, 640); node_add(M_FM, 820, 640); node_add(M_PLUCK, 1040, 420); node_add(M_COMB, 1300, 200);
  tap(B_R3); wait_s(0.5f); shot("7-zoomed-out");
  zoom_t = 1; wait_s(0.5f);
  /* every module at once, fed back into itself */
  patch_clear(); for (int t = 1; t < M_COUNT; t++) node_add(t, 0, 0);
  srand(1);
  for (int it = 0; it < 400; it++) {
    for (int c = 0; c < 6; c++) {
      int s = rand() % MAXN, d = rand() % MAXN;
      if (N[s].used && N[d].used && TYPES[N[s].type].nout && TYPES[N[d].type].nin) cable(s, rand() % TYPES[N[s].type].nout, d, rand() % TYPES[N[d].type].nin);
    }
    for (int i = 0; i < MAXN; i++) if (N[i].used) N[i].k[rand() % MAXK] = (rand() % 101) / 100.0f;
    float blk[735 * 2]; button_gate = it & 8; render(blk, 735, 2);
    for (int i = 0; i < 1470; i++) if (!isfinite(blk[i]) || fabsf(blk[i]) > 1) { printf("FAIL: bad sample in random patch %d\n", it); exit(1); }
  }
  printf("%-34s ok\n", "400 random patches, finite output");
}

int main(int argc, char **argv) {
  int full = 0; const char *test = NULL;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--fullscreen")) full = 1;
    else if (!strcmp(argv[i], "--shots") && i + 1 < argc) shotdir = argv[++i];
    else if (!strcmp(argv[i], "--test") && i + 1 < argc) test = argv[++i];
  }
  dsp_init();
  const char *sp = getenv("PATCH_SAVE"); snprintf(savepath, sizeof savepath, "%s", sp ? sp : "patch.dat");
  if (test) { wav = fopen(test, "wb"); if (wav) fseek(wav, 44, SEEK_SET); script();
    int ds = wavn * 2, v = 36 + ds; short s = 1; rewind(wav); fwrite("RIFF", 1, 4, wav); fwrite(&v, 4, 1, wav); fwrite("WAVEfmt ", 1, 8, wav); v = 16; fwrite(&v, 4, 1, wav);
    fwrite(&s, 2, 1, wav); s = 2; fwrite(&s, 2, 1, wav); v = SR; fwrite(&v, 4, 1, wav); v = SR * 4; fwrite(&v, 4, 1, wav); s = 4; fwrite(&s, 2, 1, wav); s = 16; fwrite(&s, 2, 1, wav); fwrite("data", 1, 4, wav); fwrite(&ds, 4, 1, wav); fclose(wav);
    return 0; }
  if (!shotdir && patch_load(savepath)) { int c = 0; for (int i = 0; i < MAXN; i++) c += N[i].used; if (c > 1) fit_all(); }   /* open on the patch, wherever it is */
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
  TTF_Init(); SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");   /* smooth text when zoomed out */
  SDL_Window *win = SDL_CreateWindow("PATCH", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, (full || shotdir) ? SW : SW * 3 / 4, (full || shotdir) ? SH : SH * 3 / 4, SDL_WINDOW_RESIZABLE | (full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
  ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC) : NULL; if (!ren && win) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
  if (!ren) { fprintf(stderr, "render: %s\n", SDL_GetError()); return 1; }
  SDL_RenderSetLogicalSize(ren, SW, SH); SDL_ShowCursor(SDL_DISABLE);
  static const char *fp[] = {"font.ttf", "../font.ttf", "/System/Library/Fonts/Supplemental/Arial.ttf", NULL};
  for (int s = 0; s < 3; s++) for (int p = 0; fp[p] && !fnt[s]; p++) fnt[s] = TTF_OpenFont(fp[p], fsz[s]);
  if (!fnt[0]) { fprintf(stderr, "no font\n"); return 1; }
  if (shotdir) { script(); return 0; }
  aout_init(intro_render); intro_start(); aout_open("");
  midi_start(midi_in_cb, midi_out_pop);
  Uint32 last = SDL_GetTicks(), saved = last;
  while (!quit) {
    SDL_Event e; while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) quit = 1; else if (e.type == SDL_CONTROLLERDEVICEREMOVED && pad) { SDL_GameControllerClose(pad); pad = NULL; } }
    Uint32 nw = SDL_GetTicks(); float dt = (nw - last) / 1000.0f; if (dt > 0.1f) dt = 0.1f; last = nw;
    aout_poll("");
    if (intro_t >= 0) {                                        /* the intro: a new press skips it and does nothing else */
      prev = held; poll_input(); intro_step(dt);
      if (held & ~prev) intro_skip();
      if (intro_t >= 0) { intro_draw(); continue; }
    }
    prev = held; poll_input(); update(dt); mic_update(); draw_frame();
    if (dirty && nw - saved > 5000) { patch_save(savepath); dirty = 0; saved = nw; }
  }
  aout_lock(); midi_all_off(); aout_unlock(); midi_stop();
  aout_close(); patch_save(savepath); SDL_Quit();
  return 0;
}
