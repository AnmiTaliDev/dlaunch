#include "inflate.h"

#include <SDL3/SDL.h>

#define MAX_BITS 15
#define MAX_OUTPUT ((size_t)1 << 31)

typedef struct {
    short count[MAX_BITS + 1];
    short symbol[288];
} Huffman;

typedef struct {
    const uint8_t *in;
    size_t in_len;
    size_t in_pos;
    uint32_t bitbuf;
    int bitcnt;
    uint8_t *out;
    size_t out_len;
    size_t out_cap;
    bool error;
} State;

static const short length_base[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                       35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const short length_extra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                                        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const short dist_base[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
                                     257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
static const short dist_extra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                                      7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

static int bits(State *s, int need)
{
    uint32_t val = s->bitbuf;
    while (s->bitcnt < need) {
        if (s->in_pos >= s->in_len) {
            s->error = true;
            return 0;
        }
        val |= (uint32_t)s->in[s->in_pos++] << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = val >> need;
    s->bitcnt -= need;
    return (int)(val & ((1u << need) - 1));
}

static bool reserve(State *s, size_t extra)
{
    if (s->out_len + extra <= s->out_cap)
        return true;
    size_t cap = s->out_cap ? s->out_cap : 65536;
    while (cap < s->out_len + extra) {
        if (cap >= MAX_OUTPUT)
            return false;
        cap *= 2;
    }
    uint8_t *grown = SDL_realloc(s->out, cap);
    if (!grown)
        return false;
    s->out = grown;
    s->out_cap = cap;
    return true;
}

static bool put(State *s, uint8_t byte)
{
    if (!reserve(s, 1))
        return false;
    s->out[s->out_len++] = byte;
    return true;
}

static int construct(Huffman *h, const short *length, int n)
{
    for (int len = 0; len <= MAX_BITS; len++)
        h->count[len] = 0;
    for (int sym = 0; sym < n; sym++)
        h->count[length[sym]]++;
    if (h->count[0] == n)
        return 0;
    int left = 1;
    for (int len = 1; len <= MAX_BITS; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0)
            return left;
    }
    short offs[MAX_BITS + 1];
    offs[1] = 0;
    for (int len = 1; len < MAX_BITS; len++)
        offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (int sym = 0; sym < n; sym++)
        if (length[sym] != 0)
            h->symbol[offs[length[sym]]++] = (short)sym;
    return left;
}

static int decode(State *s, const Huffman *h)
{
    int code = 0;
    int first = 0;
    int index = 0;
    for (int len = 1; len <= MAX_BITS; len++) {
        code |= bits(s, 1);
        if (s->error)
            return -1;
        int count = h->count[len];
        if (code - count < first)
            return h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static bool codes(State *s, const Huffman *lencode, const Huffman *distcode)
{
    for (;;) {
        int sym = decode(s, lencode);
        if (sym < 0)
            return false;
        if (sym < 256) {
            if (!put(s, (uint8_t)sym))
                return false;
            continue;
        }
        if (sym == 256)
            return true;
        sym -= 257;
        if (sym >= 29)
            return false;
        int len = length_base[sym] + bits(s, length_extra[sym]);
        int dsym = decode(s, distcode);
        if (dsym < 0 || dsym >= 30)
            return false;
        size_t dist = (size_t)dist_base[dsym] + (size_t)bits(s, dist_extra[dsym]);
        if (s->error || dist > s->out_len || !reserve(s, (size_t)len))
            return false;
        for (int i = 0; i < len; i++) {
            s->out[s->out_len] = s->out[s->out_len - dist];
            s->out_len++;
        }
    }
}

static bool stored(State *s)
{
    s->bitbuf = 0;
    s->bitcnt = 0;
    if (s->in_pos + 4 > s->in_len)
        return false;
    const uint8_t *p = s->in + s->in_pos;
    unsigned len = (unsigned)p[0] | ((unsigned)p[1] << 8);
    unsigned nlen = (unsigned)p[2] | ((unsigned)p[3] << 8);
    s->in_pos += 4;
    if (len != (~nlen & 0xFFFFu) || s->in_pos + len > s->in_len || !reserve(s, len))
        return false;
    SDL_memcpy(s->out + s->out_len, s->in + s->in_pos, len);
    s->out_len += len;
    s->in_pos += len;
    return true;
}

static bool fixed(State *s)
{
    static Huffman lencode;
    static Huffman distcode;
    static bool built;
    if (!built) {
        short lengths[288];
        for (int sym = 0; sym < 288; sym++)
            lengths[sym] = sym < 144 ? 8 : sym < 256 ? 9 : sym < 280 ? 7 : 8;
        construct(&lencode, lengths, 288);
        for (int sym = 0; sym < 30; sym++)
            lengths[sym] = 5;
        construct(&distcode, lengths, 30);
        built = true;
    }
    return codes(s, &lencode, &distcode);
}

static bool dynamic(State *s)
{
    static const short order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    short lengths[320];
    int nlen = bits(s, 5) + 257;
    int ndist = bits(s, 5) + 1;
    int ncode = bits(s, 4) + 4;
    if (s->error || nlen > 286 || ndist > 30)
        return false;
    int index = 0;
    for (; index < ncode; index++)
        lengths[order[index]] = (short)bits(s, 3);
    for (; index < 19; index++)
        lengths[order[index]] = 0;
    Huffman lencode;
    Huffman distcode;
    if (s->error || construct(&lencode, lengths, 19) != 0)
        return false;

    index = 0;
    while (index < nlen + ndist) {
        int sym = decode(s, &lencode);
        if (sym < 0)
            return false;
        if (sym < 16) {
            lengths[index++] = (short)sym;
            continue;
        }
        short len = 0;
        int repeat;
        if (sym == 16) {
            if (index == 0)
                return false;
            len = lengths[index - 1];
            repeat = 3 + bits(s, 2);
        } else if (sym == 17) {
            repeat = 3 + bits(s, 3);
        } else {
            repeat = 11 + bits(s, 7);
        }
        if (s->error || index + repeat > nlen + ndist)
            return false;
        while (repeat--)
            lengths[index++] = len;
    }
    if (lengths[256] == 0)
        return false;
    int err = construct(&lencode, lengths, nlen);
    if (err < 0 || (err > 0 && nlen - lencode.count[0] != 1))
        return false;
    err = construct(&distcode, lengths + nlen, ndist);
    if (err < 0 || (err > 0 && ndist - distcode.count[0] != 1))
        return false;
    return codes(s, &lencode, &distcode);
}

bool inflate_raw(const uint8_t *src, size_t src_len, size_t size_hint, uint8_t **out, size_t *out_len, size_t *consumed)
{
    State s = { 0 };
    s.in = src;
    s.in_len = src_len;
    if (size_hint > 0 && size_hint < MAX_OUTPUT && !reserve(&s, size_hint))
        return false;
    bool ok = true;
    int last = 0;
    do {
        last = bits(&s, 1);
        int type = bits(&s, 2);
        if (s.error) {
            ok = false;
            break;
        }
        if (type == 0)
            ok = stored(&s);
        else if (type == 1)
            ok = fixed(&s);
        else if (type == 2)
            ok = dynamic(&s);
        else
            ok = false;
    } while (ok && !last && !s.error);
    if (!ok || s.error) {
        SDL_free(s.out);
        return false;
    }
    *out = s.out ? s.out : SDL_malloc(1);
    *out_len = s.out_len;
    if (consumed)
        *consumed = s.in_pos;
    return *out != NULL;
}
