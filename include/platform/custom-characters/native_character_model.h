#ifndef CTR_NATIVE_CHARACTER_MODEL_H
#define CTR_NATIVE_CHARACTER_MODEL_H

#include <stdbool.h>
#include <stddef.h>

struct NativeExternalFile;

/* Read and validate a model into caller-owned, sector-rounded storage. */
int NativeCharacterModel_Read(struct NativeExternalFile *file, void *destination, size_t capacity);

/* Check that drawing and animating the model stays inside its file and the draw's
   scratch buffers: the relocation table, every pointer the renderer follows, command
   lists, color and texture indices, frames and vertex streams. It does not judge
   whether the model looks right or suits the retail base. */
int NativeCharacterModel_Validate(const void *data, size_t size);

/* Racer models carry no model ID; podium poses keep their dance model's. An
   unreadable file counts as a racer model and fails when it is loaded. */
bool NativeCharacterModel_IsPodiumPose(const char *path);

enum { NATIVE_CHARACTER_MODEL_NAME_BYTES = 16 };

/* The model's name, NUL-terminated in name; false when the file cannot be read. */
bool NativeCharacterModel_ReadName(const char *path, char name[NATIVE_CHARACTER_MODEL_NAME_BYTES + 1]);

/* Animations of the model's first detail; 0 when it has none or cannot be read. */
int NativeCharacterModel_AnimationCount(const char *path);

#endif
