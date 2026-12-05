#ifndef AUDIO_H
#define AUDIO_H

/* Single effect channel: only blocks landing and rows clearing make sound. */
#define CH_SFX 0

void audio_init(void);

void audio_sfx_lock(void);
void audio_sfx_line(int rows);

#endif
