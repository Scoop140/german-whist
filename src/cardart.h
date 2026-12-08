/* cardart.h - original procedural and pixel-art playing cards */
#ifndef GW_CARDART_H
#define GW_CARDART_H

#include <stdint.h>
#include "cards.h"

#define CARD_W 60
#define CARD_H 84
#define MINI_W 26
#define MINI_H 34

void art_suit(int suit, int size, int x, int y, uint32_t color, int flip);
void art_card_face(int x, int y, Card c);
void art_card_back(int x, int y, int style);
void art_card_highlight(int x, int y, uint32_t color);
void art_card_mini(int x, int y, Card c);
void art_card_mini_back(int x, int y, int style);
void art_card_empty(int x, int y, uint32_t color); /* dotted placeholder */
uint32_t art_suit_color(int suit);

#endif
