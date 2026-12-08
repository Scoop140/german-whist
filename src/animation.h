/* animation.h - simple nonblocking card animations */
#ifndef GW_ANIMATION_H
#define GW_ANIMATION_H

#include <stdint.h>
#include "cards.h"

#define MAX_ANIMS 64

enum { ANIM_MOVE = 0, ANIM_FLIP, ANIM_WAIT };

typedef struct {
    int      kind;
    Card     card;
    int      face_up;          /* face shown while moving (flip: final face) */
    int      x0, y0, x1, y1;
    uint32_t start, dur;       /* start is relative to the queue start time */
    int      sound;            /* sound id to play at start, -1 none */
    int      started;
} Anim;

typedef struct {
    Anim     a[MAX_ANIMS];
    int      n;
    uint32_t t0;
    int      running;
} AnimQueue;

void anim_clear(AnimQueue *q);
/* Add an animation starting after 'delay' ms from queue start */
void anim_move(AnimQueue *q, Card c, int face_up, int x0, int y0, int x1, int y1, uint32_t delay, uint32_t dur, int sound);
void anim_flip(AnimQueue *q, Card c, int x, int y, uint32_t delay, uint32_t dur, int sound);
void anim_wait(AnimQueue *q, uint32_t delay, uint32_t dur);
void anim_start(AnimQueue *q, uint32_t now);
int  anim_busy(const AnimQueue *q, uint32_t now);
uint32_t anim_end_time(const AnimQueue *q);
void anim_finish(AnimQueue *q);            /* skip to the end */
/* Draw active anims; back_style for face-down cards. Returns number drawn. */
int  anim_draw(AnimQueue *q, uint32_t now, int back_style, void (*play_sound)(int));
/* Is a card currently being animated (so its destination should not be drawn yet)? */
int  anim_hides(const AnimQueue *q, Card c, uint32_t now);
uint32_t anim_scale(int speed_setting, uint32_t normal_ms);

#endif
