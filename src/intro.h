/* ED SATURA intro: red cables trace the name, a hit, then PATCH. Any button skips it.
 * Included by main.c after its drawing helpers. */
#define INTRO_LEN 3.8f
#define INTRO_HIT 1.8f

static float intro_t = -1;                     /* seconds, < 0: not playing */
static volatile int intro_n = -1;              /* sound position in samples, < 0: silent */
static volatile int intro_cut;                 /* skipped: the sound dies quickly */

/* letters on a 4 x 6 grid: pairs of digits are points, '|' lifts the pen */
static const char *glyph_path(char c) {
  switch (c) {
    case 'E': return "40000646|0333";
    case 'D': return "00062644422000";
    case 'S': return "40100102133344453606";
    case 'A': return "0602204246|0444";
    case 'T': return "0040|2026";
    case 'U': return "000516364540";
    case 'R': return "06003041423303|2346";
    case 'P': return "06003041423303";
    case 'C': return "4130100105163645";
    case 'H': return "0006|4046|0343";
  }
  return "";
}

static void thick(float x0, float y0, float x1, float y1, float w, Col c, int a) {
  float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy); if (l < 0.01f) return;
  float nx = -dy / l, ny = dx / l;
  for (float k = -w / 2; k <= w / 2; k += 0.7f) line(x0 + nx * k, y0 + ny * k, x1 + nx * k, y1 + ny * k, c, a);
}
static void jack(float x, float y, float r, Col c) { disc((int)x, (int)y, (int)r, c); disc((int)x, (int)y, (int)(r * 0.45f), BG); }

/* one letter, drawn up to `done` (0..1). Fresh cable shakes like a signal, then settles. */
static void letter(char ch, float x, float y, float u, float done, float dur, float width, Col c, int a, int ports) {
  const char *p = glyph_path(ch); float total = 0;
  for (const char *q = p; q[0] && q[1]; ) {                          /* length of the whole letter */
    if (q[2] == '|') { q += 3; continue; }
    if (q[2]) total += u * hypotf((float)(q[2] - q[0]), (float)(q[3] - q[1]));
    q += 2;
  }
  float goal = done * total, run = 0;
  const char *q = p; int pen = 0; float px = 0, py = 0, lx = 0, ly = 0;
  while (q[0] && q[1]) {
    float vx = x + (q[0] - '0') * u, vy = y + (q[1] - '0') * u;
    if (!pen) { px = vx; py = vy; pen = 1; if (ports && run < goal) jack(px, py, width, MID); lx = px; ly = py; }
    else {
      float dx = vx - px, dy = vy - py, l = hypotf(dx, dy), nx = -dy / l, ny = dx / l;
      int n = (goal - run - l) / (total > 0 ? total : 1) * dur > 0.4f ? 1 : (int)(l / 6) + 1;   /* settled cable: one straight run, far cheaper */
      for (int i = 1; i <= n && run < goal; i++) {
        float f = (float)i / n; run += l / n;
        float age = (goal - run) / (total > 0 ? total : 1) * dur + (done >= 1 ? intro_t * 0.15f : 0);
        float amp = width * 2.2f * expf(-age * 9) * sinf(run * 0.16f - intro_t * 34) * sinf(3.14159f * f);
        float ex = px + dx * f + nx * amp, ey = py + dy * f + ny * amp;
        thick(lx, ly, ex, ey, width, c, a); disc((int)ex, (int)ey, (int)(width / 2), c); lx = ex; ly = ey;
      }
      px = vx; py = vy;
    }
    q += 2;
    if (!*q || *q == '|') { if (ports && run < goal) jack(px, py, width, MID); if (*q) q++; pen = 0; }
  }
  if (done > 0 && done < 1) { disc((int)lx, (int)ly, (int)width + 2, FG); }   /* the spark at the tip */
}

static void word(const char *s, float x, float y, float u, float gap, float space, float t0, float step, float dur, float width, Col c, int a, int ports) {
  for (int i = 0, n = 0; s[i]; i++) {
    if (s[i] == ' ') { x += space; continue; }
    float done = clampf((intro_t - t0 - step * n) / dur, 0, 1); n++;
    if (done > 0) letter(s[i], x, y, u, done, dur, width, c, a, ports);
    x += 4 * u + gap;
  }
}

static void ring_out(float cx, float cy, float r, Col c, int a) {
  for (int i = 0; i < 72; i++) { float p = i * 0.0872665f, q = (i + 1) * 0.0872665f; thick(cx + cosf(p) * r, cy + sinf(p) * r, cx + cosf(q) * r, cy + sinf(q) * r, 3, c, a); }
}

