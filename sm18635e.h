// SPDX-License-Identifier: EUPL-1.2
/*
 * SM18635E 5-channel RZ-code driver: frame encoder (no hardware dependencies).
 *
 * Frame layout, as read from the stock H601F firmware and the SM18635E datasheet:
 *
 *   start      : 4 x 0xFF + 1 x 0x00         (adaptive element: high 8T, then low)
 *   per chip   : 0x96, R, G, B, W, Y, 0x00   (8 + 5x16 + 8 = 96 data bits)
 *   register   : 0xE1, 5 x 6-bit current gain, 10 control bits (48 bits, once per frame)
 *
 * Every data bit is sent as 4 SPI bits: 0 -> 1000, 1 -> 1110. At ~3.03 MHz SPI that
 * gives T ~= 1.32 us (the chip accepts 1.25..2.5 us). All fields are sent MSB first.
 * The first chip in the array is the one wired to the controller's data pin.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SM18635E_BYTES_PER_CHIP 48   /* 96 data bits * 4 SPI bits / 8 */
#define SM18635E_OVERHEAD_BYTES 29   /* 5 start bytes + 24 register bytes */

typedef struct { uint16_t r, g, b, w, y; } sm18635e_px_t;   /* 16-bit grayscale */
typedef struct { uint8_t  r, g, b, w, y; } sm18635e_gain_t; /* 6-bit current gain, 0..63 */

static inline size_t sm18635e_frame_bytes(size_t chips)
{
    return SM18635E_OVERHEAD_BYTES + chips * SM18635E_BYTES_PER_CHIP;
}

/* Encode one full frame. Returns bytes written, or 0 if `cap` is too small.
 * `reg_ctrl` is the 2-bit field the stock firmware passes as 0. */
size_t sm18635e_encode(uint8_t *out, size_t cap,
                       const sm18635e_px_t *px, size_t chips,
                       const sm18635e_gain_t *gain, uint8_t reg_ctrl);

#ifdef __cplusplus
}
#endif
