#include <platform/custom-tracks/native_track_import.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_file.h>
#include <platform/custom-tracks/native_track_minimap.h>
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

enum { TRACK_IMPORT_PATH_MAX = 1024, TRACK_IMPORT_NAME_MAX = 200 };

enum TrackImportRole
{
	TRACK_IMPORT_LEV,
	TRACK_IMPORT_VRM,
	TRACK_IMPORT_SCA,
	TRACK_IMPORT_IMAGE,
	TRACK_IMPORT_MANIFEST,
	TRACK_IMPORT_MINIMAP,
	TRACK_IMPORT_ROLES,
	/* preview.png, which the game writes, then preview.jpg win over any other
	   image. Another one counts only when it is alone in the folder. */
	TRACK_IMPORT_GAME_PREVIEW = TRACK_IMPORT_ROLES,
	TRACK_IMPORT_NAMED_PREVIEW,
	TRACK_IMPORT_SCANNED_ROLES,
};

static int TrackFolder_Path(char *out, size_t capacity, const char *dir, const char *name)
{
	int length = SDL_snprintf(out, capacity, "%s/%s", dir, name);
	return length >= 0 && (size_t)length < capacity;
}

static int TrackFolder_ValidateFile(const struct NativeTrackRegistry *registry, enum NativeTrackFileRole role)
{
	struct NativeTrackFile *file = NativeTrackFile_Open(registry, NATIVE_TRACK_CUSTOM_ID_BASE, role);
	if (file == NULL)
	{
		return 0;
	}
	size_t size = NativeTrackFile_SectorBytes(file);
	void *buffer = malloc(size);
	int valid = buffer != NULL && NativeTrackFile_Read(file, buffer, size);
	free(buffer);
	NativeTrackFile_Close(file);
	return valid;
}

static enum ExpandedLngString TrackFolder_Install(const char *library, const char *name, const char *sources[TRACK_IMPORT_ROLES])
{
	const char *image = sources[TRACK_IMPORT_IMAGE];
	const char *extension = image != NULL ? strrchr(image, '.') : NULL;
	const char *preview = extension != NULL && SDL_strcasecmp(extension, ".png") == 0 ? "preview.png" : "preview.jpg";
	const char *files[TRACK_IMPORT_ROLES] = {"track.lev", "track.vrm", "track.sca", preview, "track.ini", NATIVE_TRACK_MINIMAP_FILE};
	char target[TRACK_IMPORT_PATH_MAX], staging[TRACK_IMPORT_PATH_MAX];
	char to[TRACK_IMPORT_PATH_MAX];
	SDL_PathInfo info;
	if (library == NULL || name == NULL || name[0] == '\0' ||
	    strlen(name) > TRACK_IMPORT_NAME_MAX || strcmp(name, ".") == 0 || strcmp(name, "..") == 0 ||
	    strpbrk(name, "/\\:<>\"|?*") != NULL || name[0] == '.')
	{
		return LNG_EXPANDED_IMPORT_INVALID_DESTINATION;
	}
	if (!TrackFolder_Path(target, sizeof(target), library, name) ||
	    SDL_snprintf(staging, sizeof(staging), "%s/.import-%llu", library,
	                 (unsigned long long)SDL_GetTicksNS()) >= (int)sizeof(staging))
	{
		return LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
	}
	if (!SDL_CreateDirectory(library))
	{
		return LNG_EXPANDED_IMPORT_CREATE_LIBRARY_FAILED;
	}
	if (SDL_GetPathInfo(target, &info))
	{
		return LNG_EXPANDED_IMPORT_DESTINATION_EXISTS;
	}
	if (SDL_GetPathInfo(staging, &info) || !SDL_CreateDirectory(staging))
	{
		return LNG_EXPANDED_IMPORT_CREATE_TEMP_FAILED;
	}
	enum ExpandedLngString error = LNG_RESULT_OK;
	for (size_t i = 0; i < SDL_arraysize(files); i++)
	{
		if (!TrackFolder_Path(to, sizeof(to), staging, files[i]))
		{
			error = LNG_EXPANDED_IMPORT_PATH_TOO_LONG;
			break;
		}
		if (sources[i] == NULL || sources[i][0] == '\0')
		{
			if (i <= TRACK_IMPORT_VRM)
			{
				error = LNG_EXPANDED_IMPORT_MISSING_FILES;
				break;
			}
			continue;
		}
		if (!SDL_GetPathInfo(sources[i], &info) || info.type != SDL_PATHTYPE_FILE || !SDL_CopyFile(sources[i], to))
		{
			error = LNG_EXPANDED_IMPORT_COPY_FAILED;
			break;
		}
	}
	struct NativeTrackRegistry *candidate = NativeTrackRegistry_Create();
	if (error == LNG_RESULT_OK && (candidate == NULL || !NativeTrackLibrary_ReadDirectory(candidate, staging, name)))
	{
		error = LNG_EXPANDED_IMPORT_INVALID_METADATA_FILES;
	}
	if (error == LNG_RESULT_OK && (!TrackFolder_ValidateFile(candidate, NATIVE_TRACK_FILE_LEV) ||
	                      !TrackFolder_ValidateFile(candidate, NATIVE_TRACK_FILE_VRM)))
	{
		error = LNG_EXPANDED_IMPORT_INVALID_FILES;
	}
	if (error == LNG_RESULT_OK)
	{
		struct NativeTrackRegistry *installed = NativeTrackLibrary_Scan(library, NULL);
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(candidate, NATIVE_TRACK_CUSTOM_ID_BASE);
		char contentIdentity[NATIVE_TRACK_CONTENT_IDENTITY_BYTES];
		if (installed == NULL)
		{
			error = LNG_EXPANDED_IMPORT_SCAN_FAILED;
		}
		else if (!track->identityDeclared && !NativeTrackLibrary_SetContentIdentity(track, contentIdentity))
		{
			error = LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
		}
		else if (NativeTrackRegistry_Find(installed, track->identityDeclared ? track->identity : contentIdentity, NULL))
		{
			error = LNG_EXPANDED_IMPORT_DUPLICATE;
		}
		NativeTrackRegistry_Destroy(installed);
	}
	NativeTrackRegistry_Destroy(candidate);
	if (error == LNG_RESULT_OK && (SDL_GetPathInfo(target, &info) || !SDL_RenamePath(staging, target)))
	{
		error = LNG_EXPANDED_IMPORT_PUBLISH_FAILED;
	}
	if (error != LNG_RESULT_OK)
	{
		for (size_t i = 0; i < SDL_arraysize(files); i++)
		{
			if (TrackFolder_Path(to, sizeof(to), staging, files[i]))
			{
				SDL_RemovePath(to);
			}
		}
		SDL_RemovePath(staging);
	}
	return error;
}

