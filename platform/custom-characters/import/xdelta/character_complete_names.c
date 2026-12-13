#ifndef CTR_NATIVE_CHARACTER_COMPLETE_NAMES_C
#define CTR_NATIVE_CHARACTER_COMPLETE_NAMES_C
/* Completion: the names of the characters a patch appended, from its own list. Included
 * by native_character_import.c. */

/* The appended candidates in disc order, which is the order of a patch's own lists;
   0 when there are more than a patch can add. */
static size_t CharacterImport_AppendedOrder(const struct NativeCharacterImport *batch, size_t order[CHARACTER_IMPORT_APPENDED_CAPACITY])
{
	size_t found = 0;
	for (size_t i = 0; i < batch->count; i++)
	{
		if (!batch->items[i].appended) { continue; }
		if (found == CHARACTER_IMPORT_APPENDED_CAPACITY) { return 0; }
		size_t at = found++;
		while (at > 0 && batch->items[order[at - 1]].entry > batch->items[i].entry)
		{
			order[at] = order[at - 1];
			at--;
		}
		order[at] = i;
	}
	return found;
}

const struct NativeCharacterImportCandidate *NativeCharacterImport_Appended(const struct NativeCharacterImport *batch, size_t index, size_t count)
{
	size_t order[CHARACTER_IMPORT_APPENDED_CAPACITY];
	const bool matches = batch != NULL && index < count && CharacterImport_AppendedOrder(batch, order) == count;
	return matches ? &batch->items[order[index]].candidate : NULL;
}

static bool CharacterNames_Taken(const char *const *names, size_t count, size_t except, const char *name)
{
	for (size_t i = 0; i < count; i++)
	{
		if (i != except && SDL_strcasecmp(names[i], name) == 0) { return true; }
	}
	return false;
}

/* "crash" and "Biker" read "Crash Biker"; the retail base tells apart names several
   racers share, such as the "Classic" skin of each. */
static void CharacterNames_Full(char *out, size_t capacity, const char *base, const char *name)
{
	SDL_snprintf(out, capacity, "%s %s", base, name);
	if (base[0] >= 'a' && base[0] <= 'z') { out[0] = (char)SDL_toupper(base[0]); }
}

enum ExpandedLngString NativeCharacterImport_NameAppended(struct NativeCharacterImport *batch, const char *names, size_t stride, size_t count, size_t *named)
{
	*named = 0;
	if (batch == NULL || names == NULL) { return LNG_RESULT_OK; }
	size_t order[CHARACTER_IMPORT_APPENDED_CAPACITY];
	if (CharacterImport_AppendedOrder(batch, order) != count) { return LNG_RESULT_OK; }
	const char *list[CHARACTER_IMPORT_APPENDED_CAPACITY];
	for (size_t i = 0; i < count; i++) { list[i] = names + i * stride; }
	for (size_t i = 0; i < count; i++)
	{
		const struct NativeCharacterMetadata *metadata = &batch->items[order[i]].candidate.metadata;
		char name[NATIVE_CHARACTER_TEXT_BYTES];
		if (CharacterNames_Taken(list, count, i, list[i])) { CharacterNames_Full(name, sizeof(name), metadata->base, list[i]); }
		else { SDL_strlcpy(name, list[i], sizeof(name)); }
		struct NativeCharacterImportFields fields = {name, metadata->shortName, metadata->author, metadata->base, metadata->mask,
		                                             metadata->engine, metadata->wheels, metadata->mapColor, metadata->skinOf};
		if (!NativeCharacterImport_Update(batch, order[i], &fields, batch->items[order[i]].candidate.included)) { return LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED; }
		(*named)++;
	}
	return LNG_RESULT_OK;
}

#endif
