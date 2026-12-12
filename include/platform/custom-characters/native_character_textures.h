#ifndef CTR_NATIVE_CHARACTER_TEXTURES_H
#define CTR_NATIVE_CHARACTER_TEXTURES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <platform/graphics/native_vram_extension.h>

/* Textures a custom character brings, packed at import into 4-bit pages of its own and
   stored as textures.ctx beside the package's models/. Its model layouts are local ones;
   binding a model gives the package its place in the VRAM extension and rewrites them. */

/* Package-relative name of the bundle. */
#define NATIVE_CHARACTER_TEXTURES_FILE "textures.ctx"

bool NativeCharacterTextures_Write(const char *path, const struct NativeVramExtensionImages *bundle);

enum NativeCharacterTexturesBind
{
	NATIVE_CHARACTER_TEXTURES_FAILED, /* damaged bundle or VRAM full: the model must not be used */
	NATIVE_CHARACTER_TEXTURES_NONE,   /* the model names no local textures */
	NATIVE_CHARACTER_TEXTURES_BOUND,  /* its layouts were rewritten; pair with a Release */
};

/* Gives a model file that names local textures its VRAM, once per package while any
   model of it is bound, and rewrites its layouts. */
enum NativeCharacterTexturesBind NativeCharacterTextures_Bind(const char *modelPath, void *model, size_t size,
                                                              NativeVramExtensionUpload upload);
/* Gives back one BOUND result for the package of modelPath; the last one frees its VRAM. */
void NativeCharacterTextures_Release(const char *modelPath);
/* Frees every package. */
void NativeCharacterTextures_Reset(void);

#endif
