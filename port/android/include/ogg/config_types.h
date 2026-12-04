/*
 * libogg's configure-generated config_types.h, for Android.
 *
 * The checked-in libogg tree (thirdparty/libogg-1.3.6) carries only the
 * sources, not the header autotools writes. bionic's <stdint.h> has every
 * type libogg's os_types.h asks for.
 */
#ifndef __CONFIG_TYPES_H__
#define __CONFIG_TYPES_H__

#include <stdint.h>

typedef int16_t ogg_int16_t;
typedef uint16_t ogg_uint16_t;
typedef int32_t ogg_int32_t;
typedef uint32_t ogg_uint32_t;
typedef int64_t ogg_int64_t;
typedef uint64_t ogg_uint64_t;

#endif
