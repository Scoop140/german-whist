/* savegame.h - versioned, checksummed save files
 *
 * File layout (all integers little-endian):
 *   0   8 bytes  magic "GWHIST\x1A\0"
 *   8   2 bytes  format version (currently 1)
 *   10  4 bytes  payload length N
 *   14  N bytes  payload (see savegame.c, write_session)
 *   14+N 4 bytes CRC-32 (IEEE) of the payload
 */
#ifndef GW_SAVEGAME_H
#define GW_SAVEGAME_H

#include "game.h"
#include <stdint.h>

#define SAVE_SLOTS     5
#define SAVE_AUTOSLOT  0      /* slot 0 = automatic, 1..5 manual */
#define SAVE_VERSION   1

typedef struct {
    int     valid;
    int64_t timestamp;
    char    summary[64];
} SaveInfo;

void     save_slot_path(int slot, char *buf, int n);
int      save_session(const Session *s, const char *path);      /* 1 ok */
int      load_session(Session *s, const char *path);            /* 1 ok, 0 missing, -1 corrupt, -2 incompatible */
int      save_peek(const char *path, SaveInfo *info);           /* same codes */
uint32_t crc32_buf(const void *data, int len);

/* Encode/decode to memory (used by tests) */
int      encode_session(const Session *s, uint8_t *buf, int cap);
int      decode_session(Session *s, const uint8_t *buf, int len);

#endif
