#include "midi.h"
#ifdef HAVE_ALSA
#include <alsa/asoundlib.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define MAXP 8
static struct { snd_rawmidi_t *in, *out; char name[32]; int run, need, n; unsigned char d[2]; } port[MAXP];
static volatile int running, nopen;
static pthread_t th;
static midi_fn cb; static midi_pop pop;

static void drop(int i) {
  if (port[i].in) snd_rawmidi_close(port[i].in);
  if (port[i].out) snd_rawmidi_close(port[i].out);
  port[i].in = port[i].out = NULL; port[i].name[0] = 0; nopen--;
  cb(0xB0, 123, 0);                                     /* unplugged: release held notes */
}
static void scan(void) {
  int card = -1;
  while (!snd_card_next(&card) && card >= 0) {
    char cn[16]; snprintf(cn, sizeof cn, "hw:%d", card);
    snd_ctl_t *ctl; if (snd_ctl_open(&ctl, cn, 0)) continue;
    int dev = -1;
    while (!snd_ctl_rawmidi_next_device(ctl, &dev) && dev >= 0) {
      char name[32]; snprintf(name, sizeof name, "hw:%d,%d", card, dev);
      int i, slot = -1;
      for (i = 0; i < MAXP; i++) { if (!strcmp(port[i].name, name)) break; if (!port[i].name[0] && slot < 0) slot = i; }
      if (i < MAXP || slot < 0) continue;
      if (snd_rawmidi_open(&port[slot].in, NULL, name, SND_RAWMIDI_NONBLOCK)) port[slot].in = NULL;
      if (snd_rawmidi_open(NULL, &port[slot].out, name, SND_RAWMIDI_NONBLOCK)) port[slot].out = NULL;
      if (!port[slot].in && !port[slot].out) continue;
      strcpy(port[slot].name, name); port[slot].run = port[slot].need = port[slot].n = 0; nopen++;
      fprintf(stderr, "midi: %s%s%s\n", name, port[slot].in ? " in" : "", port[slot].out ? " out" : "");
      if (port[slot].in) { unsigned char b; snd_rawmidi_read(port[slot].in, &b, 1); }
    }
    snd_ctl_close(ctl);
  }
}
static void feed(int i, unsigned char b) {
  if (b >= 0xF8) { if (b == 0xF8 || b == 0xFA || b == 0xFB || b == 0xFC) cb(b, 0, 0); return; }
  if (b >= 0xF0) { port[i].run = 0; port[i].need = 0; return; }   /* system / sysex */
  if (b & 0x80) { port[i].run = b; port[i].n = 0; int t = b & 0xF0; port[i].need = (t == 0xC0 || t == 0xD0) ? 1 : 2; return; }
  if (!port[i].run) return;
  port[i].d[port[i].n++] = b;
  if (port[i].n >= port[i].need) { cb(port[i].run, port[i].d[0], port[i].need > 1 ? port[i].d[1] : 0); port[i].n = 0; }
}
static void send(void) {
  unsigned char m[3];
  while (pop(m)) for (int i = 0; i < MAXP; i++) if (port[i].out) { ssize_t w = snd_rawmidi_write(port[i].out, m, 3); (void)w; }
}
static void *loop(void *u) {
  int tick = 0;
  while (running) {
    if (tick++ % 1500 == 0) scan();
    for (int i = 0; i < MAXP; i++) {
      if (!port[i].in) continue;
      unsigned char b[64]; ssize_t n = snd_rawmidi_read(port[i].in, b, sizeof b);
      if (n < 0 && n != -EAGAIN) { drop(i); continue; }
      for (ssize_t k = 0; k < n; k++) feed(i, b[k]);
    }
    send();
    usleep(1000);
  }
  send();                                               /* last note offs */
  return NULL;
}
void midi_start(midi_fn in, midi_pop out) { cb = in; pop = out; running = 1; if (pthread_create(&th, NULL, loop, NULL)) running = 0; }
void midi_stop(void) {
  if (!running) return;
  running = 0; pthread_join(th, NULL);
  for (int i = 0; i < MAXP; i++) { if (port[i].in) snd_rawmidi_close(port[i].in); if (port[i].out) { snd_rawmidi_drain(port[i].out); snd_rawmidi_close(port[i].out); } port[i].in = port[i].out = NULL; }
}
int midi_ports(void) { return nopen; }
#else
void midi_start(midi_fn in, midi_pop out) { (void)in; (void)out; }
void midi_stop(void) {}
int midi_ports(void) { return 0; }
#endif
