/* sound.c - tiny tone sequencer on an SDL audio callback */
#include "sound.h"
#include <SDL.h>
#include <string.h>

#define RATE 22050
#define MAXQ 64

typedef struct { float freq; int samples; int noise; } Note;

static SDL_AudioDeviceID g_dev = 0;
static Note g_q[MAXQ];
static int g_qn = 0, g_qi = 0, g_pos = 0;
static double g_phase = 0;
static uint32_t g_noise = 0x12345u;
static SoundSettings g_set = { 1, 6, 1, 1, 1, 1 };

static void callback(void *ud, Uint8 *stream, int len)
{
    Sint16 *out = (Sint16 *)stream;
    int n = len / 2, i;
    float amp = (float)g_set.volume / 10.0f * 5200.0f;
    (void)ud;
    for (i = 0; i < n; i++) {
        float v = 0;
        while (g_qi < g_qn && g_pos >= g_q[g_qi].samples) { g_qi++; g_pos = 0; }
        if (g_qi < g_qn) {
            Note *nt = &g_q[g_qi];
            if (nt->noise) {
                g_noise ^= g_noise << 13; g_noise ^= g_noise >> 17; g_noise ^= g_noise << 5;
                v = ((g_noise & 0xFFFF) / 32768.0f - 1.0f) * (1.0f - (float)g_pos / (float)nt->samples) * 0.6f;
            } else if (nt->freq > 0) {
                g_phase += nt->freq / RATE;
                if (g_phase >= 1.0) g_phase -= 1.0;
                if (g_set.square) v = g_phase < 0.5 ? 0.55f : -0.55f;
                else v = (float)(g_phase < 0.5 ? (g_phase * 4 - 1) : (3 - g_phase * 4)) * 0.8f;
                /* tiny fade at note ends to avoid clicks */
                if (g_pos < 40) v *= g_pos / 40.0f;
                if (nt->samples - g_pos < 40) v *= (nt->samples - g_pos) / 40.0f;
            }
            g_pos++;
        } else {
            g_qn = g_qi = g_pos = 0;
        }
        out[i] = (Sint16)(v * amp);
    }
}

int sound_init(void)
{
    SDL_AudioSpec want, have;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return 0;
    memset(&want, 0, sizeof want);
    want.freq = RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = callback;
    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_dev) return 0;
    SDL_PauseAudioDevice(g_dev, 0);
    return 1;
}

void sound_shutdown(void)
{
    if (g_dev) SDL_CloseAudioDevice(g_dev);
    g_dev = 0;
}

int sound_available(void) { return g_dev != 0; }
void sound_settings(const SoundSettings *s) { g_set = *s; }

static void push(Note *seq, int n)
{
    int i;
    if (!g_dev) return;
    SDL_LockAudioDevice(g_dev);
    g_qn = g_qi = g_pos = 0;   /* new effect replaces the old one */
    for (i = 0; i < n && i < MAXQ; i++) g_q[g_qn++] = seq[i];
    SDL_UnlockAudioDevice(g_dev);
}

#define MS(x) ((x) * RATE / 1000)

void sound_play(SoundId id)
{
    Note s[16];
    int n = 0;
    if (!g_set.enabled || !g_dev) return;
    switch (id) {
    case SND_MENU:
        if (!g_set.menu_sounds) return;
        s[n++] = (Note){ 880, MS(25), 0 };
        break;
    case SND_SELECT:
        s[n++] = (Note){ 1320, MS(18), 0 };
        break;
    case SND_DEAL: case SND_PLAY: case SND_FLIP:
        if (!g_set.card_sounds) return;
        s[n++] = (Note){ 0, MS(id == SND_DEAL ? 14 : 24), 1 };
        break;
    case SND_ILLEGAL:
        s[n++] = (Note){ 220, MS(110), 0 };
        s[n++] = (Note){ 0, MS(20), 0 };
        s[n++] = (Note){ 165, MS(160), 0 };
        break;
    case SND_TRICK_WIN:
        s[n++] = (Note){ 784, MS(50), 0 };
        s[n++] = (Note){ 1047, MS(70), 0 };
        break;
    case SND_TRICK_LOSE:
        s[n++] = (Note){ 392, MS(50), 0 };
        s[n++] = (Note){ 330, MS(70), 0 };
        break;
    case SND_PHASE:
        s[n++] = (Note){ 523, MS(80), 0 };
        s[n++] = (Note){ 659, MS(80), 0 };
        s[n++] = (Note){ 784, MS(120), 0 };
        break;
    case SND_HAND_WIN:
        if (!g_set.fanfares) return;
        s[n++] = (Note){ 523, MS(100), 0 }; s[n++] = (Note){ 659, MS(100), 0 };
        s[n++] = (Note){ 784, MS(100), 0 }; s[n++] = (Note){ 1047, MS(260), 0 };
        break;
    case SND_HAND_LOSE:
        if (!g_set.fanfares) return;
        s[n++] = (Note){ 392, MS(140), 0 }; s[n++] = (Note){ 349, MS(140), 0 };
        s[n++] = (Note){ 330, MS(140), 0 }; s[n++] = (Note){ 262, MS(320), 0 };
        break;
    case SND_MATCH_WIN:
        if (!g_set.fanfares) return;
        s[n++] = (Note){ 523, MS(110), 0 }; s[n++] = (Note){ 523, MS(110), 0 };
        s[n++] = (Note){ 523, MS(110), 0 }; s[n++] = (Note){ 659, MS(330), 0 };
        s[n++] = (Note){ 587, MS(110), 0 }; s[n++] = (Note){ 659, MS(110), 0 };
        s[n++] = (Note){ 784, MS(110), 0 }; s[n++] = (Note){ 1047, MS(500), 0 };
        break;
    case SND_MATCH_LOSE:
        if (!g_set.fanfares) return;
        s[n++] = (Note){ 330, MS(200), 0 }; s[n++] = (Note){ 311, MS(200), 0 };
        s[n++] = (Note){ 294, MS(200), 0 }; s[n++] = (Note){ 277, MS(500), 0 };
        break;
    default:
        return;
    }
    push(s, n);
}
