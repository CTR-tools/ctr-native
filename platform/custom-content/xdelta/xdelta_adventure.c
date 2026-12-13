#ifndef CTR_NATIVE_XDELTA_ADVENTURE_C
#define CTR_NATIVE_XDELTA_ADVENTURE_C
/* The adventure a patch with an ADVC.BIN menu plays: which selections follow each other, read from
 * the routine that builds the route, the prepared track each one loads and who races as its bosses.
 * No patch code is run. Included by native_content_import.c after the track attempts and the skins. */

enum { ADVC_ROUTE_HUBS = NATIVE_IMPORT_ADVENTURE_BOSSES };

/* The routine fills the order table: the next races of each hub, then the hub's boss. Both known
 * menus have the same one; only the addresses differ, left at 0 here. */
static const uint32_t s_advcRouteCode[] = {
	0x3c0c0000, 0x3c0d0000, 0x3c0b0000, 0x3c0a0000, 0x3c090000, 0xa0430000, 0x24060015, 0x00002825,
	0x00004025, 0x00003825, 0x258c0000, 0x25ad0000, 0x256b0000, 0x254a0000, 0x25290000, 0x240f0005,
	0x01851021, 0xa0470000, 0x01a51021, 0x90580000, 0x30ae00ff, 0x00001025, 0x00482021, 0x00471821,
	0x24420001, 0x304200ff, 0x0058c82b, 0x308400ff, 0x1720001a, 0x306300ff, 0x13000002, 0x00001025,
	0x2702ffff, 0x304200ff, 0x01631821, 0x24e40001, 0xa0660000, 0x00442021, 0x00484021, 0x01461821,
	0x00471021, 0xa0620000, 0x24a50001, 0x01261021, 0x308400ff, 0x310800ff, 0xa04e0000, 0x14af0005,
	0x24c60001, 0x3c020000, 0xa0440000, 0x03e00008, 0x00000000, 0x1000ffda, 0x00803825, 0x0163c821,
	0xa3240000, 0x0144c821, 0x01242021, 0xa3230000, 0x1000ffd9, 0xa08e0000,
};
/* Where the routine loads the upper and lower halves of the hub lengths' and the order's address. */
enum { ADVC_ROUTE_LENGTHS_UPPER = 1, ADVC_ROUTE_ORDER_UPPER = 2, ADVC_ROUTE_LENGTHS_LOWER = 11, ADVC_ROUTE_ORDER_LOWER = 12 };

static bool PatchAdvc_RouteWordIsAddress(size_t index)
{
	return index <= 5 || (index >= 10 && index <= 14) || index == 49 || index == 50;
}

static bool PatchAdvc_RouteCodeAt(const struct PatchMusicBytes *advc, size_t at)
{
	for (size_t i = 0; i < SDL_arraysize(s_advcRouteCode); i++)
	{
		uint32_t word = PatchAdvc_Word(advc, at + i * 4);
		if ((PatchAdvc_RouteWordIsAddress(i) ? word & UINT32_C(0xffff0000) : word) != s_advcRouteCode[i]) { return false; }
	}
	return true;
}

/* The selections in the order they are played. Only a route shaped like the retail hubs is accepted:
 * four hubs of four races and a boss, then one last boss. */
static bool PatchAdvc_Route(const struct PatchMusicBytes *advc, int route[NATIVE_IMPORT_ADVENTURE_STOPS])
{
	uint32_t order, names;
	if (!PatchAdvc_FindTitleTables(advc, &order, &names)) { return false; }
	size_t code = 0;
	int matches = 0;
	for (size_t at = 0; at + sizeof(s_advcRouteCode) <= advc->size; at += 4)
	{
		if (PatchAdvc_RouteCodeAt(advc, at)) { code = at; matches++; }
	}
	if (matches != 1 ||
	    PatchAdvc_Join(PatchAdvc_Word(advc, code + ADVC_ROUTE_ORDER_UPPER * 4), PatchAdvc_Word(advc, code + ADVC_ROUTE_ORDER_LOWER * 4)) != order)
	{
		return false;
	}
	const uint32_t lengths = PatchAdvc_Join(PatchAdvc_Word(advc, code + ADVC_ROUTE_LENGTHS_UPPER * 4),
	                                        PatchAdvc_Word(advc, code + ADVC_ROUTE_LENGTHS_LOWER * 4));
	if (!PatchAdvc_Contains(advc, lengths, ADVC_ROUTE_HUBS)) { return false; }
	int stops = 0, race = 0;
	for (int hub = 0; hub < ADVC_ROUTE_HUBS; hub++)
	{
		const int races = hub < ADVC_ROUTE_HUBS - 1 ? NATIVE_IMPORT_ADVENTURE_HUB_STOPS - 1 : 0;
		if (advc->data[lengths - s_patchAdvcBase + (size_t)hub] != races + 1) { return false; }
		for (int i = 0; i < races; i++) { route[stops++] = race++; }
		route[stops++] = ADVC_FIRST_BOSS_LEVEL + hub;
	}
	return true;
}

