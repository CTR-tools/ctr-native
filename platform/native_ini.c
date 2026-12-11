#include <platform/native_ini.h>
#include <platform/native_external_file.h>
#include <SDL3/SDL.h>

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static char *NativeIni_Trim(char *text)
{
	while (isspace((unsigned char)*text))
	{
		text++;
	}
	char *end = text + strlen(text);
	while (end > text && isspace((unsigned char)end[-1]))
	{
		*--end = '\0';
	}
	return text;
}

enum NativeIniReadResult NativeIni_Read(FILE *file, char *buffer, size_t capacity, bool rejectLongLines,
                                      struct NativeIniLine *line)
{
	if (file == NULL || buffer == NULL || line == NULL || capacity < 2 || capacity > INT_MAX)
	{
		return NATIVE_INI_READ_ERROR;
	}
	while (fgets(buffer, (int)capacity, file) != NULL)
	{
		if (rejectLongLines && strchr(buffer, '\n') == NULL && !feof(file))
		{
			return NATIVE_INI_READ_TOO_LONG;
		}
		char *text = NativeIni_Trim(buffer);
		if (*text == '\0' || *text == ';' || *text == '#')
		{
			continue;
		}
		*line = (struct NativeIniLine){.type = NATIVE_INI_MALFORMED};
		if (*text == '[')
		{
			line->type = NATIVE_INI_SECTION;
			char *end = strchr(text + 1, ']');
			if (end != NULL)
			{
				*end = '\0';
				line->section = text + 1;
				line->trailingSectionText = *NativeIni_Trim(end + 1) != '\0';
			}
		}
		else
		{
			char *equals = strchr(text, '=');
			if (equals != NULL)
			{
				*equals = '\0';
				line->type = NATIVE_INI_VALUE;
				line->key = NativeIni_Trim(text);
				line->value = NativeIni_Trim(equals + 1);
			}
		}
		return NATIVE_INI_READ_RECORD;
	}
	return ferror(file) ? NATIVE_INI_READ_ERROR : NATIVE_INI_READ_END;
}

bool NativeIni_WriteSection(FILE *file, const char *section)
{
	return fprintf(file, "[%s]\n", section) >= 0;
}

bool NativeIni_WriteValue(FILE *file, const char *key, const char *value)
{
	return fprintf(file, "%s = %s\n", key, value) >= 0;
}

bool NativeIni_WriteInt(FILE *file, const char *key, int value)
{
	return fprintf(file, "%s = %d\n", key, value) >= 0;
}

bool NativeIni_ValidText(const char *text, size_t capacity, bool allowEmpty)
{
	if (text == NULL || strlen(text) >= capacity) { return false; }
	bool visible = false;
	for (const unsigned char *p = (const unsigned char *)text; *p != 0; p++)
	{
		if (*p < 32 || *p == 127) { return false; }
		if (*p != ' ') { visible = true; }
	}
	return visible || (allowEmpty && text[0] == '\0');
}

bool NativeIni_Save(const char *path, NativeIniWriter write, const void *context)
{
	enum { TEMPORARY_SUFFIX_BYTES = 64, TEMPORARY_ATTEMPTS = 16 };
	if (path == NULL || path[0] == '\0' || write == NULL || strlen(path) > SIZE_MAX - TEMPORARY_SUFFIX_BYTES)
	{
		return false;
	}
	size_t capacity = strlen(path) + TEMPORARY_SUFFIX_BYTES;
	char *temporary = malloc(capacity);
	if (temporary == NULL)
	{
		return false;
	}
	FILE *file = NULL;
	unsigned long long stamp = (unsigned long long)SDL_GetTicksNS();
	for (int attempt = 0; attempt < TEMPORARY_ATTEMPTS; attempt++)
	{
		int length = snprintf(temporary, capacity, "%s.%llu.%d.tmp", path, stamp, attempt);
		if (length < 0 || (size_t)length >= capacity)
		{
			break;
		}
		file = NativeExternalFile_CreateExclusive(temporary);
		if (file != NULL || errno != EEXIST)
		{
			break;
		}
	}
	if (file == NULL)
	{
		free(temporary);
		return false;
	}

	bool ok = write(file, context);
	if (ferror(file))
	{
		ok = false;
	}
	if (fflush(file) != 0)
	{
		ok = false;
	}
	if (fclose(file) != 0)
	{
		ok = false;
	}
	if (ok)
	{
		ok = SDL_RenamePath(temporary, path);
	}
	if (!ok)
	{
		remove(temporary);
	}
	free(temporary);
	return ok;
}

