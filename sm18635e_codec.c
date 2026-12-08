// SPDX-License-Identifier: EUPL-1.2
#include "sm18635e.h"

typedef struct { uint8_t *buf; size_t nib; } bw_t;

static void put_bit(bw_t *w, unsigned bit)
{
    uint8_t n = bit ? 0xE : 0x8;           /* 1110 / 1000 */
    size_t i = w->nib >> 1;
    if (w->nib & 1) w->buf[i] |= n;        /* low nibble  */
    else            w->buf[i]  = (uint8_t)(n << 4); /* high nibble first */
    w->nib++;
}

static void put_bits(bw_t *w, uint64_t v, unsigned n)
{
    while (n--) put_bit(w, (unsigned)((v >> n) & 1));
}

size_t sm18635e_encode(uint8_t *out, size_t cap,
                       const sm18635e_px_t *px, size_t chips,
                       const sm18635e_gain_t *gain, uint8_t reg_ctrl)
{
    size_t need = sm18635e_frame_bytes(chips);
    if (!out || !px || !gain || cap < need) return 0;

    out[0] = out[1] = out[2] = out[3] = 0xFF;   /* 8T high */
    out[4] = 0x00;                              /* low     */
    bw_t w = { out, 10 };                       /* 5 bytes = 10 nibbles */

    for (size_t c = 0; c < chips; c++) {
        put_bits(&w, 0x96, 8);
        put_bits(&w, px[c].r, 16);
        put_bits(&w, px[c].g, 16);
        put_bits(&w, px[c].b, 16);
        put_bits(&w, px[c].w, 16);
        put_bits(&w, px[c].y, 16);
        put_bits(&w, 0x00, 8);
    }

    uint64_t reg = ((uint64_t)0xE1 << 40)
                 | ((uint64_t)(gain->r & 63) << 34)
                 | ((uint64_t)(gain->g & 63) << 28)
                 | ((uint64_t)(gain->b & 63) << 22)
                 | ((uint64_t)(gain->w & 63) << 16)
                 | ((uint64_t)(gain->y & 63) << 10)
                 | (0x220u | (reg_ctrl & 3u));
    put_bits(&w, reg, 48);
    return need;
}