enum
{
	ADVC_MIPS_SH = 41,
	ADVC_BOSS_WINDOW = 16,
	/* Where the second driver's character is kept, from the start of the game's data. */
	ADVC_SECOND_CHARACTER = 0x64e6,
	ADVC_BOSS_TABLES = 2,
};

/* The byte tables read for a boss before the second driver's character is stored at `at`: its racer,
 * then, in the patches that add skins, which of the racer's it wears. Returns how many there are. */
static size_t PatchAdvc_BossTablesAt(const struct PatchMusicBytes *advc, size_t at, const unsigned char *tables[ADVC_BOSS_TABLES])
{
	const uint32_t store = PatchAdvc_Word(advc, at);
	if (PatchAdvc_Op(store) != ADVC_MIPS_SH || (store & 0xffff) != ADVC_SECOND_CHARACTER) { return 0; }
	bool countsFromBosses = false;
	size_t found = 0;
	for (size_t next = at - ADVC_BOSS_WINDOW * 4; next < at; next += 4)
	{
		const uint32_t word = PatchAdvc_Word(advc, next);
		const unsigned op = PatchAdvc_Op(word);
		uint32_t address;
		countsFromBosses = countsFromBosses || ((op == ADVC_MIPS_LBU || op == ADVC_MIPS_ADDIU) && (int16_t)word == -ADVC_FIRST_BOSS_LEVEL);
		if (found < ADVC_BOSS_TABLES && PatchAdvc_Split(advc, next, next, &address) && PatchAdvc_Contains(advc, address, ADVC_ROUTE_HUBS))
		{
			tables[found++] = advc->data + address - s_patchAdvcBase;
		}
	}
	return countsFromBosses ? found : 0;
}

/* The boss tables of the one place that reads them, or 0. */
static size_t PatchAdvc_BossTables(const struct PatchMusicBytes *advc, const unsigned char *tables[ADVC_BOSS_TABLES])
{
	size_t count = 0;
	for (size_t at = ADVC_BOSS_WINDOW * 4; at + 4 <= advc->size; at += 4)
	{
		const unsigned char *candidates[ADVC_BOSS_TABLES];
		const size_t found = PatchAdvc_BossTablesAt(advc, at, candidates);
		if (found == 0) { continue; }
		if (count != 0) { return 0; }
		count = found;
		memcpy(tables, candidates, found * sizeof(candidates[0]));
	}
	for (int boss = 0; count != 0 && boss < ADVC_ROUTE_HUBS; boss++)
	{
		if (tables[0][boss] >= ADVC_SKIN_RACERS) { return 0; }
	}
	return count;
}

/* The appended character that is a racer's skin, counting only the skins it has. */
static const struct NativeCharacterImportCandidate *XdeltaAdventure_SkinCharacter(const struct NativeCharacterImport *characters,
    const struct AdvcSkins *skins, int racer, int skin)
{
	for (size_t i = 0; i < skins->count; i++)
	{
		if (skins->racer[i] == racer && skin-- == 0) { return NativeCharacterImport_Appended(characters, i, skins->count); }
	}
	return NULL;
}

/* The character a patch puts in a retail racer's place. */
static const struct NativeCharacterImportCandidate *XdeltaAdventure_SlotCharacter(const struct NativeCharacterImport *characters, int racer)
{
	for (size_t i = 0; i < NativeCharacterImport_Count(characters); i++)
	{
		const struct NativeCharacterImportCandidate *candidate = NativeCharacterImport_Get(characters, i);
		if (candidate->sourceID == racer) { return candidate; }
	}
	return NULL;
}

