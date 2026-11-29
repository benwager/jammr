#ifndef JAMMR_AUDIO_MODULES_H
#define JAMMR_AUDIO_MODULES_H

/* Cross-module function declarations inside the audio folder. */

#include "audio_engine.h"

/* Device / mix */
void render_engine_frames(float *out, int frames);
void sdl_audio_cb(void *userdata, Uint8 *stream, int len);
void lock_audio(void);
void unlock_audio(void);

/* Cartridge / naming helpers (audio_data.c) */
int scale_semi(ScaleId id, int idx);
int chord_root_cart(CartId id, int slot);
int harmony_root(void);
bool band_bass_replaced(void);
void chord_name_for_root_cart(CartId id, MusicKey k, int root, char *out, size_t n);
int bass_midi_for_idx(int scale_idx, bool oct_up);

/* Drums (audio_drums.c) */
DrumVoice *spawn_drum(DrumId id, float vel, int flags);
void render_drums(float dt, float *ol, float *or_, float *rs);
void kit_pad_hit(PadId pad, bool down);

/* Backing band (audio_band.c) */
void trigger_chord(int slot, float strength);
void trigger_chord_step(int root, bool oct_up, float strength, int artic);
void trigger_bass_ex(char ch, char wob_ch);
void render_backing(float dt, float sc_gain, float chord_gain, float bass_gain,
                    float *ol, float *or_, float *rs, float *dsl, float *dsr,
                    float *chord_pk, float *bass_pk);

/* Bass voices (audio_bass.c) — shared tone + player D-pad bass */
float bass_tone(BassSynth *b, float f, float dt, float cut, float res, float drive,
                int style, float wobble_rate);
void bass_note_on(int scale_idx, bool oct_up, bool legato);
int pbass_style_now(void);
void render_pbass(float dt, float sc_gain, float *ol, float *or_, float *dsl, float *dsr);

/* Perform pads A/B + D-pad chords (audio_pads.c) */
void stab_set_root(int root);
void stab_trigger(float vel, bool gate);
void boom_trigger(float vel, bool gate);
void render_stab(float dt, float *ol, float *or_, float *rs, float *dsl, float *dsr);
void render_boom(float dt, float *ol, float *or_);
void chord_play(int root, bool oct_up);

/* FX pads (audio_fx_pads.c) — horn / laser / siren; rewind is tape in the mix */
void fx_pad_event(PadId pad, bool down);
void render_fx_pads(float dt, float *ol, float *or_, float *dsl, float *dsr, float *rs);

/* Lead synth engines (audio_synth.c) */
void synth_note_on(SynthVoice *v, int scale_idx, int degree, bool oct, bool legato);
void synth_render(SynthVoice *v, bool gate, float dt,
                  float *ol, float *or_, float *dsl, float *dsr, float *rs);

/* Sequencer / arp / drops (audio_seq.c) */
int swung_step(double beats, float swing);
void lead_note_on(int scale_idx, int degree, bool oct, bool legato);
void arp_tick(int step_idx);
void sequencer_step(int st);
int quantize_loop_step(bool *future);
void rec_close(void);
void rec_pad_close(void);
void rec_note(int track, int idx, bool oct, bool held);
void rec_pad_start(int which);
void drop_impact(void);
void finish_drop(void);
void schedule_drop(int src);
void cancel_drop(void);
void record_loop_bit(int bit);

/* Looper bookkeeping (audio_loop.c) */
void go_live_rec(void);
void note_loop_part(LoopPart part);
LoopPart loop_part_for_bit(int bit);
LoopPart peek_last_loop_part(void);

#endif
