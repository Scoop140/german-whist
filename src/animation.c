/* animation.c - card movement and turning animations */
#include "animation.h"
#include "cardart.h"
#include "graphics.h"
#include <string.h>

void anim_clear(AnimQueue *q) { memset(q, 0, sizeof(*q)); }

uint32_t anim_scale(int speed, uint32_t normal_ms)
{
    switch (speed) {
    case 0: return 0;
    case 1: return normal_ms / 2;
    case 3: return normal_ms * 2;
    default: return normal_ms;
    }
}

static Anim *add(AnimQueue *q)
{
    if (q->n >= MAX_ANIMS) return NULL;
    memset(&q->a[q->n], 0, sizeof(Anim));
    q->a[q->n].sound = -1;
    return &q->a[q->n++];
}

void anim_move(AnimQueue *q, Card c, int face_up, int x0, int y0, int x1, int y1, uint32_t delay, uint32_t dur, int sound)
{
    Anim *a = add(q);
    if (!a) return;
    a->kind = ANIM_MOVE; a->card = c; a->face_up = face_up;
    a->x0 = x0; a->y0 = y0; a->x1 = x1; a->y1 = y1;
    a->start = delay; a->dur = dur; a->sound = sound;
}

void anim_flip(AnimQueue *q, Card c, int x, int y, uint32_t delay, uint32_t dur, int sound)
{
    Anim *a = add(q);
    if (!a) return;
    a->kind = ANIM_FLIP; a->card = c; a->face_up = 1;
    a->x0 = a->x1 = x; a->y0 = a->y1 = y;
    a->start = delay; a->dur = dur; a->sound = sound;
}

void anim_wait(AnimQueue *q, uint32_t delay, uint32_t dur)
{
    Anim *a = add(q);
    if (!a) return;
    a->kind = ANIM_WAIT; a->card = NO_CARD; a->start = delay; a->dur = dur;
}

void anim_start(AnimQueue *q, uint32_t now) { q->t0 = now; q->running = q->n > 0; }

uint32_t anim_end_time(const AnimQueue *q)
{
    uint32_t e = 0;
    int i;
    for (i = 0; i < q->n; i++) if (q->a[i].start + q->a[i].dur > e) e = q->a[i].start + q->a[i].dur;
    return e;
}

int anim_busy(const AnimQueue *q, uint32_t now)
{
    if (!q->running) return 0;
    return now - q->t0 < anim_end_time(q);
}

void anim_finish(AnimQueue *q) { q->running = 0; q->n = 0; }

int anim_hides(const AnimQueue *q, Card c, uint32_t now)
{
    int i;
    if (!q->running || c == NO_CARD) return 0;
    for (i = 0; i < q->n; i++) {
        const Anim *a = &q->a[i];
        if (a->card == c && now - q->t0 < a->start + a->dur) return 1;
    }
    return 0;
}

int anim_draw(AnimQueue *q, uint32_t now, int back_style, void (*play_sound)(int))
{
    int i, drawn = 0;
    uint32_t t;
    if (!q->running) return 0;
    t = now - q->t0;
    for (i = 0; i < q->n; i++) {
        Anim *a = &q->a[i];
        if (t < a->start) {
            /* cards waiting to move are shown at their start position */
            if (a->kind == ANIM_MOVE && a->card != NO_CARD) {
                if (a->face_up) art_card_face(a->x0, a->y0, a->card); else art_card_back(a->x0, a->y0, back_style);
                drawn++;
            }
            continue;
        }
        if (!a->started) {
            a->started = 1;
            if (a->sound >= 0 && play_sound) play_sound(a->sound);
        }
        if (t >= a->start + a->dur) continue;
        {
            uint32_t e = t - a->start;
            int x = a->x0 + (int)((long)(a->x1 - a->x0) * (long)e / (long)(a->dur ? a->dur : 1));
            int y = a->y0 + (int)((long)(a->y1 - a->y0) * (long)e / (long)(a->dur ? a->dur : 1));
            if (a->kind == ANIM_MOVE) {
                if (a->face_up) art_card_face(x, y, a->card); else art_card_back(x, y, back_style);
                drawn++;
            } else if (a->kind == ANIM_FLIP) {
                /* narrow the card to its edge, then widen showing the face */
                int half = (int)a->dur / 2, w;
                if ((int)e < half) {
                    w = CARD_W - (CARD_W * (int)e) / (half ? half : 1);
                    gfx_set_clip(x + (CARD_W - w) / 2, y, w, CARD_H);
                    art_card_back(x, y, back_style);
                } else {
                    w = (CARD_W * ((int)e - half)) / (half ? half : 1);
                    gfx_set_clip(x + (CARD_W - w) / 2, y, w, CARD_H);
                    art_card_face(x, y, a->card);
                }
                gfx_reset_clip();
                drawn++;
            }
        }
    }
    if (t >= anim_end_time(q)) q->running = 0;
    return drawn;
}
