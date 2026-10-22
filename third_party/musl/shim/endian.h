/* OpenAsetto shim: musl's internal headers want <endian.h>; every target
   we build for is little-endian. */
#pragma once
#define __LITTLE_ENDIAN 1234
#define __BIG_ENDIAN 4321
#define __BYTE_ORDER __LITTLE_ENDIAN
