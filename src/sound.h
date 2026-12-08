/* sound.h - synthesized PC-speaker style sound effects (all original) */
#ifndef GW_SOUND_H
#define GW_SOUND_H

typedef enum {
    SND_MENU = 0, SND_SELECT, SND_DEAL, SND_PLAY, SND_ILLEGAL,
    SND_TRICK_WIN, SND_TRICK_LOSE, SND_HAND_WIN, SND_HAND_LOSE,
    SND_MATCH_WIN, SND_MATCH_LOSE, SND_PHASE, SND_FLIP, SND_COUNT
} SoundId;

typedef struct {
    int enabled, volume, square, card_sounds, menu_sounds, fanfares;
} SoundSettings;

int  sound_init(void);       /* returns 0 if no audio device (game continues) */
void sound_shutdown(void);
void sound_settings(const SoundSettings *s);
void sound_play(SoundId id);
int  sound_available(void);

#endif
