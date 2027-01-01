/* ED SATURA intro: the name in thin capitals on black, one line, then PATCH. Any button skips it.
 * Included by main.c after its drawing helpers. */
#define INTRO_LEN 3.2f

static float intro_t = -1;                     /* seconds, < 0: not playing */
static volatile int intro_n = -1;              /* sound position in samples, < 0: silent */
static volatile int intro_cut;                 /* skipped: the sound dies quickly */

static float ease(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }

/* a word centred on the screen, its letters set wide apart */
static void spaced(const char *s, int size, int y, int gap, Col c) {
  int w = -gap; char one[2] = {0, 0};
  for (int i = 0; s[i]; i++) { one[0] = s[i]; w += tw(size, one) + gap; }
  for (int i = 0, x = (SW - w) / 2; s[i]; i++) { one[0] = s[i]; txt(x, y, size, c, "%s", one); x += tw(size, one) + gap; }
}
static Col shade(Col c, float a) {             /* towards the black behind */
  Col r = {(Uint8)(8 + (c.r - 8) * a), (Uint8)(8 + (c.g - 8) * a), (Uint8)(10 + (c.b - 10) * a)}; return r;
}

static void intro_draw(void) {
  float t = intro_t, out = 1 - ease((t - (INTRO_LEN - 0.6f)) / 0.6f);
  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
  color((Col){8, 8, 10}, 255); SDL_RenderClear(ren);
  float name = ease((t - 0.35f) / 0.9f) * out, rule = ease((t - 0.1f) / 1.3f), sub_ = ease((t - 1.35f) / 0.7f) * out;
  int half = (int)(230 * rule);
  if (half > 0) rect(SW / 2 - half, 392, half * 2, 1, shade(ACC, out), 255);
  spaced("ED SATURA", 2, 338, 22, shade((Col){232, 232, 234}, name));
  spaced("PATCH", 0, 416, 14, shade((Col){138, 140, 146}, sub_));
  SDL_RenderPresent(ren);
}

static void intro_start(void) { intro_t = 0; intro_cut = 0; intro_n = 0; }
static void intro_skip(void) { intro_t = -1; intro_cut = 1; }
static void intro_step(float dt) { if (intro_t >= 0 && (intro_t += dt) >= INTRO_LEN) intro_t = -1; }

/* sound: a low chord that swells and leaves, quietly; the patch fades in under its end */
static void intro_render(float *out, int frames, int nch) {
  render(out, frames, nch);
  if (intro_n < 0) return;
  static double ph[3]; static float gain, patch_g;
  static const float chord[3] = {55, 110, 164.81f}, level[3] = {0.16f, 0.09f, 0.045f};
  if (intro_n == 0) { gain = 1; patch_g = 0; for (int i = 0; i < 3; i++) ph[i] = 0; }
  for (int i = 0; i < frames; i++) {
    float t = intro_n / (float)SR, y = 0, env = ease(t / 1.2f) * (1 - ease((t - 1.9f) / 1.2f));
    if (intro_cut) { gain *= 0.996f; patch_g += 0.002f; }
    for (int c = 0; c < 3; c++) { ph[c] += chord[c] / SR; y += sinf(6.2831853f * (float)ph[c]) * level[c]; }
    if (t > INTRO_LEN - 0.6f) patch_g += 1.0f / (0.6f * SR);
    float pg = patch_g > 1 ? 1 : patch_g, v = y * env * gain;
    for (int c = 0; c < nch; c++) out[i * nch + c] *= pg;
    for (int c = 0; c < 2 && c < nch; c++) out[i * nch + c] = clampf(out[i * nch + c] + v, -1, 1);
    intro_n++;
    if (pg >= 1 && (gain < 0.001f || t > INTRO_LEN + 0.1f)) { intro_n = -1; break; }
  }
}
