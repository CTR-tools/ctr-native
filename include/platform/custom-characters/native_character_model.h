#ifndef CTR_NATIVE_CHARACTER_MODEL_H
#define CTR_NATIVE_CHARACTER_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct NativeExternalFile;

/* Read and validate a model into caller-owned, sector-rounded storage. */
int NativeCharacterModel_Read(struct NativeExternalFile *file, void *destination, size_t capacity);

/* Check that drawing and animating the model stays inside its file and the draw's
   scratch buffers: the relocation table, every pointer the renderer follows, command
   lists, color and texture indices, frames and vertex streams. It does not judge
   whether the model looks right or suits the retail base. */
int NativeCharacterModel_Validate(const void *data, size_t size);

enum { NATIVE_CHARACTER_MODEL_NAME_BYTES = 17 };

/* Whether a model file starts like a racer: a name, then the no-ID marker. The
   optional outputs receive its name and its first draw header's name, such as
   "crash" and "crash_hi". This only reads the header; it does not validate the model. */
bool NativeCharacterModel_RacerNames(const void *data, size_t size, char name[NATIVE_CHARACTER_MODEL_NAME_BYTES],
                                     char header[NATIVE_CHARACTER_MODEL_NAME_BYTES]);
/* Gives a racer-style model the ID podium poses carry, so it is read as a pose; the
   loader replaces it with the rank's dance model ID. False when the file is too short. */
bool NativeCharacterModel_MarkPodiumPose(void *data, size_t size);

/* Offsets, from the start of the file, of the distinct texture layouts a validated
   model's draw commands index, in table order. Returns how many were stored, or 0
   when they do not fit in capacity. */
size_t NativeCharacterModel_TextureLayouts(const void *data, size_t size, uint32_t *offsets, size_t capacity);

/* Racer models carry no model ID; podium poses keep their dance model's. An
   unreadable file counts as a racer model and fails when it is loaded. */
bool NativeCharacterModel_IsPodiumPose(const char *path);

/* Animations of the model's first detail; 0 when it has none or cannot be read. */
int NativeCharacterModel_AnimationCount(const char *path);

#endif