static void intro_draw(void) {
  float t = intro_t, k = t - INTRO_HIT, boom = k >= 0 ? expf(-k * 5) : 0;
  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
  color(BG, 255); SDL_RenderClear(ren);
  float sx = sinf(t * 91) * 12 * boom * boom, sy = cosf(t * 77) * 9 * boom * boom;   /* the hit shakes the room */
  int dot = 26 + (int)(110 * boom);
  for (int gy = 24; gy < SH; gy += 40) for (int gx = 32; gx < SW; gx += 40) rect(gx + (int)sx, gy + (int)sy, 2, 2, MID, dot);
  if (k >= 0) { ring_out(SW / 2, 320, 60 + k * 900, ACC, (int)(200 * expf(-k * 3))); if (k > 0.12f) ring_out(SW / 2, 320, 40 + (k - 0.12f) * 760, FG, (int)(120 * expf(-k * 3))); }

  float x0 = 92 + sx, y0 = 250 + sy;
  if (boom > 0.04f) {                                                 /* two ghosts pull apart */
    word("ED SATURA", x0 - 22 * boom, y0, 20, 24, 56, 0.15f, 0.13f, 0.65f, 9, FG, (int)(120 * boom), 0);
    word("ED SATURA", x0 + 22 * boom, y0, 20, 24, 56, 0.15f, 0.13f, 0.65f, 9, ACC, (int)(150 * boom), 0);
  }
  word("ED SATURA", x0, y0, 20, 24, 56, 0.15f, 0.13f, 0.65f, 17, ACC, 45, 0);            /* glow */
  word("ED SATURA", x0, y0, 20, 24, 56, 0.15f, 0.13f, 0.65f, 9, boom > 0.55f ? FG : ACC, 255, 1);

  word("PATCH", 346 + sx, 450 + sy, 9, 36, 0, 1.95f, 0.08f, 0.4f, 5, FG, 255, 0);

  float env = 0.15f + (k < 0 ? clampf(t / INTRO_HIT, 0, 1) * 0.6f : 1.4f * expf(-k * 2.2f));   /* a trace that follows the sound */
  float ox = 92, oy = 590;
  for (int i = 1; i <= 210; i++) {
    float f = i / 210.0f, w = sinf(3.14159f * f);
    float nx = 92 + f * 840, ny = 590 + w * env * 34 * (sinf(f * 46 - t * 17) * 0.7f + sinf(f * 113 + t * 29) * 0.3f);
    thick(ox, oy, nx, ny, 2, ACC, 220); ox = nx; oy = ny;
  }
  if (t > 0.8f) txt((SW - tw(0, "press any button")) / 2, 712, 0, DIM, "press any button");
  if (boom > 0.6f) rect(0, 0, SW, SH, FG, (int)(170 * (boom - 0.6f) / 0.4f));
  if (t > INTRO_LEN - 0.45f) rect(0, 0, SW, SH, BG, (int)(255 * clampf((t - (INTRO_LEN - 0.45f)) / 0.45f, 0, 1)));
  SDL_RenderPresent(ren);
}

static void intro_start(void) { intro_t = 0; intro_cut = 0; intro_n = 0; }
static void intro_skip(void) { intro_t = -1; intro_cut = 1; }
static void intro_step(float dt) { if (intro_t >= 0 && (intro_t += dt) >= INTRO_LEN) intro_t = -1; }

/* sound: a rising saw, one ping per letter, a hit, a chord that dies away; the patch fades in after it */
static void intro_render(float *out, int frames, int nch) {
  render(out, frames, nch);
  if (intro_n < 0) return;
  static double ph, kph, cph[4]; static float lp, gain, patch_g; static uint32_t seed = 22222;
  static const float note[8] = {440, 523.25f, 587.33f, 659.25f, 783.99f, 880, 1046.5f, 1174.7f}, chord[4] = {110, 164.81f, 220, 329.63f};
  if (intro_n == 0) { ph = kph = 0; lp = 0; gain = 1; patch_g = 0; for (int i = 0; i < 4; i++) cph[i] = 0; }
  for (int i = 0; i < frames; i++) {
    float t = intro_n / (float)SR, k = t - INTRO_HIT, y = 0;
    if (intro_cut) { gain *= 0.996f; patch_g += 0.002f; }
    if (k < 0) {
      float r = t / INTRO_HIT; ph += (55 + 385 * r * r * r) / SR; ph -= floor(ph);
      lp += ((float)(2 * ph - 1) - lp) * (0.01f + 0.3f * r * r); y += lp * 0.16f * r;
    }
    for (int n = 0; n < 8; n++) { float a = t - 0.15f - 0.13f * n; if (a >= 0 && a < 0.5f) y += sinf(6.2831853f * note[n] * a) * expf(-a * 18) * 0.11f; }
    if (k >= 0) {
      kph += (42 + 110 * expf(-k * 30)) / SR; seed = seed * 1103515245u + 12345u;
      y += sinf(6.2831853f * (float)kph) * expf(-k * 4) * 0.55f + ((seed >> 16) / 32768.0f - 1) * expf(-k * 14) * 0.18f;
      for (int c = 0; c < 4; c++) { cph[c] += chord[c] * (1 + 0.002f * (c & 1 ? 1 : -1)) / SR; y += sinf(6.2831853f * (float)cph[c]) * 0.07f * expf(-k * 1.6f); }
    }
    if (t > INTRO_LEN - 0.5f) { patch_g += 1.0f / (0.5f * SR); }
    if (t > INTRO_LEN - 0.2f) gain *= 0.999f;
    float pg = patch_g > 1 ? 1 : patch_g, v = tanhf(y) * gain;
    for (int c = 0; c < nch; c++) out[i * nch + c] *= pg;
    for (int c = 0; c < 2 && c < nch; c++) out[i * nch + c] = clampf(out[i * nch + c] + v, -1, 1);
    intro_n++;
    if (pg >= 1 && (gain < 0.001f || t > INTRO_LEN + 0.1f)) { intro_n = -1; break; }
  }
}