enum { NATIVE_INI_UPDATE_LINE_BYTES = 2048 };

struct NativeIniUpdateContext
{
	const char *path;
	const struct NativeIniUpdate *updates;
	size_t count;
	bool *written;
};

static bool NativeIni_SameSection(const char *a, const char *b)
{
	return (a == NULL && b == NULL) || (a != NULL && b != NULL && strcmp(a, b) == 0);
}

static bool NativeIni_WritePending(FILE *file, const struct NativeIniUpdateContext *context, const char *section)
{
	bool ok = true;
	for (size_t i = 0; ok && i < context->count; i++)
	{
		const struct NativeIniUpdate *update = &context->updates[i];
		if (context->written[i] || !NativeIni_SameSection(update->section, section)) { continue; }
		context->written[i] = true;
		if (update->value != NULL) { ok = NativeIni_WriteValue(file, update->key, update->value); }
	}
	return ok;
}

// Index of the update replacing this line, or count when the line is kept.
static size_t NativeIni_FindUpdate(const struct NativeIniUpdateContext *context, const char *section, char *line)
{
	char *text = NativeIni_Trim(line);
	char *equals = strchr(text, '=');
	if (*text == ';' || *text == '#' || *text == '[' || equals == NULL) { return context->count; }
	*equals = '\0';
	const char *key = NativeIni_Trim(text);
	for (size_t i = 0; i < context->count; i++)
	{
		if (NativeIni_SameSection(context->updates[i].section, section) && strcmp(context->updates[i].key, key) == 0) { return i; }
	}
	return context->count;
}

static bool NativeIni_UpdateWriter(FILE *file, const void *opaque)
{
	const struct NativeIniUpdateContext *context = opaque;
	FILE *source = fopen(context->path, "rb");
	if (source == NULL) { return false; }
	char line[NATIVE_INI_UPDATE_LINE_BYTES], scratch[NATIVE_INI_UPDATE_LINE_BYTES], section[NATIVE_INI_UPDATE_LINE_BYTES];
	bool inSection = false, ok = true, endsWithNewline = true;
	while (ok && fgets(line, sizeof(line), source) != NULL)
	{
		size_t length = strlen(line);
		endsWithNewline = length > 0 && line[length - 1] == '\n';
		if (!endsWithNewline && !feof(source)) { ok = false; break; }
		memcpy(scratch, line, length + 1);
		char *text = NativeIni_Trim(scratch);
		char *close = *text == '[' ? strchr(text, ']') : NULL;
		if (close != NULL)
		{
			ok = NativeIni_WritePending(file, context, inSection ? section : NULL);
			*close = '\0';
			memcpy(section, text + 1, strlen(text + 1) + 1);
			inSection = true;
			ok = ok && fputs(line, file) >= 0 && (endsWithNewline || fputc('\n', file) != EOF);
			endsWithNewline = true;
			continue;
		}
		memcpy(scratch, line, length + 1);
		size_t index = NativeIni_FindUpdate(context, inSection ? section : NULL, scratch);
		if (index == context->count) { ok = fputs(line, file) >= 0; continue; }
		if (!context->written[index] && context->updates[index].value != NULL)
		{
			ok = NativeIni_WriteValue(file, context->updates[index].key, context->updates[index].value);
			endsWithNewline = true;
		}
		context->written[index] = true;
	}
	if (ferror(source)) { ok = false; }
	fclose(source);
	if (ok && !endsWithNewline) { ok = fputc('\n', file) != EOF; }
	ok = ok && NativeIni_WritePending(file, context, inSection ? section : NULL);
	for (size_t i = 0; ok && i < context->count; i++)
	{
		const struct NativeIniUpdate *update = &context->updates[i];
		if (context->written[i] || update->value == NULL) { continue; }
		ok = NativeIni_WriteSection(file, update->section) && NativeIni_WritePending(file, context, update->section);
	}
	return ok;
}

bool NativeIni_Update(const char *path, const struct NativeIniUpdate *updates, size_t count)
{
	if (path == NULL || updates == NULL || count == 0) { return false; }
	for (size_t i = 0; i < count; i++)
	{
		if (updates[i].section == NULL || updates[i].key == NULL) { return false; }
	}
	bool *written = calloc(count, sizeof(*written));
	if (written == NULL) { return false; }
	const struct NativeIniUpdateContext context = {.path = path, .updates = updates, .count = count, .written = written};
	bool ok = NativeIni_Save(path, NativeIni_UpdateWriter, &context);
	free(written);
	return ok;
}
