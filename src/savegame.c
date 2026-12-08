/* savegame.c - save file reading and writing */
#include "savegame.h"
#include "config.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static const uint8_t MAGIC[8] = { 'G', 'W', 'H', 'I', 'S', 'T', 0x1A, 0 };

uint32_t crc32_buf(const void *data, int len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t c = 0xFFFFFFFFu;
    int i, k;
    for (i = 0; i < len; i++) {
        c ^= p[i];
        for (k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

void save_slot_path(int slot, char *buf, int n)
{
    char name[32];
    if (slot == SAVE_AUTOSLOT) snprintf(name, sizeof name, "AUTOSAVE.GWS");
    else snprintf(name, sizeof name, "SAVE%d.GWS", slot);
    data_path(buf, n, name);
}

/* ---- byte stream helpers ---- */
typedef struct { uint8_t *b; int n, cap, err; const uint8_t *r; } Stream;

static void w8(Stream *s, uint32_t v) { if (s->n < s->cap) s->b[s->n++] = (uint8_t)v; else s->err = 1; }
static void w16(Stream *s, uint32_t v) { w8(s, v); w8(s, v >> 8); }
static void w32(Stream *s, uint32_t v) { w16(s, v); w16(s, v >> 16); }
static void w64(Stream *s, uint64_t v) { w32(s, (uint32_t)v); w32(s, (uint32_t)(v >> 32)); }
static void wbytes(Stream *s, const uint8_t *p, int n) { int i; for (i = 0; i < n; i++) w8(s, p[i]); }

static uint32_t r8(Stream *s) { if (s->n < s->cap) return s->r[s->n++]; s->err = 1; return 0; }
static uint32_t r16(Stream *s) { uint32_t a = r8(s); return a | (r8(s) << 8); }
static uint32_t r32(Stream *s) { uint32_t a = r16(s); return a | (r16(s) << 16); }
static uint64_t r64(Stream *s) { uint64_t a = r32(s); return a | ((uint64_t)r32(s) << 32); }
static void rbytes(Stream *s, uint8_t *p, int n)
{
    if (n > 0 && s->n + n <= s->cap) { memcpy(p, s->r + s->n, (size_t)n); s->n += n; }
    else { if (n > 0) memset(p, 0, (size_t)n); s->err = 1; }
}

static void make_summary(const Session *s, char *buf, int n)
{
    const HandState *h = &s->hand;
    if (s->hand_active)
        snprintf(buf, (size_t)n, "TRICK %d/26  %s  YOU %d CPU %d", h->tricks_done + 1,
                 variant_short(s->variant), s->match.points[0], s->match.points[1]);
    else
        snprintf(buf, (size_t)n, "BETWEEN HANDS  YOU %d CPU %d", s->match.points[0], s->match.points[1]);
}

static void write_payload(Stream *st, const Session *s)
{
    const HandState *h = &s->hand;
    char summary[64];
    int i;
    memset(summary, 0, sizeof summary);
    make_summary(s, summary, sizeof summary);
    w64(st, (uint64_t)time(NULL));
    wbytes(st, (const uint8_t *)summary, 64);
    /* session settings */
    w8(st, s->variant); w8(st, s->scoring); w8(st, s->difficulty); w8(st, s->match_format);
    w32(st, (uint32_t)s->custom_target);
    w8(st, s->hand_active); w8(st, s->hand_scored); w8(st, s->next_dealer);
    w8(st, s->cut_human); w8(st, s->cut_cpu);
    w64(st, s->deal_rng.state); w64(st, s->deal_rng.inc);
    w64(st, s->ai_rng.state); w64(st, s->ai_rng.inc);
    w32(st, s->hints_this_hand); w32(st, s->counting_this_hand); w32(st, s->play_ms_this_hand); w8(st, s->match_assisted);
    wbytes(st, (const uint8_t *)s->player_name, NAME_LEN);
    wbytes(st, (const uint8_t *)s->cpu_name, NAME_LEN);
    /* match */
    w8(st, s->match.format); w32(st, (uint32_t)s->match.target);
    for (i = 0; i < 2; i++) { w32(st, (uint32_t)s->match.points[i]); w32(st, (uint32_t)s->match.hands_won[i]); }
    w32(st, (uint32_t)s->match.hands_drawn); w32(st, (uint32_t)s->match.hands_played);
    w8(st, (uint32_t)s->match.finished); w8(st, (uint32_t)(s->match.winner + 1));
    /* last result */
    for (i = 0; i < 2; i++) { w8(st, (uint32_t)s->last_result.counted[i]); w16(st, (uint32_t)s->last_result.points[i]); }
    w8(st, (uint32_t)(s->last_result.winner + 1));
    /* hand */
    w8(st, h->variant); w8(st, h->dealer); w8(st, h->trump); w8(st, h->high_game);
    w8(st, h->trump_card); w8(st, h->cut_point);
    for (i = 0; i < 2; i++) { w8(st, h->hand_n[i]); wbytes(st, h->hand[i], HAND_SIZE); }
    wbytes(st, h->stock, STOCK_SIZE); w8(st, h->stock_pos);
    w8(st, h->phase); w8(st, h->leader); w8(st, h->turn);
    w8(st, h->trick[0]); w8(st, h->trick[1]); w8(st, h->tricks_done);
    for (i = 0; i < 2; i++) { w8(st, h->prelim_won[i]); w8(st, h->final_won[i]); }
    for (i = 0; i < TOTAL_TRICKS; i++) {
        w8(st, h->hist_card[i][0]); w8(st, h->hist_card[i][1]);
        w8(st, h->hist_leader[i]); w8(st, h->hist_winner[i]);
    }
    wbytes(st, h->exposed, HAND_SIZE);
    wbytes(st, h->concealed, HAND_SIZE);
}

static void read_payload(Stream *st, Session *s, SaveInfo *info)
{
    HandState *h = &s->hand;
    int i;
    char summary[64];
    int64_t ts = (int64_t)r64(st);
    rbytes(st, (uint8_t *)summary, 64);
    summary[63] = 0;
    if (info) { info->timestamp = ts; memcpy(info->summary, summary, 64); }
    s->variant = (uint8_t)r8(st); s->scoring = (uint8_t)r8(st); s->difficulty = (uint8_t)r8(st); s->match_format = (uint8_t)r8(st);
    s->custom_target = (int)r32(st);
    s->hand_active = (uint8_t)r8(st); s->hand_scored = (uint8_t)r8(st); s->next_dealer = (uint8_t)r8(st);
    s->cut_human = (Card)r8(st); s->cut_cpu = (Card)r8(st);
    s->deal_rng.state = r64(st); s->deal_rng.inc = r64(st);
    s->ai_rng.state = r64(st); s->ai_rng.inc = r64(st);
    s->hints_this_hand = r32(st); s->counting_this_hand = r32(st); s->play_ms_this_hand = r32(st); s->match_assisted = (uint8_t)r8(st);
    {
        uint8_t nm[NAME_LEN];
        rbytes(st, nm, NAME_LEN); nm[NAME_LEN - 1] = 0; memcpy(s->player_name, nm, NAME_LEN);
        rbytes(st, nm, NAME_LEN); nm[NAME_LEN - 1] = 0; memcpy(s->cpu_name, nm, NAME_LEN);
    }
    s->match.format = (uint8_t)r8(st); s->match.target = (int)r32(st);
    for (i = 0; i < 2; i++) { s->match.points[i] = (int)r32(st); s->match.hands_won[i] = (int)r32(st); }
    s->match.hands_drawn = (int)r32(st); s->match.hands_played = (int)r32(st);
    s->match.finished = (int)r8(st); s->match.winner = (int)r8(st) - 1;
    for (i = 0; i < 2; i++) { s->last_result.counted[i] = (int)r8(st); s->last_result.points[i] = (int)r16(st); }
    s->last_result.winner = (int)r8(st) - 1;
    h->variant = (uint8_t)r8(st); h->dealer = (uint8_t)r8(st); h->trump = (uint8_t)r8(st); h->high_game = (uint8_t)r8(st);
    h->trump_card = (Card)r8(st); h->cut_point = (uint8_t)r8(st);
    for (i = 0; i < 2; i++) { h->hand_n[i] = (uint8_t)r8(st); rbytes(st, h->hand[i], HAND_SIZE); }
    rbytes(st, h->stock, STOCK_SIZE); h->stock_pos = (uint8_t)r8(st);
    h->phase = (uint8_t)r8(st); h->leader = (uint8_t)r8(st); h->turn = (uint8_t)r8(st);
    h->trick[0] = (Card)r8(st); h->trick[1] = (Card)r8(st); h->tricks_done = (uint8_t)r8(st);
    for (i = 0; i < 2; i++) { h->prelim_won[i] = (uint8_t)r8(st); h->final_won[i] = (uint8_t)r8(st); }
    for (i = 0; i < TOTAL_TRICKS; i++) {
        h->hist_card[i][0] = (Card)r8(st); h->hist_card[i][1] = (Card)r8(st);
        h->hist_leader[i] = (uint8_t)r8(st); h->hist_winner[i] = (uint8_t)r8(st);
    }
    rbytes(st, h->exposed, HAND_SIZE);
    rbytes(st, h->concealed, HAND_SIZE);
}

static int session_valid(const Session *s)
{
    const HandState *h = &s->hand;
    int i;
    if (s->variant >= VAR_COUNT || s->scoring >= SCORE_COUNT || s->difficulty > 3 || s->match_format >= MATCH_COUNT) return 0;
    if (!scoring_allowed(s->variant, s->scoring)) return 0;
    if (s->next_dealer > 1 || s->match.winner < -1 || s->match.winner > 1) return 0;
    if (s->deal_rng.inc % 2 == 0 || s->ai_rng.inc % 2 == 0) return 0;
    for (i = 0; i < 2; i++) if (s->match.points[i] < 0 || s->match.hands_won[i] < 0) return 0;
    if (!s->hand_active) return 1;
    if (h->variant != s->variant || h->dealer > 1 || h->trump > 3 || h->leader > 1 || h->turn > 1) return 0;
    if (h->phase < PHASE_PRELIM || h->phase > PHASE_DONE || h->tricks_done > TOTAL_TRICKS) return 0;
    if (h->stock_pos > STOCK_SIZE || (h->stock_pos & 1)) return 0;
    if (h->phase == PHASE_PRELIM && h->stock_pos != h->tricks_done * 2) return 0;
    if (h->phase != PHASE_PRELIM && h->tricks_done < HAND_SIZE) return 0;
    if (h->trump != CARD_SUIT(h->trump_card) || h->trump_card != h->stock[0]) return 0;
    if (!hand_check_integrity(h)) return 0;
    /* the turn must agree with the cards on the trick */
    if (h->trick[h->leader] == NO_CARD && h->trick[OTHER(h->leader)] != NO_CARD) return 0;
    if (h->phase != PHASE_DONE) {
        int expect = (h->trick[h->leader] == NO_CARD) ? h->leader : OTHER(h->leader);
        if (h->turn != expect) return 0;
    }
    return 1;
}

int encode_session(const Session *s, uint8_t *buf, int cap)
{
    Stream st;
    uint32_t crc;
    int plen;
    memset(&st, 0, sizeof st);
    st.b = buf; st.cap = cap;
    wbytes(&st, MAGIC, 8);
    w16(&st, SAVE_VERSION);
    w32(&st, 0); /* length placeholder */
    write_payload(&st, s);
    if (st.err) return 0;
    plen = st.n - 14;
    buf[10] = (uint8_t)plen; buf[11] = (uint8_t)(plen >> 8); buf[12] = (uint8_t)(plen >> 16); buf[13] = (uint8_t)(plen >> 24);
    crc = crc32_buf(buf + 14, plen);
    w32(&st, crc);
    return st.err ? 0 : st.n;
}

static int decode_internal(Session *s, const uint8_t *buf, int len, SaveInfo *info)
{
    Stream st;
    uint32_t ver, plen, crc;
    Session tmp;
    if (len < 18 || memcmp(buf, MAGIC, 8) != 0) return -1;
    memset(&st, 0, sizeof st);
    st.r = buf; st.cap = len; st.n = 8;
    ver = r16(&st);
    plen = r32(&st);
    if (ver != SAVE_VERSION) return -2;
    if (plen > (uint32_t)(len - 18)) return -1;
    crc = (uint32_t)buf[14 + plen] | ((uint32_t)buf[15 + plen] << 8) | ((uint32_t)buf[16 + plen] << 16) | ((uint32_t)buf[17 + plen] << 24);
    if (crc != crc32_buf(buf + 14, (int)plen)) return -1;
    memset(&tmp, 0, sizeof tmp);
    st.cap = 14 + (int)plen;
    read_payload(&st, &tmp, info);
    if (st.err || st.n != 14 + (int)plen) return -1;
    if (!session_valid(&tmp)) return -1;
    if (s) *s = tmp;
    return 1;
}

int decode_session(Session *s, const uint8_t *buf, int len) { return decode_internal(s, buf, len, NULL); }

int save_session(const Session *s, const char *path)
{
    uint8_t buf[2048];
    int n = encode_session(s, buf, sizeof buf);
    if (n <= 0) return 0;
    return safe_write_file(path, buf, n);
}

int load_session(Session *s, const char *path)
{
    uint8_t buf[4096];
    int n = read_whole_file(path, buf, sizeof buf);
    if (n < 0) return 0;
    return decode_internal(s, buf, n, NULL);
}

int save_peek(const char *path, SaveInfo *info)
{
    uint8_t buf[4096];
    int n, r;
    memset(info, 0, sizeof(*info));
    n = read_whole_file(path, buf, sizeof buf);
    if (n < 0) return 0;
    r = decode_internal(NULL, buf, n, info);
    info->valid = (r == 1);
    return r;
}
