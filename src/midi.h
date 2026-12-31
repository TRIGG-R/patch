/* MIDI in and out on every ALSA rawmidi port (USB instruments, DIN adapters); plug and unplug while running. */
#pragma once
typedef void (*midi_fn)(int status, int d1, int d2);   /* channel messages and clock / start / stop */
typedef int (*midi_pop)(unsigned char msg[3]);         /* next message to send, 0 when none */
void midi_start(midi_fn in, midi_pop out);
void midi_stop(void);
int midi_ports(void);