struct TrackImportDirectory
{
	char paths[TRACK_IMPORT_SCANNED_ROLES][TRACK_IMPORT_PATH_MAX];
	int severalImages;
	int ambiguous;
	int tooLong;
};

static SDL_EnumerationResult SDLCALL TrackFolder_Visit(void *userdata, const char *directory, const char *name)
{
	struct TrackImportDirectory *scan = userdata;
	const char *ext = strrchr(name, '.');
	int role = -1;
	if (ext != NULL && SDL_strcasecmp(ext, ".lev") == 0) { role = TRACK_IMPORT_LEV; }
	else if (ext != NULL && SDL_strcasecmp(ext, ".vrm") == 0) { role = TRACK_IMPORT_VRM; }
	else if (ext != NULL && SDL_strcasecmp(ext, ".sca") == 0) { role = TRACK_IMPORT_SCA; }
	else if (SDL_strcasecmp(name, "preview.png") == 0) { role = TRACK_IMPORT_GAME_PREVIEW; }
	else if (SDL_strcasecmp(name, "preview.jpg") == 0 || SDL_strcasecmp(name, "preview.jpeg") == 0) { role = TRACK_IMPORT_NAMED_PREVIEW; }
	else if (ext != NULL && (SDL_strcasecmp(ext, ".png") == 0 || SDL_strcasecmp(ext, ".jpg") == 0 || SDL_strcasecmp(ext, ".jpeg") == 0)) { role = TRACK_IMPORT_IMAGE; }
	else if (SDL_strcasecmp(name, "track.ini") == 0) { role = TRACK_IMPORT_MANIFEST; }
	else if (SDL_strcasecmp(name, NATIVE_TRACK_MINIMAP_FILE) == 0) { role = TRACK_IMPORT_MINIMAP; }
	if (role < 0)
	{
		return SDL_ENUM_CONTINUE;
	}
	char path[TRACK_IMPORT_PATH_MAX];
	SDL_PathInfo info;
	if (!TrackFolder_Path(path, sizeof(path), directory, name))
	{
		scan->tooLong = 1;
		return SDL_ENUM_FAILURE;
	}
	if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE)
	{
		return SDL_ENUM_CONTINUE;
	}
	if (role == TRACK_IMPORT_IMAGE && scan->paths[role][0] != '\0')
	{
		scan->severalImages = 1;
		return SDL_ENUM_CONTINUE;
	}
	if (scan->paths[role][0] != '\0')
	{
		scan->ambiguous = 1;
		return SDL_ENUM_FAILURE;
	}
	strcpy(scan->paths[role], path);
	return SDL_ENUM_CONTINUE;
}

enum ExpandedLngString NativeTrackImport_Directory(const char *library, const char *source, const char *name)
{
	if (source == NULL)
	{
		return LNG_EXPANDED_IMPORT_INVALID_SOURCE;
	}
	struct TrackImportDirectory scan = {0};
	if (!SDL_EnumerateDirectory(source, TrackFolder_Visit, &scan))
	{
		return scan.ambiguous ? LNG_EXPANDED_IMPORT_AMBIGUOUS_FILES : scan.tooLong ? LNG_EXPANDED_IMPORT_PATH_TOO_LONG : LNG_EXPANDED_IMPORT_READ_FOLDER_FAILED;
	}
	const char *sources[TRACK_IMPORT_ROLES];
	for (size_t i = 0; i < SDL_arraysize(sources); i++)
	{
		sources[i] = scan.paths[i][0] != '\0' ? scan.paths[i] : NULL;
	}
	if (scan.severalImages)
	{
		sources[TRACK_IMPORT_IMAGE] = NULL;
	}
	if (scan.paths[TRACK_IMPORT_NAMED_PREVIEW][0] != '\0')
	{
		sources[TRACK_IMPORT_IMAGE] = scan.paths[TRACK_IMPORT_NAMED_PREVIEW];
	}
	if (scan.paths[TRACK_IMPORT_GAME_PREVIEW][0] != '\0')
	{
		sources[TRACK_IMPORT_IMAGE] = scan.paths[TRACK_IMPORT_GAME_PREVIEW];
	}
	return TrackFolder_Install(library, name, sources);
}