/* Who waits in each garage. Bosses that cannot be read stay unknown. */
static void XdeltaAdventure_FindBosses(const struct PatchMusic *music, const struct NativeCharacterImport *characters,
    struct NativeImportAdventure *adventure)
{
	const unsigned char *tables[ADVC_BOSS_TABLES];
	const size_t count = PatchAdvc_BossTables(&music->loaderTitles, tables);
	struct AdvcSkins *skins = count == ADVC_BOSS_TABLES ? calloc(1, sizeof(*skins)) : NULL;
	if (skins != NULL) { PatchAdvc_Skins(&music->loaderTitles, skins); }
	for (int i = 0; i < NATIVE_IMPORT_ADVENTURE_BOSSES; i++)
	{
		struct NativeImportAdventureBoss *boss = &adventure->bosses[i];
		*boss = (struct NativeImportAdventureBoss){.character = count != 0 ? tables[0][i] : -1};
		if (count == 0) { continue; }
		const struct NativeCharacterImportCandidate *candidate =
		    skins != NULL ? XdeltaAdventure_SkinCharacter(characters, skins, boss->character, tables[1][i]) : NULL;
		if (candidate == NULL) { candidate = XdeltaAdventure_SlotCharacter(characters, boss->character); }
		if (candidate != NULL) { SDL_strlcpy(boss->identity, candidate->metadata.identity, sizeof(boss->identity)); }
	}
	free(skins);
}

/* The stable identity and title of a prepared track. */
static bool XdeltaAdventure_ReadTrack(const char *prepared, const char *name, struct NativeImportAdventureTrack *track)
{
	char directory[PATCH_PATH_BYTES];
	struct NativeTrackRegistry *registry = NativeTrackRegistry_Create();
	const bool read = registry != NULL && ContentImport_Path(directory, prepared, name) && NativeTrackLibrary_ReadDirectory(registry, directory, name);
	if (read)
	{
		const struct NativeTrackMetadata *metadata = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE);
		SDL_strlcpy(track->identity, metadata->identity, sizeof(track->identity));
		SDL_strlcpy(track->title, metadata->title, sizeof(track->title));
	}
	NativeTrackRegistry_Destroy(registry);
	return read;
}

/* What a selection loads: the prepared track with the same files, or the retail circuit it leaves
 * as it was. Comparing files keeps apart tracks that share a VRM and joins those that repeat. */
static bool XdeltaAdventure_FindTrack(const struct TrackLoaderPair *pair, const char *prepared, int vrm, int lev,
    struct NativeImportAdventureTrack *track)
{
	if (vrm >= PATCH_TRACK_GROUPS * PATCH_FILES_PER_GROUP) { return false; }
	int changed = TrackLoaderPair_Extract(pair, vrm, lev);
	if (changed < 0) { return false; }
	track->retailLevel = -1;
	if (changed == 0)
	{
		track->retailLevel = vrm / PATCH_FILES_PER_GROUP;
		return track->retailLevel < PATCH_TRACK_COUNT;
	}
	struct TrackPairCheck check = {.lev = pair->newLev, .vrm = pair->newVrm};
	return SDL_EnumerateDirectory(prepared, TrackLoaderTables_CheckPreparedPair, &check) && !check.failed && check.duplicate &&
	       XdeltaAdventure_ReadTrack(prepared, check.match, track);
}

/* All stops or none: an adventure with a hole is not offered, and the tracks import as usual. */
static bool XdeltaAdventure_Find(const struct PatchMusic *music, const char *work, SDL_AtomicInt *cancel, struct NativeImportAdventure *adventure)
{
	int route[NATIVE_IMPORT_ADVENTURE_STOPS];
	unsigned char vrm[ADVC_SELECTIONS], lev[ADVC_SELECTIONS];
	char prepared[PATCH_PATH_BYTES];
	struct TrackLoaderPair pair;
	if (!PatchLoader_Files(&music->exe, vrm, lev) || !PatchAdvc_Route(&music->loaderTitles, route) ||
	    !ContentImport_Path(prepared, work, "prepared") || !TrackLoaderPair_Open(&pair, work))
	{
		return false;
	}
	for (int stop = 0; stop < NATIVE_IMPORT_ADVENTURE_STOPS; stop++)
	{
		const int selection = route[stop];
		if (SDL_GetAtomicInt(cancel) ||
		    !XdeltaAdventure_FindTrack(&pair, prepared, vrm[selection], lev[selection], &adventure->stops[stop]))
		{
			return false;
		}
	}
	return true;
}

#endif
