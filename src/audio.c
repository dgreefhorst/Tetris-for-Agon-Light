#include <agon/vdp.h>
#include <agon/mos.h>
#include <agon/timer.h>
#include "audio.h"

/*
 * Sound only where it carries information: the thud of a piece landing and the
 * chime of a cleared row. No background music.
 *
 * Both effects use a soft sine so they sit under the game rather than on top of
 * it; the clear chime climbs one step per extra row, so a tetris sounds like a
 * bigger event than a single line.
 */

enum { A3 = 220, C4 = 262, E4 = 330, G4 = 392, A4 = 440, C5 = 523, E5 = 659 };

void audio_init(void) {
    vdp_audio_set_waveform(CH_SFX, VDP_AUDIO_WAVEFORM_SINEWAVE);
    vdp_audio_volume_envelope_ADSR(CH_SFX, 6, 70, 60, 90);
    vdp_audio_set_volume(CH_SFX, 0);
}

/* Land: a short, low, soft thud. */
void audio_sfx_lock(void) {
    vdp_audio_set_waveform(CH_SFX, VDP_AUDIO_WAVEFORM_SINEWAVE);
    vdp_audio_volume_envelope_ADSR(CH_SFX, 4, 50, 40, 60);
    vdp_audio_play_note(CH_SFX, 34, A3, 70);
}

/* Clear: rising chime, one note per row cleared. */
void audio_sfx_line(int rows) {
    static const uint16_t seq[4] = { C5, E5, G4 * 2, C5 * 2 };
    int n = rows < 1 ? 1 : rows;
    if (n > 4) n = 4;

    vdp_audio_set_waveform(CH_SFX, VDP_AUDIO_WAVEFORM_TRIANGLE);
    vdp_audio_volume_envelope_ADSR(CH_SFX, 8, 90, 70, 120);

    for (int i = 0; i < n; i++) {
        uint16_t f = seq[i] > 2000 ? 2000 : seq[i];
        vdp_audio_play_note(CH_SFX, 40 - i * 2, f, 90);
        delay(70);
    }
}
