/* Reading an Xbox 360 .xex's header (XEX2): its title ID. Header-only and
 * pure (bytes in, number out), so the console, the stand-in and the tests
 * (tests/test_formats.cpp) share one parser.
 *
 * Layout (big-endian): "XEX2", module flags, PE data offset, reserved,
 * security info offset, then the optional header count at 0x14 and that
 * many { key, value } pairs from 0x18. Key 0x00040006 is the execution
 * info, whose value is its offset: media ID, version, base version, then
 * the title ID. The module flags at 0x04 say what kind of module it is: a
 * title, or a DLL (Aurora's plugins, say) or a patch, which aren't started
 * on their own. A title with no execution info runs as title ID 0. */
#ifndef JR_XEX_HEADER_H
#define JR_XEX_HEADER_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define XEX_EXECUTION_INFO_KEY 0x00040006u
#define XEX_MODULE_DLL 0x00000008u
#define XEX_MODULE_PATCH 0x00000010u

static inline uint32_t xex_be32(const unsigned char *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* Where the execution info is in a header's first n bytes: its offset, or 0
 * if these bytes aren't a XEX2 header or don't have one. */
static inline uint32_t xex_execution_info_offset(const unsigned char *h, size_t n)
{
    uint32_t count, i;
    if (n < 0x18 || memcmp(h, "XEX2", 4) != 0) return 0;
    count = xex_be32(h + 0x14);
    for (i = 0; i < count && 0x18 + 8 * (size_t)i + 8 <= n; ++i)
        if (xex_be32(h + 0x18 + 8 * i) == XEX_EXECUTION_INFO_KEY) return xex_be32(h + 0x18 + 8 * i + 4);
    return 0;
}

/* Is this a XEX2 header of a module that can be started (not a DLL or a
 * patch)? */
static inline int xex_is_startable(const unsigned char *h, size_t n)
{
    if (n < 8 || memcmp(h, "XEX2", 4) != 0) return 0;
    return (xex_be32(h + 4) & (XEX_MODULE_DLL | XEX_MODULE_PATCH)) == 0;
}

/* The title ID in a header's first n bytes (0 if it isn't there). */
static inline uint32_t xex_title_id(const unsigned char *h, size_t n)
{
    uint32_t off = xex_execution_info_offset(h, n);
    if (!off || (size_t)off + 16 > n) return 0;
    return xex_be32(h + off + 12);
}

#endif
