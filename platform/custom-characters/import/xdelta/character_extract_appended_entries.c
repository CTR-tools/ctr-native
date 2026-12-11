#ifndef CTR_NATIVE_CHARACTER_EXTRACT_APPENDED_ENTRIES_C
#define CTR_NATIVE_CHARACTER_EXTRACT_APPENDED_ENTRIES_C
/* Appended BIGFILE entries the character attempts read from disk. Included by native_content_import.c. */

/* Writes the appended BIGFILE entries a character needs, named by index, for the character
   importer: those that start like a racer model, and the models of memory packs, to
   work/appended-models, and VRAM
   rectangle sets ("CTV1") to work/appended-textures. */
static enum ExpandedLngString CharacterAppended_ExtractEntries(const char *work, SDL_AtomicInt *cancel)
{
	static const unsigned char textureSetMagic[] = {'C', 'T', 'V', '1'};
	char original[PATCH_PATH_BYTES], patched[PATCH_PATH_BYTES], directory[PATCH_PATH_BYTES], textures[PATCH_PATH_BYTES];
	if (!ContentImport_Path(original, work, "original.big") || !ContentImport_Path(patched, work, "patched.big") ||
	    !ContentImport_Path(directory, work, "appended-models") || !ContentImport_Path(textures, work, "appended-textures"))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	unsigned int retail = PatchExtract_BigCount(original), total = PatchExtract_BigCount(patched);
	if (retail == 0 || total <= retail) { return LNG_RESULT_OK; }
	if (!SDL_CreateDirectory(directory) || !SDL_CreateDirectory(textures)) { return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED; }
	for (unsigned int index = retail; index < total; index++)
	{
		if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
		size_t size = 0;
		unsigned char *bytes = PatchExtract_BigLoad(patched, index, &size);
		bool written = true;
		bool model = bytes != NULL && NativeCharacterModel_RacerNames(bytes, size, NULL, NULL);
		bool textureSet = bytes != NULL && size >= sizeof(textureSetMagic) && memcmp(bytes, textureSetMagic, sizeof(textureSetMagic)) == 0;
		if (model || textureSet)
		{
			char name[32], path[PATCH_PATH_BYTES];
			SDL_snprintf(name, sizeof(name), model ? "%04u.ctr" : "%04u.ctv", index);
			written = ContentImport_Path(path, model ? directory : textures, name) && SDL_SaveFile(path, bytes, size);
		}
		written = written && (bytes == NULL || MemoryPack_ExtractModels(bytes, size, index, directory));
		SDL_free(bytes);
		if (!written) { return LNG_EXPANDED_PATCH_EXTRACT_EXTRA_FAILED; }
	}
	return LNG_RESULT_OK;
}

#endif
