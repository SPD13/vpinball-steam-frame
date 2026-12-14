#ifndef PADLCDFRAME_H
#define PADLCDFRAME_H

#include <stddef.h>
#include <stdint.h>

/* One frame packet, little-endian. Pixels are top-down sRGB.
 * Matches spike2-vpx/tools/spike2_emu/padlcdframe.h. */
#define PADLCD_FRAME_WIDTH 640
#define PADLCD_FRAME_HEIGHT 360
#define PADLCD_FRAME_BYTES (PADLCD_FRAME_WIDTH * PADLCD_FRAME_HEIGHT * 3)
#define PADLCD_FRAME_MAGIC UINT64_C(0x31424752444150) /* PADRGB1 */

struct padlcd_frame {
    uint64_t magic;
    uint64_t sequence;
    unsigned char rgb[PADLCD_FRAME_BYTES];
};

#define PADLCD_FRAME_HEADER_BYTES offsetof(struct padlcd_frame, rgb)
#define PADLCD_FRAME_PACKET_BYTES (PADLCD_FRAME_HEADER_BYTES + PADLCD_FRAME_BYTES)

#endif
