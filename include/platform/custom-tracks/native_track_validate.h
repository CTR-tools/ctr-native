#ifndef CTR_NATIVE_TRACK_VALIDATE_H
#define CTR_NATIVE_TRACK_VALIDATE_H

#include <stddef.h>

/* LEV payload through Level.visMem; the following footer is not consumed. */
enum { NATIVE_TRACK_LEV_HEADER_MIN_BYTES = 0x194 };

/* Bounds checks for the structures consumed by LOAD_DramFileCallback and
   LOAD_VramFileCallback. These do not certify gameplay compatibility. */
int NativeTrackValidate_Lev(const void *data, size_t size);
/* The validated payload that LEV offsets are relative to, or NULL. */
const unsigned char *NativeTrackValidate_LevPayload(const void *data, size_t size, size_t *payloadSize);
/* Whether count items of stride bytes at an offset fit in size. */
int NativeTrackValidate_Range(size_t size, size_t at, size_t count, size_t stride);
int NativeTrackValidate_Vrm(const void *data, size_t size);
/* Validates like Vrm, calling visit for each image rectangle (words at pixels) as it is
   checked; an invalid file may have been visited in part. */
typedef void (*NativeTrackVramImageVisitor)(void *context, int x, int y, int width, int height, const unsigned char *pixels);
int NativeTrackValidate_VrmImages(const void *data, size_t size, NativeTrackVramImageVisitor visit, void *context);

#endif
