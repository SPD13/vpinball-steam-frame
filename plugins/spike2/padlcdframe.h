#ifndef PADLCDFRAME_H
#define PADLCDFRAME_H

#include <stddef.h>
#include <stdint.h>

/* One frame packet, little-endian. Pixels are top-down sRGB.
 * Wire-compatible with spike2-vpx/tools/spike2_emu/padlcdframe.h. */
#ifndef PADLCD_FRAME_WIDTH
#define PADLCD_FRAME_WIDTH 640
#endif
#ifndef PADLCD_FRAME_HEIGHT
#define PADLCD_FRAME_HEIGHT 360
#endif
#define PADLCD_FRAME_BYTES (PADLCD_FRAME_WIDTH * PADLCD_FRAME_HEIGHT * 3)
#define PADLCD_FRAME_MAGIC UINT64_C(0x31424752444150) /* PADRGB1 */
#define PADLCD_FRAME_HEADER_BYTES 16u

struct padlcd_frame_header {
    uint64_t magic;
    uint64_t sequence;
};

struct padlcd_frame {
    uint64_t magic;
    uint64_t sequence;
    unsigned char rgb[PADLCD_FRAME_BYTES];
};

#define PADLCD_FRAME_PACKET_BYTES (PADLCD_FRAME_HEADER_BYTES + PADLCD_FRAME_BYTES)

/* Map a PADRGB1 packet byte size to one of the supported 16:9 / Stern native sizes.
 * Returns 1 and writes *width / *height on match, 0 otherwise. */
static inline int padlcd_match_packet_size(size_t packet_bytes, unsigned int *width, unsigned int *height)
{
    static const unsigned int sizes[][2] = {
        { 640u, 360u },
        { 1280u, 720u },
        { 1360u, 768u },
    };
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        const size_t expected = (size_t)PADLCD_FRAME_HEADER_BYTES + (size_t)sizes[i][0] * (size_t)sizes[i][1] * 3u;
        if (packet_bytes == expected) {
            if (width)
                *width = sizes[i][0];
            if (height)
                *height = sizes[i][1];
            return 1;
        }
    }
    return 0;
}

#endif
