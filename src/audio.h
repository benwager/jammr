#ifndef JAMMR_AUDIO_H
#define JAMMR_AUDIO_H

#include "common.h"

int audio_init(AppState *app);
void audio_shutdown(void);

void audio_set_playing(bool on);
void audio_set_cart(CartId id);
void audio_set_synth_engine(SynthEngine eng);
void audio_set_key(MusicKey k);
void audio_set_backing(BackingMode b);
void audio_set_bpm(float bpm);
void audio_set_master_volume(float vol);
void audio_set_metronome(MetronomeMode m);
const char *audio_metronome_name(MetronomeMode m);
void audio_set_loop_bars(int bars);
int audio_loop_bars(void);
void audio_set_loop_rec(bool rec);          /* immediate on/off (verify / lock) */
void audio_arm_loop_rec(void);              /* start overdubbing immediately */
bool audio_arm_loop_rec_bar(void);          /* arm for next downbeat (true = armed, false = immediate) */
void audio_cancel_loop_rec_arm(void);
void audio_clear_loop(void);
void audio_clear_loop_part(LoopPart part);
const char *audio_loop_part_name(LoopPart part);
/* Full-loop undo stack (snapshots taken when a take goes live) */
bool audio_undo_loop(void);

void audio_set_pad_mode(PadMode m);
void audio_set_dpad_mode(DpadMode m);

/* State-driven D-pad + shoulder control, called every frame */
void audio_set_performance(const Performance *p);
/* The menu stole the finger: stop a build that was still held, without
 * turning that into a drop. A drop already counting down still lands. */
void audio_choke_held_build(void);
/* While set, lifting a pad silences it instead of arming a roll or slam. */
void audio_swallow_pad_release(bool on);

/* Face pads: behaviour depends on the pad mode */
void audio_pad(PadId pad, bool down);
void audio_set_arp_mode(ArpMode m);
const char *audio_arp_name(ArpMode m);
void audio_trigger_drum(DrumId id, float velocity, bool record_to_loop);
void audio_trigger_hat_open(float velocity);
void audio_set_solo_stem(int stem);
void audio_set_seq_paused(bool paused);
void audio_set_studio_mode(bool on);
void audio_cue_turnaround_preview(void);
void audio_preview_drop_impact(void);
void audio_preview_chord(int scale_root);
void audio_preview_chord_artic(int scale_root, int artic);
void audio_preview_chord_step(int scale_root, bool oct_up, int artic);
void audio_preview_note(int scale_idx);
void audio_preview_bass(void);
void audio_preview_bass_step(char pitch_ch, char wob_ch);
bool audio_bass_step_info(char ch, int *scale_off, int *semi_shift, const char **short_lbl, const char **long_lbl);

/* L1 tap while in bass / chords D-pad mode cycles the player timbre */
const char *audio_step_bass_style(int dir);
const char *audio_cycle_bass_style(void);
const char *audio_bass_style_name(void);
const char *audio_bass_style_name_for(int style);
const char *audio_step_chord_style(int dir);
const char *audio_cycle_chord_style(void);
const char *audio_chord_style_name(void);
const char *audio_chord_style_name_for(int style);

/* Sample live visualization state (lock-safe) */
void audio_sample_viz(VizSnapshot *out);

/* Metadata helpers for UI */
const char *audio_vibe_name(Vibe v);
const char *audio_cart_name(CartId id);
const char *audio_cart_code(CartId id);
const char *audio_cart_tag(CartId id);
int audio_cart_count(void);
int audio_cart_user_count(void);
CartId audio_cart_at(int index);
int audio_cart_index(CartId id);
bool audio_cart_valid(CartId id);
bool audio_cart_is_user(CartId id);
CartId audio_cart_duplicate(CartId src);
CartId audio_cart_create_blank(void);
bool audio_cart_copy_into(CartId dst_id, CartId src_id);
bool audio_cart_delete(CartId id);
bool audio_cart_move(CartId id, int dir, CartId *new_id_out);
bool audio_cart_export_wav(CartId id, char *out_path, int out_n);
bool audio_cart_export_file(CartId id, char *out_path, int out_n);
CartId audio_cart_import_file(const char *path);
int audio_cart_import_dir_scan(char *last_name, int name_n);
void audio_cart_sync_live(CartId id, bool save_disk);
void audio_cart_notify_edited(CartId id);
const char *audio_cart_scale_label(CartId id);
void audio_cart_step_preview(CartId id, int lane, char out16[17]);
void audio_format_chord_root(CartId id, MusicKey k, int root, char *out, int n);
void audio_format_scale_note(CartId id, MusicKey k, int scale_idx, bool bass_reg, char *out, int n);
const char *audio_synth_name(SynthEngine e);
const char *audio_synth_desc(SynthEngine e);
SynthEngine audio_cart_default_synth(CartId id);
const char *audio_key_name(MusicKey k);
const char *audio_backing_name(BackingMode b);
void audio_chord_name_buf(CartId id, MusicKey k, int chord_idx, char *out, int n);
const char *audio_chord_name_cart(CartId id, MusicKey k, int chord_idx);
/* Label for a D-pad direction in the given mode: note name or chord name */
void audio_dpad_label_cart(DpadMode m, CartId id, MusicKey k, int degree, bool oct_up, char out[12]);
void audio_dpad_label_cart_ex(DpadMode m, CartId id, SynthEngine eng, MusicKey k, int degree, bool oct_up, char out[12]);
void audio_midi_note_name(int midi, char out[8]);
void audio_midi_note_name_key(MusicKey k, int midi, char out[8]);
float audio_bpm_for(Vibe v);
float audio_cart_bpm(CartId id);
float audio_cart_swing(CartId id);

/* Offline render helper for automated audio verification */
void audio_render_frames_offline(float *interleaved_stereo, int frames);

#endif
