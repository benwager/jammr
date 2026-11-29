/* Audio self-checks for --verify (offline renders + assertions). */
#include "verify_internal.h"
#include "app_internal.h"
#include "cart_store.h"
#include "cart_studio.h"

int verify_run_audio(SDL_Renderer *ren, AppState *app, const char *dir, int *failures) {
    static float buf[8192 * 2];
    InputState none;
    memset(&none, 0, sizeof(none));

    app->playing = false;
    app->attract_t = 0.3f;
    verify_snapshot(ren, app, &none, dir, "attract");

    /* Every synth engine must speak on low, middle and high notes */
    app->playing = true;
    audio_set_playing(true);
    audio_set_backing(BACKING_SOLO);
    const int probe[3] = {0, 4, 6};
    for (int e = 0; e < SYNTH_COUNT; e++) {
        audio_set_synth_engine((SynthEngine)e);
        for (int p = 0; p < 3; p++) {
            verify_set_perf(probe[p], false, false, false, false, false);
            audio_render_frames_offline(buf, 8192);
            float v = verify_rms(buf, 8192);
            CHECK(v > 0.02f, "[VERIFY] synth %-14s deg %d rms %.4f", audio_synth_name((SynthEngine)e), probe[p], v);
        }
        verify_set_perf(-1, false, false, false, false, false);
        verify_render_seconds(0.6f);
    }

    /* Every arp pattern must play notes */
    audio_set_synth_engine(SYNTH_JUNO);
    for (int m = 0; m < ARP_COUNT; m++) {
        audio_set_arp_mode((ArpMode)m);
        verify_set_perf(0, false, true, false, false, false);
        verify_render_seconds(0.3f);
        audio_render_frames_offline(buf, 8192);
        float v = verify_rms(buf, 8192);
        CHECK(v > 0.01f, "[VERIFY] arp   %-14s        rms %.4f", audio_arp_name((ArpMode)m), v);
    }

    /* Hands-free arp (deg = -1) plays immediately & follows the chord progression */
    audio_set_arp_mode(ARP_UP);
    set_cartridge(app, VIBE_HOUSE);
    audio_set_backing(BACKING_SOLO);
    verify_set_perf(-1, false, true, false, false, false);
    float hf_arp = verify_rms_for(0.5f);
    CHECK(hf_arp > 0.02f, "[VERIFY] hands-free chord-following arp rms %.4f", hf_arp);

    /* Slow-attack/swoop engines (HOOVER, HALO) must articulate cleanly in arp mode */
    audio_set_synth_engine(SYNTH_HOOVER);
    verify_render_seconds(0.2f);
    float hoover_arp = verify_rms_for(0.4f);
    audio_set_synth_engine(SYNTH_HALO);
    verify_render_seconds(0.2f);
    float halo_arp = verify_rms_for(0.4f);
    CHECK(hoover_arp > 0.02f && halo_arp > 0.02f,
          "[VERIFY] arp articulates on HOOVER (%.4f) & HALO (%.4f)", hoover_arp, halo_arp);

    audio_set_synth_engine(SYNTH_JUNO);
    audio_set_arp_mode(ARP_UP);
    verify_set_perf(-1, false, false, false, false, false);
    verify_render_seconds(1.0f);

    /* Face pads: tap and hold */
    const char *pn[PAD_COUNT] = {"STAB", "BOOM", "SNARE", "CLAP"};
    for (int p = 0; p < PAD_COUNT; p++) {
        audio_pad((PadId)p, true);
        audio_render_frames_offline(buf, 4096);
        audio_pad((PadId)p, false);
        float v = verify_rms(buf, 4096);
        CHECK(v > 0.02f, "[VERIFY] pad   %-14s        rms %.4f", pn[p], v);
        verify_render_seconds(0.8f);
    }
    audio_pad(PAD_STAB, true);
    verify_render_seconds(1.5f);
    audio_render_frames_offline(buf, 4096);
    audio_pad(PAD_STAB, false);
    float pad_hold = verify_rms(buf, 4096);
    CHECK(pad_hold > 0.02f, "[VERIFY] stab held as pad after 1.5s rms %.4f", pad_hold);
    verify_render_seconds(1.0f);

    /* Breakdown should take the drums out; the roll should play by itself */
    audio_set_backing(BACKING_DRUMS);
    verify_render_seconds(1.0f);
    audio_render_frames_offline(buf, 8192);
    float beat = verify_rms(buf, 8192);
    audio_pad(PAD_BREAK, true);
    verify_render_seconds(1.0f);
    audio_render_frames_offline(buf, 8192);
    float brk = verify_rms(buf, 8192);
    audio_pad(PAD_BREAK, false);
    CHECK(brk < beat * 0.5f, "[VERIFY] breakdown drums %.4f -> %.4f", beat, brk);
    audio_set_backing(BACKING_SOLO);
    verify_render_seconds(1.0f);
    audio_pad(PAD_ROLL, true);
    verify_render_seconds(1.5f);
    audio_render_frames_offline(buf, 8192);
    audio_pad(PAD_ROLL, false);
    float roll = verify_rms(buf, 8192);
    CHECK(roll > 0.02f, "[VERIFY] snare roll rms %.4f", roll);
    verify_render_seconds(1.5f);

    /* Lead level relative to the full band, per cartridge */
    for (int v = 0; v < VIBE_COUNT; v++) {
        set_cartridge(app, (Vibe)v);
        audio_set_backing(BACKING_FULL);
        verify_render_seconds(3.0f);
        float band = verify_rms_for(4.0f * 60.0f / app->bpm * 2.0f);
        audio_set_backing(BACKING_SOLO);
        verify_render_seconds(2.0f);
        verify_set_perf(4, false, false, false, false, false);
        verify_render_seconds(0.15f);
        float lead = verify_rms_for(0.4f);
        verify_set_perf(-1, false, false, false, false, false);
        verify_render_seconds(2.0f);
        float db = 20.0f * log10f(lead / fmaxf(band, 1e-6f));
        /* over a band the lead sits underneath; over an ambient pad bed it can float on top */
        float limit = (v >= VIBE_DRIFT && v <= VIBE_AURORA) ? 6.0f : -1.0f;
        CHECK(db < limit, "[VERIFY] lead vs band %-14s %+.1f dB", audio_vibe_name((Vibe)v), db);
    }
    set_cartridge(app, VIBE_HOUSE);
    audio_set_backing(BACKING_SOLO);

    /* Ambient cartridges: the pad bed plays on its own and breathes in time */
    for (int v = VIBE_DRIFT; v <= VIBE_AURORA; v++) {
        set_cartridge(app, (Vibe)v);
        audio_set_backing(BACKING_FULL);
        verify_render_seconds(3.0f);
        float pb = (v == VIBE_AURORA) ? 2.0f : 4.0f;
        float win = pb * 60.0f / app->bpm / 8.0f;
        float lo = 1e9f, hi = 0.0f;
        for (int k = 0; k < 16; k++) {
            float r = verify_rms_for(win);
            if (r < lo) lo = r;
            if (r > hi) hi = r;
        }
        CHECK(hi > 0.02f && hi < 0.8f && lo < hi * 0.75f, "[VERIFY] ambient %-8s pad breathes rms %.4f..%.4f",
              audio_vibe_name((Vibe)v), lo, hi);
        if (v == VIBE_DRIFT) {
            InputState hold;
            memset(&hold, 0, sizeof(hold));
            hold.down[BTN_UP] = true;
            verify_set_perf(4, false, false, false, false, false);
            verify_render_seconds(0.8f);
            app->toast_timer = 0.0f;
            verify_snapshot(ren, app, &hold, dir, "ambient_drift");
            verify_set_perf(-1, false, false, false, false, false);
        }
    }
    /* Drum & bass: full band level is sane, and the player bass carries the cartridge's character */
    for (int v = VIBE_LIQUID; v <= VIBE_ANTHEM; v++) {
        set_cartridge(app, (Vibe)v);
        audio_set_backing(BACKING_FULL);
        verify_render_seconds(2.0f);
        float band = verify_rms_for(4.0f * 60.0f / app->bpm * 2.0f);
        CHECK(band > 0.08f && band < 0.6f, "[VERIFY] dnb %-14s band rms %.4f", audio_vibe_name((Vibe)v), band);
    }
    /* Hip hop carts: band plays at a usable level */
    for (int v = VIBE_BOOMBAP; v <= VIBE_TRIPHOP; v++) {
        set_cartridge(app, (Vibe)v);
        audio_set_backing(BACKING_FULL);
        verify_render_seconds(2.0f);
        float band = verify_rms_for(4.0f * 60.0f / app->bpm * 2.0f);
        CHECK(band > 0.06f && band < 0.55f, "[VERIFY] hiphop %-14s band rms %.4f", audio_vibe_name((Vibe)v), band);
    }
    set_cartridge(app, VIBE_JUMPUP);
    audio_set_backing(BACKING_SOLO);
    audio_set_dpad_mode(DPAD_BASS);
    verify_render_seconds(1.0f);
    verify_set_perf(0, false, false, false, false, false);
    verify_render_seconds(0.3f);
    {
        float win = 60.0f / app->bpm / 16.0f;
        float lo = 1e9f, hi = 0.0f;
        for (int k = 0; k < 32; k++) {
            float t = verify_treble_for(win);
            if (t < lo) lo = t;
            if (t > hi) hi = t;
        }
        CHECK(hi > lo * 3.0f, "[VERIFY] jump up bass wobbles (treble %.4f..%.4f)", lo, hi);
    }
    InputState wob;
    memset(&wob, 0, sizeof(wob));
    wob.down[BTN_DOWN] = true;
    app->dpad_mode = DPAD_BASS;
    audio_set_backing(BACKING_FULL);
    verify_render_seconds(1.0f);
    app->toast_timer = 0.0f;
    verify_snapshot(ren, app, &wob, dir, "dnb_jumpup");
    app->dpad_mode = DPAD_LEAD;
    verify_set_perf(-1, false, false, false, false, false);
    audio_set_dpad_mode(DPAD_LEAD);

    set_cartridge(app, VIBE_HOUSE);
    audio_set_backing(BACKING_SOLO);
    verify_render_seconds(1.0f);

    /* Looper: record kicks over one loop, then check they play back on their own */
    audio_clear_loop();
    audio_set_loop_rec(true);
    for (int i = 0; i < 8; i++) {
        audio_trigger_drum(DRUM_KICK, 1.0f, true);
        verify_render_seconds(60.0f / audio_bpm_for(VIBE_HOUSE));
    }
    audio_set_loop_rec(false);
    verify_render_seconds(1.0f);
    audio_sample_viz(&app->viz);
    CHECK(app->viz.loop_has_data, "[VERIFY] looper captured steps");
    float peak = 0.0f;
    /* The loop is 4 bars, so listen through a whole pass to catch the hits */
    for (int i = 0; i < 48; i++) {
        audio_render_frames_offline(buf, 8192);
        float v = verify_rms(buf, 8192);
        if (v > peak) peak = v;
    }
    CHECK(peak > 0.03f, "[VERIFY] looper playback rms %.4f", peak);
    audio_set_loop_rec(true);
    audio_trigger_drum(DRUM_SNARE, 1.0f, true);
    verify_render_seconds(0.05f);
    audio_set_loop_rec(false);
    audio_sample_viz(&app->viz);
    int kicks = 0, snares = 0;
    for (int s = 0; s < LOOP_STEPS; s++) {
        if (app->viz.loop_drums[s] & (1u << DRUM_KICK)) kicks++;
        if (app->viz.loop_drums[s] & (1u << DRUM_SNARE)) snares++;
    }
    CHECK(kicks > 0 && snares > 0, "[VERIFY] kick and snare both looped (%d / %d)", kicks, snares);
    audio_clear_loop_part(LOOPPART_KICK);
    audio_sample_viz(&app->viz);
    kicks = snares = 0;
    for (int s = 0; s < LOOP_STEPS; s++) {
        if (app->viz.loop_drums[s] & (1u << DRUM_KICK)) kicks++;
        if (app->viz.loop_drums[s] & (1u << DRUM_SNARE)) snares++;
    }
    CHECK(kicks == 0 && snares > 0, "[VERIFY] clearing kick leaves the snare (%d / %d)", kicks, snares);
    audio_clear_loop();

    /* Changing synth only changes the live voice: looped notes keep the synth they were played on */
    audio_set_synth_engine(SYNTH_FM_BELL);
    audio_set_loop_rec(true);
    for (int i = 0; i < 8; i++) {
        verify_set_perf(i, false, false, false, false, false);
        verify_render_seconds(0.12f);
        verify_set_perf(-1, false, false, false, false, false);
        verify_render_seconds(60.0f / audio_bpm_for(VIBE_HOUSE) - 0.12f);
    }
    audio_set_loop_rec(false);
    verify_render_seconds(0.5f);
    float loop_bars = 16.0f * 60.0f / audio_bpm_for(VIBE_HOUSE);
    float tone_before = verify_treble_for(loop_bars);
    audio_set_synth_engine(SYNTH_ACID303);
    float tone_after = verify_treble_for(loop_bars);
    CHECK(fabsf(tone_after - tone_before) < tone_before * 0.1f,
          "[VERIFY] loop keeps its recorded synth after a synth change (%.4f vs %.4f)", tone_before, tone_after);
    audio_clear_loop();

    /* Recording the Arp onto its own independent ARP lane, overdubbing Lead on top, and clearing ARP independently */
    audio_set_synth_engine(SYNTH_HOOVER);
    audio_set_arp_mode(ARP_UP);
    verify_set_perf(-1, false, true, false, false, false); /* hands-free arp ON */
    audio_set_loop_rec(true);
    verify_render_seconds(loop_bars + 0.1f);               /* record full 4-bar arp pass onto LOOPTRK_ARP */
    audio_set_loop_rec(false);
    verify_set_perf(-1, false, false, false, false, false);/* turn live arp OFF! */
    verify_render_seconds(0.3f);
    audio_sample_viz(&app->viz);
    int arp_loop_steps = 0, lead_on_arp = 0;
    for (int s = 0; s < LOOP_STEPS; s++) {
        if (app->viz.loop_notes[LOOPTRK_ARP][s] >= 0) arp_loop_steps++;
        if (app->viz.loop_notes[LOOPTRK_LEAD][s] >= 0) lead_on_arp++;
    }
    float arp_loop_rms = verify_rms_for(1.0f);
    CHECK(arp_loop_steps >= 48 && lead_on_arp == 0 && arp_loop_rms > 0.03f,
          "[VERIFY] latched arp records onto dedicated ARP lane (%d steps, rms %.4f)",
          arp_loop_steps, arp_loop_rms);

    /* Overdub a Lead melody on SYNTH_JUNO while the recorded Arp keeps playing */
    audio_set_synth_engine(SYNTH_JUNO);
    audio_set_loop_rec(true);
    for (int i = 0; i < 4; i++) {
        verify_set_perf(i * 2, false, false, false, false, false);
        verify_render_seconds(0.25f);
        verify_set_perf(-1, false, false, false, false, false);
        verify_render_seconds(0.25f);
    }
    audio_set_loop_rec(false);
    audio_sample_viz(&app->viz);
    int arp_kept = 0, lead_added = 0;
    for (int s = 0; s < LOOP_STEPS; s++) {
        if (app->viz.loop_notes[LOOPTRK_ARP][s] >= 0) arp_kept++;
        if (app->viz.loop_notes[LOOPTRK_LEAD][s] >= 0) lead_added++;
    }
    audio_clear_loop_part(LOOPPART_ARP);
    audio_sample_viz(&app->viz);
    CHECK(arp_kept == arp_loop_steps && lead_added >= 3 &&
          !app->viz.loop_track_has[LOOPTRK_ARP] && app->viz.loop_track_has[LOOPTRK_LEAD],
          "[VERIFY] ARP & LEAD lanes layer independently (%d arp + %d lead) and clear separately",
          arp_kept, lead_added);
    audio_clear_loop();
    audio_set_synth_engine(SYNTH_JUNO);
    verify_render_seconds(1.0f);

    /* Each D-pad mode records onto its own track; your bass/chords replace the band's */
    {
        float step_s = 15.0f / audio_bpm_for(VIBE_HOUSE);
        audio_set_backing(BACKING_FULL);
        audio_clear_loop();
        for (int i = 0; i < 8000; i++) {
            verify_render_seconds(0.002f);
            audio_sample_viz(&app->viz);
            if (app->viz.step32 == 0) break;
        }
        audio_set_loop_rec(true);
        audio_set_dpad_mode(DPAD_LEAD);
        for (int i = 0; i < 4; i++) {
            verify_set_perf(i, false, false, false, false, false);
            verify_render_seconds(step_s * 2.0f);
            verify_set_perf(-1, false, false, false, false, false);
            verify_render_seconds(step_s * 2.0f);
        }
        audio_sample_viz(&app->viz);
        int lead_before = 0;
        for (int s = 0; s < LOOP_STEPS; s++) lead_before += app->viz.loop_notes[DPAD_LEAD][s] >= 0;
        CHECK(!app->viz.band_bass_replaced, "[VERIFY] band bass plays before you record a bassline");

        /* bass over the same steps: long held notes */
        for (int i = 8000; i > 0; i--) {
            verify_render_seconds(0.002f);
            audio_sample_viz(&app->viz);
            if (app->viz.step32 == 0) break;
        }
        audio_set_dpad_mode(DPAD_BASS);
        verify_set_perf(0, false, false, false, false, false);
        verify_render_seconds(step_s * 4.0f);
        verify_set_perf(4, false, false, false, false, false);
        verify_render_seconds(step_s * 4.0f);
        verify_set_perf(-1, false, false, false, false, false);
        verify_render_seconds(step_s * 2.0f);
        audio_sample_viz(&app->viz);
        int lead_after = 0, bass_n = 0, bass_len = 0;
        for (int s = 0; s < LOOP_STEPS; s++) {
            lead_after += app->viz.loop_notes[DPAD_LEAD][s] >= 0;
            if (app->viz.loop_notes[DPAD_BASS][s] >= 0) {
                bass_n++;
                if (app->viz.loop_lens[DPAD_BASS][s] > bass_len) bass_len = app->viz.loop_lens[DPAD_BASS][s];
            }
        }
        CHECK(lead_before == 4 && lead_after == 4, "[VERIFY] recording bass leaves the lead track alone (%d -> %d)",
              lead_before, lead_after);
        CHECK(bass_n == 2 && bass_len >= 3 && bass_len <= 5, "[VERIFY] bass track has 2 held notes (len %d)", bass_len);

        /* chords track: held length + takes over the harmony for good */
        audio_set_dpad_mode(DPAD_CHORDS);
        verify_set_perf(2, false, false, false, false, false);
        verify_render_seconds(step_s * 8.0f);
        verify_set_perf(-1, false, false, false, false, false);
        verify_render_seconds(step_s * 2.0f); /* allow deferred rec_close on the next step */
        audio_sample_viz(&app->viz);
        int chord_n = 0, chord_len = 0;
        for (int s = 0; s < LOOP_STEPS; s++) {
            if (app->viz.loop_notes[DPAD_CHORDS][s] >= 0) {
                chord_n++;
                if (app->viz.loop_lens[DPAD_CHORDS][s] > chord_len)
                    chord_len = app->viz.loop_lens[DPAD_CHORDS][s];
            }
        }
        CHECK(chord_n >= 1 && chord_len >= 6 && chord_len <= 10,
              "[VERIFY] chord track has held note (n=%d len=%d)", chord_n, chord_len);
        audio_set_loop_rec(false);
        audio_set_dpad_mode(DPAD_LEAD);
        verify_render_seconds(step_s * 64.0f);
        audio_sample_viz(&app->viz);
        CHECK(app->viz.band_bass_replaced, "[VERIFY] recorded bassline replaces the band bass");
        CHECK(app->viz.player_chord >= 0 && app->viz.loop_track_has[DPAD_CHORDS],
              "[VERIFY] recorded chords keep driving the harmony (%s)", app->viz.player_chord_name);
        float with_parts = verify_rms_for(2.0f);
        CHECK(with_parts > 0.03f, "[VERIFY] loop of lead + bass + chords plays rms %.4f", with_parts);

        audio_clear_loop_part(LOOPPART_BASS);
        audio_sample_viz(&app->viz);
        CHECK(!app->viz.band_bass_replaced && app->viz.loop_track_has[DPAD_LEAD] &&
              app->viz.loop_track_has[DPAD_CHORDS], "[VERIFY] clearing the bass brings the band bass back, keeps the rest");
        audio_clear_loop_part(LOOPPART_CHORDS);
        audio_sample_viz(&app->viz);
        CHECK(app->viz.player_chord < 0, "[VERIFY] clearing chords hands the harmony back to the band");

        /* live bass & chords without recording: step the cart aside for the rest of this bar,
         * then hand back cleanly right at the start of the next coming bar */
        for (int i = 8000; i > 0; i--) {
            verify_render_seconds(0.002f);
            audio_sample_viz(&app->viz);
            if ((app->viz.step32 & 15) == 2) break;
        }
        audio_set_dpad_mode(DPAD_BASS);
        verify_set_perf(0, false, false, false, false, false);
        verify_render_seconds(step_s * 3.0f); /* steps 2..4 */
        verify_set_perf(-1, false, false, false, false, false);
        verify_render_seconds(step_s * 6.0f); /* still inside current bar (step ~11) */
        audio_sample_viz(&app->viz);
        bool bass_held_in_bar = app->viz.band_bass_replaced && (app->viz.step32 & 15) >= 8;
        verify_render_seconds(step_s * 7.0f); /* crosses step 0 of the next bar */
        audio_sample_viz(&app->viz);
        CHECK(bass_held_in_bar && !app->viz.band_bass_replaced,
              "[VERIFY] live bass owns current bar then hands back on next barline");

        for (int i = 8000; i > 0; i--) {
            verify_render_seconds(0.002f);
            audio_sample_viz(&app->viz);
            if ((app->viz.step32 & 15) == 2) break;
        }
        audio_set_dpad_mode(DPAD_CHORDS);
        verify_set_perf(6, false, false, false, false, false);
        verify_render_seconds(step_s * 3.0f);
        verify_set_perf(-1, false, false, false, false, false);
        verify_render_seconds(step_s * 6.0f); /* still inside current bar */
        audio_sample_viz(&app->viz);
        bool following = app->viz.player_chord >= 0 && (app->viz.step32 & 15) >= 8;
        verify_render_seconds(step_s * 7.0f); /* crosses step 0 of the next bar */
        audio_sample_viz(&app->viz);
        CHECK(following && app->viz.player_chord < 0,
              "[VERIFY] live chords lead current bar then hand back on next barline");
        audio_set_dpad_mode(DPAD_LEAD);
        audio_clear_loop();
        audio_set_backing(BACKING_SOLO);
        verify_render_seconds(1.0f);
    }

    /* Tape stop should wind the music down to silence */
    audio_set_backing(BACKING_FULL);
    verify_render_seconds(2.0f);
    verify_set_perf(-1, false, false, false, false, true);
    verify_render_seconds(2.5f);
    audio_render_frames_offline(buf, 4096);
    float tail = verify_rms(buf, 4096);
    CHECK(tail < 0.03f, "[VERIFY] tape stop tail rms %.4f", tail);
    verify_set_perf(-1, false, false, false, false, false);
    verify_render_seconds(0.5f);

    /* Drops: letting go mid-bar waits for the next downbeat, letting go just late lands now */
    set_cartridge(app, VIBE_HOUSE);
    audio_set_backing(BACKING_FULL);
    verify_render_seconds(0.5f);
    verify_set_perf(-1, false, false, true, false, false);
    verify_render_seconds(4.0f);
    verify_seek_mid_bar(app);
    verify_set_perf(-1, false, false, false, false, false);
    verify_render_seconds(0.02f);
    audio_sample_viz(&app->viz);
    float wait = app->viz.drop_in;
    CHECK(wait > 0.5f && wait <= 4.0f, "[VERIFY] build released mid-bar waits %.2f beats for the bar", wait);
    CHECK(app->viz.riser_amt > 0.3f, "[VERIFY] riser keeps going while waiting %.2f", app->viz.riser_amt);
    verify_render_seconds(wait * 60.0f / app->bpm + 0.05f);
    audio_sample_viz(&app->viz);
    CHECK(app->viz.drop_in < 0.0f && (app->viz.step32 & 15) <= 1, "[VERIFY] drop landed on the downbeat (step %d)",
          app->viz.step32 & 15);
    audio_pad(PAD_ROLL, true);
    verify_render_seconds(3.0f);
    verify_seek_mid_bar(app);
    audio_pad(PAD_ROLL, false);
    audio_sample_viz(&app->viz);
    CHECK(app->viz.drop_in > 0.0f && app->viz.roll_amt > 0.0f, "[VERIFY] roll keeps rolling to the bar (%.2f beats)",
          app->viz.drop_in);
    verify_render_seconds(2.5f);
    audio_sample_viz(&app->viz);
    CHECK(app->viz.drop_in < 0.0f && app->viz.roll_amt == 0.0f, "[VERIFY] roll dropped");
    for (int i = 0; i < 400; i++) {
        verify_render_seconds(0.005f);
        audio_sample_viz(&app->viz);
        if ((app->viz.step32 & 15) == 0 && app->viz.beat_phase > 0.1f) break;
    }
    audio_pad(PAD_BREAK, true);
    verify_render_seconds(4.0f * 4.0f * 60.0f / app->bpm);
    audio_pad(PAD_BREAK, false);
    audio_sample_viz(&app->viz);
    CHECK(app->viz.drop_in < 0.0f, "[VERIFY] breakdown released just late drops at once");
    verify_render_seconds(1.0f);

    /* D-pad modes */
    audio_set_backing(BACKING_SOLO);
    audio_set_dpad_mode(DPAD_BASS);
    verify_set_perf(0, false, false, false, false, false);
    float bass_v = verify_rms_for(0.4f);
    audio_sample_viz(&app->viz);
    CHECK(bass_v > 0.02f && app->viz.active_midi > 0 && app->viz.active_midi < 60,
          "[VERIFY] bass mode rms %.4f midi %d", bass_v, app->viz.active_midi);
    int bass_down = app->viz.active_midi;
    verify_set_perf(4, false, false, false, false, false); /* UP = octave above DOWN */
    verify_render_seconds(0.15f);
    audio_sample_viz(&app->viz);
    int bass_up = app->viz.active_midi;
    CHECK(bass_up == bass_down + 12, "[VERIFY] bass UP is an octave above DOWN (%d vs %d)", bass_up, bass_down);
    verify_set_perf(-1, false, false, false, false, false);
    verify_render_seconds(0.5f);
    verify_set_perf(2, false, true, false, false, false);
    float bass_arp = verify_rms_for(1.0f);
    CHECK(bass_arp > 0.02f, "[VERIFY] bass arp rms %.4f", bass_arp);
    verify_set_perf(-1, false, false, false, false, false);
    verify_render_seconds(0.5f);
    audio_set_dpad_mode(DPAD_CHORDS);
    verify_set_perf(4, false, false, false, false, false);
    float chord_v = verify_rms_for(0.4f);
    verify_set_perf(-1, false, false, false, false, false);
    float chord_rel = verify_rms_for(1.5f);
    CHECK(chord_v > 0.02f && chord_rel < chord_v, "[VERIFY] chords mode rms %.4f, released %.4f", chord_v, chord_rel);
    audio_set_dpad_mode(DPAD_LEAD);

    /* Shoulder modes: DJ kill lows thins the band, Express harmony adds a voice */
    audio_set_backing(BACKING_FULL);
    verify_render_seconds(1.0f);
    float band_v = verify_rms_for(1.0f);
    Performance dj = {.degree = -1, .kill_low = true};
    audio_set_performance(&dj);
    verify_render_seconds(0.3f);
    float killed = verify_rms_for(1.0f);
    CHECK(killed < band_v * 0.8f, "[VERIFY] DJ kill lows %.4f -> %.4f", band_v, killed);
    dj.kill_low = false;
    audio_set_performance(&dj);
    verify_render_seconds(0.5f);
    float treble = verify_treble_for(1.0f);
    dj.lowpass = true;
    audio_set_performance(&dj);
    verify_render_seconds(1.5f);
    float lp = verify_treble_for(1.0f);
    dj.lowpass = false;
    dj.echo_throw = true;
    audio_set_performance(&dj);
    float thrown = verify_rms_for(0.5f);
    dj.echo_throw = false;
    audio_set_performance(&dj);
    CHECK(lp < treble * 0.4f && thrown < 1.5f, "[VERIFY] DJ low-pass treble %.4f -> %.4f, echo throw %.4f",
          treble, lp, thrown);
    verify_render_seconds(1.5f);
    audio_set_backing(BACKING_SOLO);
    verify_render_seconds(1.0f);
    verify_set_perf(4, false, false, false, false, false);
    float solo = verify_rms_for(0.4f);
    Performance ex = {.degree = 2, .harmony = true, .bend = true, .vibrato = true};
    audio_set_performance(&ex);
    float harm = verify_rms_for(0.6f);
    ex.gate = true;
    audio_set_performance(&ex);
    float gated = verify_rms_for(0.6f);
    Performance off = {.degree = -1};
    audio_set_performance(&off);
    CHECK(harm > solo * 1.05f && gated < harm && gated > 0.005f,
          "[VERIFY] express lead %.4f, harmony %.4f, gated %.4f", solo, harm, gated);
    verify_render_seconds(1.0f);

    /* Pad modes: drum kit repeats when held, FX pads all make noise, rewind restarts the track */
    audio_set_pad_mode(PADMODE_DRUMKIT);
    audio_pad(PAD_ROLL, true);
    verify_render_seconds(0.4f);
    float hats = verify_rms_for(1.0f);
    audio_pad(PAD_ROLL, false);
    CHECK(hats > 0.01f, "[VERIFY] drum kit held hat repeats rms %.4f", hats);
    verify_render_seconds(0.5f);

    /* Kit hold-repeats overdub into the loop (not only the first tap) */
    {
        audio_clear_loop();
        audio_set_backing(BACKING_SOLO);
        audio_set_loop_rec(true);
        audio_pad(PAD_ROLL, true); /* hat */
        verify_render_seconds(1.6f);
        audio_pad(PAD_ROLL, false);
        audio_set_loop_rec(false);
        audio_sample_viz(&app->viz);
        int hat_hits = 0;
        for (int s = 0; s < LOOP_STEPS; s++) {
            if (app->viz.loop_drums[s] & (1u << DRUM_HAT)) hat_hits++;
        }
        CHECK(hat_hits >= 4, "[VERIFY] kit hold repeats record into the loop (%d steps)", hat_hits);
        audio_clear_loop();
        verify_render_seconds(0.3f);
    }
    audio_set_pad_mode(PADMODE_FX);
    const char *fxn[PAD_COUNT] = {"AIR HORN", "LASER", "SIREN", "REWIND"};
    audio_set_backing(BACKING_FULL);
    verify_render_seconds(2.0f);
    for (int pd = 0; pd < PAD_COUNT; pd++) {
        audio_set_backing(pd == PAD_BREAK ? BACKING_FULL : BACKING_SOLO);
        verify_render_seconds(pd == PAD_BREAK ? 1.0f : 1.2f);
        audio_pad((PadId)pd, true);
        float v = verify_rms_for(0.6f);
        audio_sample_viz(&app->viz);
        if (pd == PAD_BREAK) CHECK(app->viz.rewinding, "[VERIFY] rewind engaged");
        audio_pad((PadId)pd, false);
        CHECK(v > 0.02f && v < 1.5f, "[VERIFY] fx pad %-10s rms %.4f", fxn[pd], v);
    }
    audio_sample_viz(&app->viz);
    CHECK(!app->viz.rewinding && app->viz.step32 < 2, "[VERIFY] rewind restarted the track (step %d)", app->viz.step32);
    verify_render_seconds(1.0f);
    audio_set_pad_mode(PADMODE_PERFORM);
    audio_set_backing(BACKING_SOLO);
    verify_render_seconds(1.0f);

    /* User cart bank & Studio helpers: blank cart, preset copy, chord/note preview, delete */
    {
        int before = audio_cart_count();
        CartId copy = audio_cart_duplicate(VIBE_HOUSE);
        CHECK(copy >= 0 && audio_cart_is_user(copy), "[VERIFY] duplicate core cart");
        CHECK(audio_cart_count() == before + 1, "[VERIFY] user cart count grew");
        set_cart(app, copy);
        CHECK(app->cart_id == copy, "[VERIFY] set_cart to user copy");
        audio_set_backing(BACKING_FULL);
        verify_render_seconds(0.5f);
        float band = verify_rms_for(0.4f);
        CHECK(band > 0.02f, "[VERIFY] user cart plays band rms %.4f", band);

        /* Blank user cart + preset copy + preview voices */
        CartId blank = audio_cart_create_blank();
        CHECK(blank >= 0 && audio_cart_is_user(blank), "[VERIFY] create blank user cart");
        set_cart(app, blank);
        bool copied_preset = audio_cart_copy_into(blank, VIBE_ACID);
        CHECK(copied_preset, "[VERIFY] copy preset into user cart");
        CHECK(fabsf(app->bpm - audio_bpm_for(VIBE_ACID)) < 0.5f, "[VERIFY] copy preset updated live bpm");
        audio_set_backing(BACKING_SOLO);
        verify_render_seconds(0.4f);
        audio_preview_chord(0);
        float prev_ch = verify_rms_for(0.25f);
        CHECK(prev_ch > 0.01f, "[VERIFY] studio chord preview rms %.4f", prev_ch);
        verify_render_seconds(0.6f);
        audio_preview_note(2);
        float prev_nt = verify_rms_for(0.2f);
        CHECK(prev_nt > 0.01f, "[VERIFY] studio note preview rms %.4f", prev_nt);

        bool del_blank = audio_cart_delete(blank);
        CHECK(del_blank, "[VERIFY] delete blank user cart");
        bool deleted = audio_cart_delete(copy);
        CHECK(deleted, "[VERIFY] delete user cart");
        CHECK(audio_cart_count() == before, "[VERIFY] user cart count restored");

        /* End-to-end Studio UI flow: Deck -> Fork & Edit -> Beat Grid -> Harmony -> Synth -> Rename -> Exit */
        audio_set_playing(false);
        audio_set_playing(true);
        set_cartridge(app, VIBE_HOUSE);
        verify_set_backing(app, BACKING_SOLO);
        app_open_cart_menu(app);
        CHECK(app->cart_menu_open && !app->cart_edit_open, "[VERIFY] open cartridge deck");

        InputState ev;
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_A] = ev.down[BTN_A] = true;
        app_update_cart_menu(app, &ev, 0.016f); /* forks VIBE_HOUSE into user slot and enters Studio */
        bool entered = app->cart_edit_open && audio_cart_is_user(app->cart_edit_id);
        CHECK(entered, "[VERIFY] fork core cart into full-screen studio");

        CartId sid = app->cart_edit_id;
        /* Toggle step 1 on Kick (initially '.') -> should become 'x' */
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_A] = ev.down[BTN_A] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        char st1 = studio_lane_step_char(sid, 0, 0, 1);
        CHECK(st1 == 'x', "[VERIFY] studio beat grid toggle step ('%c')", st1);

        /* Bass lane: verify expanded intervals (-7, -5) and per-note wobble speed (W1..W6) */
        app->cart_edit_pat_row = 4;
        app->cart_edit_pat_step = 0; /* initially '.' on Sunset House */
        for (int k = 0; k < 9; k++) { /* 9 X presses from '.' -> index 8 ('l' = -7) */
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_X] = ev.down[BTN_X] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        char bass_ch7 = studio_lane_step_char(sid, 4, 0, 0);
        int b_off7 = 0;
        const char *b_sh7 = "";
        audio_bass_step_info(bass_ch7, &b_off7, NULL, &b_sh7, NULL);
        CHECK(strcmp(b_sh7, "-7") == 0 && b_off7 == -1, "[VERIFY] bass lane -7 interval ('%c' -> %s)", bass_ch7, b_sh7);

        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_X] = ev.down[BTN_X] = true;
        app_update_cart_menu(app, &ev, 0.016f); /* 10th X press -> index 9 ('v' = -5) */
        char bass_ch = studio_lane_step_char(sid, 4, 0, 0);
        int b_off = 0;
        const char *b_sh = "";
        audio_bass_step_info(bass_ch, &b_off, NULL, &b_sh, NULL);
        CHECK(strcmp(b_sh, "-5") == 0 && b_off == -3, "[VERIFY] bass lane -5 interval ('%c' -> %s)", bass_ch, b_sh);

        for (int k = 0; k < 3; k++) { /* norm/acc -> W1 -> W2 */
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_Y] = ev.down[BTN_Y] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        char wob_ch = studio_bass_wob_char(sid, 0, 0);
        CHECK(wob_ch != '.', "[VERIFY] bass lane per-step wobble set ('%c')", wob_ch);

        /* Verify per-note wobble speed audibly changes LFO rate (W1 slow vs W6 fast) */
        audio_set_backing(BACKING_SOLO);
        audio_set_seq_paused(true);
        verify_render_seconds(2.2f);
        audio_preview_bass_step('R', '1'); /* slow 1x wobble: filter starts closed in first 60ms */
        float w1_open = verify_treble_for(0.06f);
        verify_render_seconds(2.2f);
        audio_preview_bass_step('R', '6'); /* fast 6x wobble: filter sweeps wide open in first 60ms */
        float w6_open = verify_treble_for(0.06f);
        CHECK(w6_open > w1_open * 1.55f && w6_open > 0.010f,
              "[VERIFY] per-note bass wobble speed W1 vs W6 (60ms treble %.4f vs %.4f)", w1_open, w6_open);
        audio_set_seq_paused(false);

        /* Chords lane: verify strumming & chop articulations */
        verify_render_seconds(1.5f);
        audio_preview_chord_artic(0, 1); /* CHOP */
        verify_render_seconds(0.18f);
        float chop_tail = verify_rms_for(0.20f);
        verify_render_seconds(0.8f);
        audio_preview_chord_artic(0, 0); /* STRAIGHT */
        verify_render_seconds(0.18f);
        float straight_tail = verify_rms_for(0.20f);
        CHECK(chop_tail < straight_tail * 0.45f && straight_tail > 0.008f,
              "[VERIFY] chord chop decays tighter than straight (%.4f vs %.4f)", chop_tail, straight_tail);
        verify_render_seconds(0.8f);
        audio_preview_chord_artic(0, 2); /* STRUM UP */
        float strum_rms = verify_rms_for(0.25f);
        CHECK(strum_rms > 0.015f, "[VERIFY] chord strum up renders cleanly (rms %.4f)", strum_rms);
        audio_set_backing(BACKING_FULL);

        /* Verify sequencer CHORDS track arrangement actually drives live audio (even with soloed chords) */
        audio_set_solo_stem(1); /* isolate Chords stem */
        app->cart_edit_pat_row = BEAT_LANES;
        app->cart_edit_field = 5;
        app->cart_edit_pat_step = 3; /* CLEAR BAR on Chords */
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_A] = ev.down[BTN_A] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        verify_render_seconds(1.8f); /* let previous chord + reverb tail decay */
        float empty_chords_rms = verify_rms_for(0.8f);

        /* Arrange intra-bar chords (I, +8, IV, V) with chops & strums on CHORDS lane */
        app->cart_edit_pat_row = 5;
        for (int s = 0; s < 16; s += 2) {
            app->cart_edit_pat_step = s;
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_X] = ev.down[BTN_X] = true;
            for (int k = 0; k < (s % 4 == 0 ? 1 : 6); k++) app_update_cart_menu(app, &ev, 0.016f);
            if (s == 4 || s == 12) {
                memset(&ev, 0, sizeof(ev));
                ev.pressed[BTN_Y] = ev.down[BTN_Y] = true;
                app_update_cart_menu(app, &ev, 0.016f); /* CHOP */
            }
        }
        verify_render_seconds(0.2f);
        float arranged_chords_rms = verify_rms_for(1.0f);
        CHECK(empty_chords_rms < 0.005f && arranged_chords_rms > 0.04f,
              "[VERIFY] sequenced chord arrangement plays clearly (%.4f -> %.4f)",
              empty_chords_rms, arranged_chords_rms);
        audio_set_solo_stem(0);

        /* R1 -> Harmony tab, nudge chord A1 up with A */
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_R1] = ev.down[BTN_R1] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        app->cart_edit_col = 1;
        app->cart_edit_field = 0;
        int deg_before = studio_prog_degree(sid, 0);
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_A] = ev.down[BTN_A] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        int deg_after = studio_prog_degree(sid, 0);
        CHECK(app->cart_edit_page == CART_PAGE_HARMONY && deg_after == deg_before + 1,
              "[VERIFY] studio harmony chord step (%d -> %d)", deg_before, deg_after);

        /* R1 -> Synth tab, nudge BPM up with RIGHT */
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_R1] = ev.down[BTN_R1] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        float bpm_before = app->bpm;
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        CHECK(app->cart_edit_page == CART_PAGE_SYNTH && fabsf(app->bpm - (bpm_before + 1.0f)) < 0.2f,
              "[VERIFY] studio synth fader bpm nudge (%.0f -> %.0f)", bpm_before, app->bpm);

        /* Regression check: cycling CHORD / PAD VOICE across all 5 voices must never mute/alter the kick drum */
        audio_set_backing(BACKING_SOLO);
        verify_render_seconds(1.8f);
        audio_trigger_drum(DRUM_KICK, 1.0f, false);
        float kick_saw = verify_rms_for(0.25f);
        app->cart_edit_field = 8; /* CHORD / PAD VOICE */
        for (int m = 0; m < 4; m++) {
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
            app_update_cart_menu(app, &ev, 0.016f);
            verify_render_seconds(1.2f); /* let any chord preview decay */
            audio_trigger_drum(DRUM_KICK, 1.0f, false);
            float kick_m = verify_rms_for(0.25f);
            CHECK(fabsf(kick_m - kick_saw) < kick_saw * 0.03f,
                  "[VERIFY] kick drum unchanged on pad voice %d (%.4f vs %.4f)", m + 1, kick_m, kick_saw);
        }
        audio_set_backing(BACKING_FULL);
        app->cart_edit_field = 0;

        /* R1 -> Drums -> verify configurable turnaround fill & interval */
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_R1] = ev.down[BTN_R1] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        CHECK(app->cart_edit_page == CART_PAGE_DRUMS, "[VERIFY] studio drums tab");

        app->cart_edit_field = 1; /* TURNAROUND FILL: starts AUTO (0) -> RIGHT -> OFF (1) */
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        audio_cue_turnaround_preview();
        verify_render_seconds(0.08f);
        audio_sample_viz(&app->viz);
        CHECK(!app->viz.in_fill, "[VERIFY] turnaround OFF suppresses fill on bar 8");

        /* Step through SUBTLE -> CLUB ROLL -> BREAK CHOP -> DROP-OUT MUTE (5) */
        audio_set_backing(BACKING_DRUMS);
        for (int k = 0; k < 2; k++) { /* -> CLUB SNARE ROLL (3) */
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        audio_cue_turnaround_preview();
        verify_render_seconds(0.35f);
        audio_sample_viz(&app->viz);
        bool roll_in_fill = app->viz.in_fill;
        float roll_fill_rms = verify_rms_for(0.35f);

        for (int k = 0; k < 2; k++) { /* -> DROP-OUT MUTE (5) */
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        audio_cue_turnaround_preview();
        verify_render_seconds(0.35f); /* let pre-dropout hits decay; now inside steps 10..14 silence */
        float dropout_rms = verify_rms_for(0.35f);
        CHECK(roll_in_fill && roll_fill_rms > 0.08f && dropout_rms < roll_fill_rms * 0.35f,
              "[VERIFY] turnaround club roll vs drop-out mute (%.4f vs %.4f)", roll_fill_rms, dropout_rms);

        /* Step to RANDOM FILL (7) and verify consecutive turnarounds vary cleanly */
        for (int k = 0; k < 2; k++) { /* -> TOM PITCH ROLL (6) -> RANDOM FILL (7) */
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        float rand_rms[4];
        bool rand_varied = false;
        for (int k = 0; k < 4; k++) {
            audio_cue_turnaround_preview();
            verify_render_seconds(0.30f);
            rand_rms[k] = verify_rms_for(0.35f);
            if (k > 0 && fabsf(rand_rms[k] - rand_rms[k - 1]) > 0.015f) rand_varied = true;
        }
        CHECK(rand_varied, "[VERIFY] random turnaround varies across phrases (%.3f, %.3f, %.3f, %.3f)",
              rand_rms[0], rand_rms[1], rand_rms[2], rand_rms[3]);

        /* Row 3 on DRUMS: DROP IMPACT (8 styles + X = TEST DROP) */
        audio_set_backing(BACKING_SOLO);
        audio_set_seq_paused(true);
        verify_render_seconds(1.2f);
        app->cart_edit_field = 3;
        /* SUNSET HOUSE starts at 808 + BLOOM (2); step to DRY CUT (6): +4 presses */
        for (int k = 0; k < 4; k++) {
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        verify_render_seconds(1.2f);
        audio_preview_drop_impact();
        float dry_drop_rms = verify_rms_for(0.25f);
        /* Step -> RANDOM (7) -> AUTO (0) -> CLUB SMASH (1): +3 presses */
        for (int k = 0; k < 3; k++) {
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        verify_render_seconds(1.2f);
        audio_preview_drop_impact();
        float smash_drop_rms = verify_rms_for(0.25f);
        CHECK(smash_drop_rms > 0.12f && dry_drop_rms < 0.005f,
              "[VERIFY] drop impact club smash vs dry cut (%.4f vs %.4f)", smash_drop_rms, dry_drop_rms);

        /*Also verify DUB SIREN drop impact (4) triggers siren + echo */
        for (int k = 0; k < 3; k++) { /* CLUB SMASH (1) -> 808 (2) -> SUB DIVE (3) -> DUB SIREN (4) */
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        verify_render_seconds(1.2f);
        audio_preview_drop_impact();
        float siren_drop_rms = verify_rms_for(0.30f);
        CHECK(siren_drop_rms > 0.10f, "[VERIFY] drop impact dub siren (%.4f)", siren_drop_rms);

        /* Verify new TR-808 & 12-bit Crunch drum kits + FM Donk bass + Warm Organ chords render cleanly */
        app->cart_edit_field = 0;
        for (int k = 0; k < 3; k++) { /* CLUB -> BREAK -> BRUSHED -> TR-808 (3) */
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        verify_render_seconds(0.8f);
        audio_trigger_drum(DRUM_KICK, 1.0f, false);
        float k808_rms = verify_rms_for(0.22f);
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true; /* -> 12-BIT CRUNCH (4) */
        app_update_cart_menu(app, &ev, 0.016f);
        verify_render_seconds(0.8f);
        audio_trigger_drum(DRUM_SNARE, 1.0f, false);
        float crunch_rms = verify_rms_for(0.20f);
        CHECK(k808_rms > 0.12f && crunch_rms > 0.06f,
              "[VERIFY] TR-808 kick (%.4f) and 12-bit crunch snare (%.4f)", k808_rms, crunch_rms);

        audio_set_seq_paused(false);
        audio_set_backing(BACKING_FULL);
        app->cart_edit_field = 0;

        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_R1] = ev.down[BTN_R1] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        CHECK(app->cart_edit_page == CART_PAGE_MIX, "[VERIFY] studio mix tab");

        /* Boost CHORDS / PAD LVL (row 0) from 100% up to 180% and verify chord level grows */
        audio_set_backing(BACKING_SOLO);
        verify_render_seconds(1.0f);
        audio_preview_chord_artic(0, 0);
        float ch_100 = verify_rms_for(0.25f);
        for (int k = 0; k < 16; k++) {
            memset(&ev, 0, sizeof(ev));
            ev.pressed[BTN_RIGHT] = ev.down[BTN_RIGHT] = true;
            app_update_cart_menu(app, &ev, 0.016f);
        }
        verify_render_seconds(1.0f);
        audio_preview_chord_artic(0, 0);
        float ch_180 = verify_rms_for(0.25f);
        CHECK(ch_180 > ch_100 * 1.55f, "[VERIFY] mix tab boosts chords (%.4f -> %.4f)", ch_100, ch_180);
        audio_set_backing(BACKING_FULL);

        /* R1 on tab 5 wraps cleanly back to tab 1 (BEAT) now that Studio is 5 tabs */
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_R1] = ev.down[BTN_R1] = true;
        app_update_cart_menu(app, &ev, 0.016f);
        CHECK(app->cart_edit_page == CART_PAGE_BEAT, "[VERIFY] studio 5-tab bar wraps MIX -> BEAT");

        /* Rename via Studio header click (or Cart Deck Y) */
        memset(&ev, 0, sizeof(ev));
        ev.mouse_pressed = true;
        ev.mouse_x = 180;
        ev.mouse_y = 18;
        app_update_cart_menu(app, &ev, 0.016f);
        CHECK(app->cart_rename_mode, "[VERIFY] studio header opens rename modal");
        memset(&ev, 0, sizeof(ev));
        ev.pressed[BTN_X] = ev.down[BTN_X] = true; /* clear name */
        app_update_cart_menu(app, &ev, 0.016f);
        memset(&ev, 0, sizeof(ev));
        snprintf(ev.typed, sizeof(ev.typed), "CLUB");
        ev.key_return = true;
        app_update_cart_menu(app, &ev, 0.016f);
        bool renamed = !app->cart_rename_mode && strcmp(audio_cart_name(sid), "CLUB") == 0;
        CHECK(renamed, "[VERIFY] studio rename typed '%s'", audio_cart_name(sid));

        /* Verify idle timer stays 0 in Studio & Play-Mode latched arp does not bleed or get lost */
        app->arp_latched = true;
        app->cart_arp_preview = false;
        memset(&ev, 0, sizeof(ev));
        app_update_instrument(app, &ev, 30.0f);
        app_update_instrument(app, &ev, 35.0f); /* 65s idle inside Studio must NOT trigger sleep */
        CHECK(app->playing && app->cart_edit_open && app->idle_timer == 0.0f && !app->arp_on,
              "[VERIFY] studio blocks idle sleep & isolates play-mode latched arp");

        app_exit_cart_studio(app);
        CHECK(!app->cart_edit_open && !app->cart_menu_open && app->backing == BACKING_SOLO && app->arp_on,
              "[VERIFY] exit studio restores session backing & latched arp");
        app->arp_latched = false;
        verify_set_perf(-1, false, false, false, false, false);
        bool clean_sid = audio_cart_delete(sid);
        CHECK(clean_sid && audio_cart_count() == before, "[VERIFY] cleanup studio test cart");
        set_cartridge(app, VIBE_HOUSE);
    }

    /* QA Sweep additions: v6 binary layout, 12 chromatic keys, stem solo isolation,
     * master volume, tap tempo, bar-synced REC arm, 2/4/8B loop tiling, SOLO click,
     * Studio undo + pattern shift + gamepad rename, user cart reorder, WAV + .cart export/import,
     * and atomic carts.dat persistence + NaN sanitization. */
    {
        CHECK(sizeof(UserCart) == 2564, "[VERIFY] UserCart v6 binary layout intact (%zu bytes)", sizeof(UserCart));
        CHECK(KEY_COUNT == 12, "[VERIFY] 12 chromatic keys available (%d)", (int)KEY_COUNT);

        /* Enharmonic spelling follows passed MusicKey, not unlocked Engine g.key */
        verify_set_key(app, KEY_F);
        char lbl_fs[12], lbl_eb[12];
        audio_dpad_label_cart_ex(DPAD_LEAD, VIBE_HOUSE, SYNTH_JUNO, KEY_FS, 0, false, lbl_fs);
        audio_dpad_label_cart_ex(DPAD_LEAD, VIBE_HOUSE, SYNTH_JUNO, KEY_EB, 0, false, lbl_eb);
        CHECK(strncmp(lbl_fs, "F#", 2) == 0 && strncmp(lbl_eb, "Eb", 2) == 0,
              "[VERIFY] enharmonic key labels (%s vs %s)", lbl_fs, lbl_eb);

        /* Stem solo isolation on A-pad stab, B-pad boom, and FX horn */
        verify_set_backing(app, BACKING_SOLO);
        verify_render_seconds(2.2f); /* let prior reverb/delay tails decay completely */
        audio_set_solo_stem(2); /* solo Bass only */
        audio_pad(PAD_STAB, true);
        audio_pad(PAD_BOOM, true);
        float solo_leak_ab = verify_rms_for(0.25f);
        audio_pad(PAD_STAB, false);
        audio_pad(PAD_BOOM, false);
        verify_set_pad_mode(app, PADMODE_FX);
        audio_pad(PAD_STAB, true); /* FX air horn */
        float solo_leak_fx = verify_rms_for(0.25f);
        audio_pad(PAD_STAB, false);
        verify_set_pad_mode(app, PADMODE_PERFORM);
        audio_set_solo_stem(0);
        verify_render_seconds(0.8f);
        CHECK(solo_leak_ab < 0.0005f && solo_leak_fx < 0.0005f,
              "[VERIFY] stem solo isolates stab/boom (%.4f) & fx pads (%.4f)", solo_leak_ab, solo_leak_fx);

        /* Master volume & live tap tempo */
        verify_set_backing(app, BACKING_FULL);
        verify_render_seconds(0.5f);
        for (int k = 0; k < 20; k++) app_change_volume(app, -1);
        float muted_rms = verify_rms_for(0.3f);
        for (int k = 0; k < 20; k++) app_change_volume(app, 1);
        float unmuted_rms = verify_rms_for(0.3f);
        CHECK(muted_rms < 0.0001f && unmuted_rms > 0.05f,
              "[VERIFY] master volume mute/restore (%.5f -> %.4f)", muted_rms, unmuted_rms);

        app->tap_count = 0;
        app->tap_clock = 1.0f;
        app_tap_tempo(app);
        app->tap_clock = 1.5f; /* 0.5s delta = 120 BPM */
        app_tap_tempo(app);
        bool tapped_120 = fabsf(app->bpm - 120.0f) < 0.5f;
        app_reset_tempo(app);
        CHECK(tapped_120 && fabsf(app->bpm - audio_bpm_for(VIBE_HOUSE)) < 0.5f,
              "[VERIFY] tap tempo (120 BPM) & reset (%.0f BPM)", app->bpm);

        /* SOLO metronome click */
        verify_set_backing(app, BACKING_SOLO);
        verify_render_seconds(2.4f); /* let full-band reverb/delay tail decay completely */
        float solo_silent = verify_rms_for(0.6f);
        app_change_metronome(app, 1); /* METRO_SOLO */
        float solo_click = verify_rms_for(0.7f);
        app->metronome = METRO_OFF;
        audio_set_metronome(METRO_OFF);
        verify_render_seconds(0.2f);
        CHECK(solo_silent < 0.0005f && solo_click > 0.005f,
              "[VERIFY] SOLO metronome click (off %.5f -> solo %.4f)", solo_silent, solo_click);

        /* Bar-synced REC count-in (ARM -> live on next downbeat) */
        audio_clear_loop();
        verify_seek_mid_bar(app);
        app->loop_count_in = true;
        app_toggle_loop_rec(app);
        audio_sample_viz(&app->viz);
        bool was_armed = app->loop_rec_armed && app->viz.rec_in > 0.25f && !app->viz.loop_rec_live;
        InputState idle_in;
        memset(&idle_in, 0, sizeof(idle_in));
        verify_render_seconds(app->viz.rec_in * 60.0f / app->bpm + 0.1f);
        app_frame_update(app, &idle_in, 0.016f);
        bool went_live = app->loop_rec && app->viz.loop_rec_live && !app->loop_rec_armed;
        app_toggle_loop_rec(app);
        app->loop_count_in = false;
        app->loop_ui = false;
        CHECK(was_armed && went_live, "[VERIFY] bar-synced looper ARM count-in goes live on barline");

        /* Configurable 2/4/8-bar loop length with automatic pattern tiling */
        audio_clear_loop();
        app_change_loop_bars(app, -1); /* 4 -> 2 bars (32 steps) */
        audio_set_loop_rec(true);
        audio_trigger_drum(DRUM_KICK, 1.0f, true);
        audio_set_loop_rec(false);
        audio_sample_viz(&app->viz);
        int kstep = -1;
        for (int s = 0; s < 32; s++) {
            if (app->viz.loop_drums[s] & (1u << DRUM_KICK)) { kstep = s; break; }
        }
        app_change_loop_bars(app, 1); /* 2 -> 4 bars (64 steps) */
        app_change_loop_bars(app, 1); /* 4 -> 8 bars (128 steps) */
        audio_sample_viz(&app->viz);
        bool tiled_8b = (kstep >= 0) && (app->viz.loop_steps == 128) &&
                        ((app->viz.loop_drums[kstep]      & (1u << DRUM_KICK)) != 0) &&
                        ((app->viz.loop_drums[kstep + 32] & (1u << DRUM_KICK)) != 0) &&
                        ((app->viz.loop_drums[kstep + 64] & (1u << DRUM_KICK)) != 0) &&
                        ((app->viz.loop_drums[kstep + 96] & (1u << DRUM_KICK)) != 0);
        CHECK(tiled_8b, "[VERIFY] 2B -> 4B -> 8B loop length tiles recorded steps (step %d)", kstep);
        app_change_loop_bars(app, -1); /* back to 4 bars */
        audio_clear_loop();

        /* Studio Undo, Beat SHIFT >>, Gamepad Rename (SELECT+Y), User slot reorder, WAV + .cart I/O */
        app_open_cart_menu(app);
        InputState sev;
        memset(&sev, 0, sizeof(sev));
        sev.pressed[BTN_A] = sev.down[BTN_A] = true;
        app_update_cart_menu(app, &sev, 0.016f); /* fork Sunset House into User slot */
        CartId u1 = app->cart_edit_id;

        /* Beat toolbar SHIFT >> (tool 4) shifts Kick 'X...X...X...X...' -> '.X...X...X...X..' */
        app->cart_edit_pat_row = BEAT_LANES;
        app->cart_edit_field = 0;
        app->cart_edit_pat_step = 4;
        memset(&sev, 0, sizeof(sev));
        sev.pressed[BTN_A] = sev.down[BTN_A] = true;
        app_update_cart_menu(app, &sev, 0.016f);
        bool shifted = studio_lane_step_char(u1, 0, 0, 0) == '.' &&
                       studio_lane_step_char(u1, 0, 0, 1) == 'X';

        /* SELECT + B triggers Studio Undo from anywhere */
        memset(&sev, 0, sizeof(sev));
        sev.down[BTN_SELECT] = true;
        sev.pressed[BTN_B] = sev.down[BTN_B] = true;
        app_update_cart_menu(app, &sev, 0.016f);
        bool undone = studio_lane_step_char(u1, 0, 0, 0) == 'X' &&
                      studio_lane_step_char(u1, 0, 0, 1) == '.';
        CHECK(shifted && undone, "[VERIFY] studio pattern SHIFT >> and SELECT+B undo");

        /* SELECT + Y opens Rename modal on gamepad without mouse */
        memset(&sev, 0, sizeof(sev));
        sev.down[BTN_SELECT] = true;
        sev.pressed[BTN_Y] = sev.down[BTN_Y] = true;
        app_update_cart_menu(app, &sev, 0.016f);
        bool gp_rename = app->cart_rename_mode;
        memset(&sev, 0, sizeof(sev));
        sev.pressed[BTN_START] = sev.down[BTN_START] = true; /* save & close rename */
        app_update_cart_menu(app, &sev, 0.016f);
        CHECK(gp_rename && !app->cart_rename_mode, "[VERIFY] studio SELECT+Y gamepad rename shortcut");

        app_exit_cart_studio(app);

        /* Reorder two user carts */
        CartId u2 = audio_cart_create_blank();
        CartId moved_to = CART_ID_NONE;
        bool moved_ok = audio_cart_move(u1, 1, &moved_to);
        CHECK(moved_ok && moved_to == u2 && strcmp(audio_cart_name(u1), "NEW BEAT 2") == 0,
              "[VERIFY] reorder user cart slots");

        /* After swap: slot u1 holds "NEW BEAT 2", slot u2 holds forked "SUNSET HOUSE" */
        SDL_setenv("JAMMR_EXPORT_DIR", dir, 1);
        char wav_path[512] = "", cart_path[512] = "";
        bool wav_ok = audio_cart_export_wav(VIBE_HOUSE, wav_path, (int)sizeof(wav_path));
        bool cart_ok = audio_cart_export_file(u2, cart_path, (int)sizeof(cart_path));
        long wav_sz = 0;
        if (wav_ok && wav_path[0]) {
            FILE *wf = fopen(wav_path, "rb");
            if (wf) {
                fseek(wf, 0, SEEK_END);
                wav_sz = ftell(wf);
                fclose(wf);
            }
            remove(wav_path);
        }
        audio_cart_delete(u2);
        char imp_name[32] = "";
        int imp_n = audio_cart_import_dir_scan(imp_name, (int)sizeof(imp_name));
        if (cart_path[0]) remove(cart_path);
        SDL_setenv("JAMMR_EXPORT_DIR", "", 1);
        CHECK(wav_ok && wav_sz > 500000L, "[VERIFY] 4-bar WAV loop bounce (%ld bytes)", wav_sz);
        CHECK(cart_ok && imp_n == 1 && strcmp(imp_name, "SUNSET HOUSE") == 0,
              "[VERIFY] .cart file export & directory import ('%s')", imp_name);

        /* Atomic carts.dat save + reload + NaN sanitization via JAMMR_CARTS_PATH */
        char tmp_bank[512];
        snprintf(tmp_bank, sizeof(tmp_bank), "%s/verify_carts.dat", dir);
        SDL_setenv("JAMMR_CARTS_PATH", tmp_bank, 1);
        UserCart *mut = audio_cart_user_mutable(VIBE_COUNT);
        if (mut) mut->bpm = 0.0f / 0.0f; /* inject NaN to test load sanitizer */
        cart_store_shutdown(); /* atomic write to tmp_bank */
        cart_store_init();     /* reload & sanitize from tmp_bank */
        float healed_bpm = audio_cart_bpm(VIBE_COUNT);
        while (audio_cart_user_count() > 0) audio_cart_delete(VIBE_COUNT);
        remove(tmp_bank);
        SDL_setenv("JAMMR_CARTS_PATH", "", 1);
        CHECK(isfinite(healed_bpm) && healed_bpm >= 60.0f && healed_bpm <= 200.0f,
              "[VERIFY] atomic carts.dat save/load + NaN sanitization (%.0f BPM)", healed_bpm);

        set_cartridge(app, VIBE_HOUSE);
        verify_set_key(app, KEY_F);

        /* Verify all expanded Bass engines (9), Chord/Pad voices (9 + 6 live), and Drum kits (8) */
        CartId snd_c = audio_cart_duplicate(VIBE_HOUSE);
        UserCart *su = audio_cart_user_mutable(snd_c);
        CHECK(snd_c >= 0 && su != NULL, "[VERIFY] fork test cart for expanded sound palette");
        if (su) {
            set_cart(app, snd_c);
            verify_set_backing(app, BACKING_SOLO);
            audio_set_seq_paused(true);
            verify_render_seconds(1.5f);

            const int new_basses[3] = {BASS_SLAP, BASS_GROWLER, BASS_PICKED};
            bool bass_ok = true;
            for (int bi = 0; bi < 3; bi++) {
                su->bass_style = new_basses[bi];
                audio_cart_sync_live(snd_c, false);
                verify_render_seconds(0.6f);
                audio_preview_bass();
                float b_rms = verify_rms_for(0.22f);
                if (!(b_rms > 0.04f && b_rms < 0.85f)) bass_ok = false;
            }
            CHECK(bass_ok, "[VERIFY] new bass engines (SLAP, GROWLER, PICKED) render cleanly");

            su->rhodes = false;
            su->pulse_beats = 0.0f;
            su->chord_timbre = CHORD_TIMBRE_WURLI;
            audio_cart_sync_live(snd_c, false);
            verify_render_seconds(0.8f);
            audio_preview_chord(0);
            float wurli_rms = verify_rms_for(0.25f);
            su->chord_timbre = CHORD_TIMBRE_CLAV;
            audio_cart_sync_live(snd_c, false);
            verify_render_seconds(0.8f);
            audio_preview_chord(0);
            float clav_rms = verify_rms_for(0.25f);
            CHECK(wurli_rms > 0.03f && clav_rms > 0.03f,
                  "[VERIFY] new chord voices WURLI (%.4f) & CLAV (%.4f)", wurli_rms, clav_rms);

            const uint8_t new_kits[3] = {KIT_EXTRA_LINN, KIT_EXTRA_INDUS, KIT_EXTRA_ACOUSTIC};
            bool kits_ok = true;
            for (int ki = 0; ki < 3; ki++) {
                su->kit_extra = new_kits[ki];
                audio_cart_sync_live(snd_c, false);
                verify_render_seconds(0.6f);
                audio_trigger_drum(DRUM_KICK, 1.0f, false);
                float k_rms = verify_rms_for(0.18f);
                verify_render_seconds(0.4f);
                audio_trigger_drum(DRUM_SNARE, 1.0f, false);
                float s_rms = verify_rms_for(0.18f);
                verify_render_seconds(0.4f);
                audio_trigger_drum(DRUM_CLAP, 1.0f, false);
                float c_rms = verify_rms_for(0.18f);
                if (!(k_rms > 0.08f && s_rms > 0.05f && c_rms > 0.03f)) kits_ok = false;
            }
            CHECK(kits_ok, "[VERIFY] new drum kits (80S LINN, INDUSTRIAL, STUDIO DRY) render kick/snare/clap");

            audio_set_seq_paused(false);
            audio_cart_delete(snd_c);
        }
        set_cartridge(app, VIBE_HOUSE);
        verify_set_backing(app, BACKING_FULL);

        /* Verify L1 tap cycles Synth in Lead mode, Bass Engine in Bass mode, and Chord Colour in Chords mode,
         * while L2 engages Build immediately on frame 1 in all three modes. */
        {
            InputState tap_down, tap_up, l2_hold;
            memset(&tap_down, 0, sizeof(tap_down));
            memset(&tap_up, 0, sizeof(tap_up));
            memset(&l2_hold, 0, sizeof(l2_hold));
            tap_down.pressed[BTN_L1] = tap_down.down[BTN_L1] = true;
            tap_up.released[BTN_L1] = true;
            l2_hold.pressed[BTN_L2] = l2_hold.down[BTN_L2] = true;

            verify_set_dpad_mode(app, DPAD_LEAD);
            SynthEngine se0 = app->synth_engine;
            app_frame_update(app, &tap_down, 0.016f);
            app_frame_update(app, &tap_up, 0.016f);
            bool lead_l1_ok = (app->synth_engine == (SynthEngine)((se0 + 1) % SYNTH_COUNT));

            verify_set_dpad_mode(app, DPAD_BASS);
            audio_sample_viz(&app->viz);
            int bs0 = app->viz.pbass_style;
            SynthEngine se_keep = app->synth_engine;
            app_frame_update(app, &tap_down, 0.016f);
            app_frame_update(app, &tap_up, 0.016f);
            bool bass_l1_ok = (app->viz.pbass_style == (bs0 + 1) % BASS_STYLE_COUNT) &&
                              (app->synth_engine == se_keep);
            app_frame_update(app, &l2_hold, 0.016f);
            bool bass_l2_instant = app->perf.build;
            memset(&tap_up, 0, sizeof(tap_up));
            app_frame_update(app, &tap_up, 0.016f);
            tap_up.released[BTN_L1] = true;

            verify_set_dpad_mode(app, DPAD_CHORDS);
            audio_sample_viz(&app->viz);
            int cs0 = app->viz.chord_style;
            app_frame_update(app, &tap_down, 0.016f);
            app_frame_update(app, &tap_up, 0.016f);
            bool chord_l1_ok = (app->viz.chord_style == (cs0 + 1) % CHORD_STYLE_COUNT) &&
                               (app->synth_engine == se_keep);
            app_frame_update(app, &l2_hold, 0.016f);
            bool chord_l2_instant = app->perf.build;
            memset(&tap_up, 0, sizeof(tap_up));
            app_frame_update(app, &tap_up, 0.016f);

            verify_set_dpad_mode(app, DPAD_LEAD);
            set_cartridge(app, VIBE_HOUSE);
            CHECK(lead_l1_ok && bass_l1_ok && chord_l1_ok && bass_l2_instant && chord_l2_instant,
                  "[VERIFY] L1 tap cycles active voice (lead/bass/chords) & L2 build is instant");
        }

        /* Verify Express shoulders audibly shape Bass (L2 octave) and Chords (L2 9th + R2 gate) */
        {
            verify_set_backing(app, BACKING_SOLO);
            verify_render_seconds(1.5f);
            verify_set_dpad_mode(app, DPAD_BASS);
            Performance b_dry = {.degree = 0};
            audio_set_performance(&b_dry);
            float bass_dry_tr = verify_treble_for(0.4f);
            Performance b_oct = {.degree = 0, .harmony = true};
            audio_set_performance(&b_oct);
            float bass_oct_tr = verify_treble_for(0.4f);

            verify_set_dpad_mode(app, DPAD_CHORDS);
            Performance c_open = {.degree = 0, .harmony = true};
            audio_set_performance(&c_open);
            float ch_9th_rms = verify_rms_for(0.5f);
            Performance c_gate = {.degree = 0, .harmony = true, .gate = true};
            audio_set_performance(&c_gate);
            float ch_gate_rms = verify_rms_for(0.5f);

            Performance p_off = {.degree = -1};
            audio_set_performance(&p_off);
            verify_set_dpad_mode(app, DPAD_LEAD);
            verify_set_backing(app, BACKING_FULL);
            CHECK(bass_oct_tr > bass_dry_tr * 1.15f && ch_9th_rms > 0.03f && ch_gate_rms < ch_9th_rms * 0.90f,
                  "[VERIFY] Express shoulders work on Bass (tr %.4f->%.4f) & Chords (9th %.4f, gated %.4f)",
                  bass_dry_tr, bass_oct_tr, ch_9th_rms, ch_gate_rms);
        }

        /* Verify Chord Arp recorded onto LOOPTRK_ARP keeps driving harmony across barlines,
         * and deleting an earlier user cart preserves a higher-index active user cart in-place */
        {
            set_cartridge(app, VIBE_HOUSE);
            verify_set_backing(app, BACKING_FULL);
            audio_clear_loop();
            verify_set_dpad_mode(app, DPAD_CHORDS);
            verify_set_loop_rec(app, true);
            audio_set_arp_mode(ARP_UP);
            verify_set_perf(2, false, true, false, false, false);
            verify_render_seconds(60.0f / app->bpm * 4.0f);
            verify_set_perf(-1, false, false, false, false, false);
            verify_set_loop_rec(app, false);
            verify_set_dpad_mode(app, DPAD_LEAD);
            verify_render_seconds(60.0f / app->bpm * 8.0f); /* cross 2 full barlines */
            audio_sample_viz(&app->viz);
            bool chord_arp_holds_harmony = app->viz.loop_track_has[LOOPTRK_ARP] && app->viz.player_chord >= 0;
            audio_clear_loop_part(LOOPPART_ARP);
            audio_sample_viz(&app->viz);
            bool chord_arp_releases = (app->viz.player_chord < 0);

            CartId del_c1 = audio_cart_duplicate(VIBE_HOUSE);
            CartId del_c2 = audio_cart_duplicate(VIBE_ACID);
            set_cart(app, del_c2);
            app->bpm = 148.0f;
            audio_set_bpm(148.0f);
            bool del_ok = audio_cart_delete(del_c1);
            bool u2_preserved = del_ok && (app->cart_id == del_c1) &&
                                (strcmp(audio_cart_name(app->cart_id), "WAREHOUSE 303") == 0) &&
                                (fabsf(app->bpm - 148.0f) < 0.5f);
            audio_cart_delete(app->cart_id);
            set_cartridge(app, VIBE_HOUSE);
            CHECK(chord_arp_holds_harmony && chord_arp_releases && u2_preserved,
                  "[VERIFY] looped Chord Arp holds harmony across bars & cart delete shifts active ID cleanly");
        }
    }

    return 0;
}
