#ifndef CTR_NATIVE_TRACK_INSTALL_PREPARED_C
#define CTR_NATIVE_TRACK_INSTALL_PREPARED_C
/* Publication of the prepared tracks to the library. Included by native_content_import.c. */

static SDL_EnumerationResult SDLCALL TrackInstall_Publish(void *userdata, const char *directory, const char *name)
{
	struct TrackInstallPublish *publish = userdata;
	char source[PATCH_PATH_BYTES], target[PATCH_PATH_BYTES];
	if (SDL_GetAtomicInt(publish->cancel))
	{
		publish->error = LNG_EXPANDED_PATCH_CANCELLED;
	}
	else if (publish->count == PATCH_TRACK_LIMIT || !ContentImport_Path(source, directory, name) ||
	         !NativeExternalFile_FreePath(target, sizeof(target), publish->library, name))
	{
		publish->error = LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	else
	{
		char lev[PATCH_PATH_BYTES];
		const struct NativeTrackMetadata *preparedTrack = NULL;
		if (ContentImport_Path(lev, source, "track.lev"))
		{
			for (size_t i = 0; i < NativeTrackRegistry_Count(publish->prepared); i++)
			{
				const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(publish->prepared, NATIVE_TRACK_CUSTOM_ID_BASE + (int)i);
				if (track != NULL && strcmp(track->levPath, lev) == 0) { preparedTrack = track; break; }
			}
		}
		if (preparedTrack == NULL) { publish->error = LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; return SDL_ENUM_FAILURE; }
		if (!TrackReview_Included(publish->selection, preparedTrack->identity)) { return SDL_ENUM_CONTINUE; }
		/* Another version of a patch names its tracks like the first. */
		const char *folder = strrchr(target, '/') + 1;
		publish->error = NativeTrackImport_Directory(publish->library, source, folder);
		if (publish->error == LNG_RESULT_OK)
		{
			SDL_strlcpy(publish->installed[publish->count++], target, PATCH_PATH_BYTES);
			struct NativeTrackRegistry *candidate = NativeTrackRegistry_Create();
			if (candidate == NULL || !NativeTrackLibrary_ReadDirectory(candidate, target, folder))
			{
				publish->error = LNG_EXPANDED_PATCH_READ_IMPORTED_FAILED;
			}
			else
			{
				const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(candidate, NATIVE_TRACK_CUSTOM_ID_BASE);
				const char *selected = TrackReview_MusicChoice(publish->selection, track->identity);
				if (selected != NULL)
				{
					int level;
					const struct NativeTrackMetadata *music = NativeTrackRegistry_Find(publish->prepared, selected, &level) ?
					    NativeTrackRegistry_Get(publish->prepared, level) : NULL;
					char sca[PATCH_PATH_BYTES];
					if (music == NULL || music->scaPath == NULL || !ContentImport_Path(sca, target, "track.sca") ||
					    !SDL_CopyFile(music->scaPath, sca)) { publish->error = LNG_EXPANDED_PATCH_COPY_MUSIC_FAILED; }
				}
				if (publish->error == LNG_RESULT_OK && (selected != NULL || (track->music == NULL && track->scaPath != NULL)))
				{
					if (!NativeTrackLibrary_SetMusic(track, -1, 1)) { publish->error = LNG_EXPANDED_PATCH_SAVE_MUSIC_FAILED; }
				}
			}
			NativeTrackRegistry_Destroy(candidate);
		}
	}
	return publish->error == LNG_RESULT_OK ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
}

static enum ExpandedLngString TrackInstall_Prepared(const struct TrackReviewSelection *selection, SDL_AtomicInt *cancel,
    const char *prepared, const char *library)
{
	struct TrackInstallPublish publish = {.selection = selection, .cancel = cancel, .library = library, .prepared = NativeTrackLibrary_Scan(prepared, NULL)};
	if (publish.prepared == NULL) { return LNG_EXPANDED_PATCH_READ_PREPARED_FAILED; }
	enum ExpandedLngString error = LNG_RESULT_OK;
	if (!SDL_EnumerateDirectory(prepared, TrackInstall_Publish, &publish))
	{
		error = publish.error != LNG_RESULT_OK ? publish.error : LNG_EXPANDED_PATCH_READ_PREPARED_FAILED;
	}
	if (SDL_GetAtomicInt(cancel))
	{
		error = LNG_EXPANDED_PATCH_CANCELLED;
	}
	if (error == LNG_RESULT_OK && publish.count == 0) { error = LNG_EXPANDED_PATCH_NONE_SELECTED; }
	if (error != LNG_RESULT_OK)
	{
		for (int i = 0; i < publish.count; i++)
		{
			if (!NativeExternalFile_RemoveTree(publish.installed[i]))
			{
				error = LNG_EXPANDED_PATCH_ROLLBACK_FAILED;
			}
		}
	}
	NativeTrackRegistry_Destroy(publish.prepared);
	return error;
}

#endif
