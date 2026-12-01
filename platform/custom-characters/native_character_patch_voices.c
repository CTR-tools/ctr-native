#ifndef CTR_NATIVE_CHARACTER_PATCH_VOICES_C
#define CTR_NATIVE_CHARACTER_PATCH_VOICES_C
/* Short racer voices a patch changed in its HOWL banks. Included by
 * native_content_patch.c after the patch audio parser. */

/* The source retail ID, not the user-selected fallback, determines the two
   OtherFX records. Resolve samples through HOWL banks rather than offsets from
   the patched file's unrelated sample sizes. */
static const unsigned char *ContentPatch_VoiceSample(const struct PatchHowl *howl, unsigned int effect,
    const unsigned char **header, size_t *size)
{
	size_t offset = 40 + (size_t)howl->samples * 4 + (size_t)effect * 8;
	if (effect >= NativeBytes_ReadLE32(howl->bytes.data + 20) || !PatchMusic_Range(howl->bytes.size, offset, 8) || offset + 8 > howl->offsets) { return NULL; }
	*header = howl->bytes.data + offset;
	unsigned int id = NativeBytes_ReadLE16(*header + 4);
	for (unsigned int i = 0; i < howl->banks; i++)
	{
		struct PatchBank bank;
		if (PatchMusic_Bank(howl, i, &bank) && PatchMusic_InBank(howl, &bank, id))
		{
			return PatchMusic_Sample(howl, &bank, id, size);
		}
	}
	return NULL;
}

static enum ExpandedLngString ContentPatch_CollectShortVoices(struct NativeCharacterImport *characters,
    const struct PatchMusic *music, SDL_AtomicInt *cancel)
{
	enum { CHARACTER_FIRST_SHORT_FX = 28, CHARACTER_SECOND_SHORT_FX = 44 };
	if (!music->available) { return LNG_TRACK_RESULT_OK; }
	for (size_t i = 0; i < NativeCharacterImport_Count(characters); i++)
	{
		const struct NativeCharacterImportCandidate *candidate = NativeCharacterImport_Get(characters, i);
		int id = candidate->sourceID;
		for (int voice = 0; voice < NATIVE_CHARACTER_SHORT_VOICES; voice++)
		{
			if (SDL_GetAtomicInt(cancel)) { return LNG_EXPANDED_PATCH_CANCELLED; }
			unsigned int effect = (unsigned int)(CHARACTER_FIRST_SHORT_FX + id + voice * (CHARACTER_SECOND_SHORT_FX - CHARACTER_FIRST_SHORT_FX));
			const unsigned char *oldHeader = NULL, *newHeader = NULL;
			size_t oldSize = 0, newSize = 0;
			const unsigned char *oldSample = ContentPatch_VoiceSample(&music->original, effect, &oldHeader, &oldSize);
			const unsigned char *newSample = ContentPatch_VoiceSample(&music->patched, effect, &newHeader, &newSize);
			if (oldSample == NULL || newSample == NULL) { continue; }
			if (oldSize == newSize && memcmp(oldHeader, newHeader, 8) == 0 && memcmp(oldSample, newSample, oldSize) == 0) { continue; }
			if (!NativeCharacterImport_SetShortVoice(characters, i, voice, newHeader, newSample, newSize))
			{
				return LNG_EXPANDED_IMPORT_COPY_FAILED;
			}
		}
	}
	return LNG_TRACK_RESULT_OK;
}

#endif
