# JPEG codec sources

This directory contains unmodified upstream source files:

| Directory | Project | Revision | License |
|---|---|---|---|
| `JPEGENC` | [bitbank2/JPEGENC](https://github.com/bitbank2/JPEGENC) | `f51421bdaba8e098dc82130a17adaae6d61c3377` | Apache-2.0 |
| `JPEGDEC` | [bitbank2/JPEGDEC](https://github.com/bitbank2/JPEGDEC) | `ff585f2fd2bdc2c5776a368aaae818071e1b60a5` | Apache-2.0 |

The original license is included in each directory. The decoder's ESP32-S3 and ESP32-P4 SIMD sources are included for the corresponding upstream conditional optimizations. Display helpers, examples and non-ESP32 platform-specific sources are omitted.

Include the codec headers as `lib/jpeg/JPEGENC/JPEGENC.h` and `lib/jpeg/JPEGDEC/JPEGDEC.h`. These are upstream APIs, not yet integrated with the camera server or the example firmware.
