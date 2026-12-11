#ifndef CTR_NATIVE_TRACK_REVIEW_CHOICES_C
#define CTR_NATIVE_TRACK_REVIEW_CHOICES_C
/* Review choices of a track import: tracks left out and music chosen per track. Included by native_content_import.c. */

enum { TRACK_PATCH_IDENTITY_BYTES = 256 };

struct TrackReviewMusicChoice { char track[TRACK_PATCH_IDENTITY_BYTES], source[TRACK_PATCH_IDENTITY_BYTES]; };

/* Review choices by stable track identity: tracks left out and chosen music. */
struct TrackReviewSelection
{
	struct TrackReviewMusicChoice musicChoices[PATCH_TRACK_LIMIT];
	int musicChoiceCount;
	char excluded[PATCH_TRACK_LIMIT][TRACK_PATCH_IDENTITY_BYTES];
	int excludedCount;
};

static int TrackReview_Included(const struct TrackReviewSelection *selection, const char *identity)
{
	for (int i = 0; identity != NULL && i < selection->excludedCount; i++)
	{
		if (strcmp(selection->excluded[i], identity) == 0) { return 0; }
	}
	return 1;
}

static const char *TrackReview_MusicChoice(const struct TrackReviewSelection *selection, const char *identity)
{
	for (int i = 0; identity != NULL && i < selection->musicChoiceCount; i++)
	{
		if (strcmp(selection->musicChoices[i].track, identity) == 0) { return selection->musicChoices[i].source; }
	}
	return NULL;
}

static bool TrackReview_ValidIdentity(const char *identity)
{
	return identity != NULL && identity[0] != '\0' && strlen(identity) < TRACK_PATCH_IDENTITY_BYTES;
}

static int TrackReview_SetIncluded(struct TrackReviewSelection *selection, const char *identity, int included)
{
	if (!TrackReview_ValidIdentity(identity)) { return 0; }
	int i = 0;
	while (i < selection->excludedCount && strcmp(selection->excluded[i], identity) != 0) { i++; }
	if (included)
	{
		if (i < selection->excludedCount)
		{
			memcpy(selection->excluded[i], selection->excluded[--selection->excludedCount], sizeof(selection->excluded[i]));
		}
		return 1;
	}
	if (i == selection->excludedCount)
	{
		if (i == PATCH_TRACK_LIMIT) { return 0; }
		SDL_strlcpy(selection->excluded[i], identity, sizeof(selection->excluded[i]));
		selection->excludedCount++;
	}
	return 1;
}

/* A NULL source clears the choice. */
static int TrackReview_SetMusic(struct TrackReviewSelection *selection, const char *identity, const char *source)
{
	if (!TrackReview_ValidIdentity(identity) || (source != NULL && !TrackReview_ValidIdentity(source))) { return 0; }
	int i = 0;
	while (i < selection->musicChoiceCount && strcmp(selection->musicChoices[i].track, identity) != 0) { i++; }
	if (source == NULL)
	{
		if (i < selection->musicChoiceCount) { selection->musicChoices[i] = selection->musicChoices[--selection->musicChoiceCount]; }
		return 1;
	}
	if (i == selection->musicChoiceCount)
	{
		if (i == PATCH_TRACK_LIMIT) { return 0; }
		selection->musicChoiceCount++;
	}
	SDL_strlcpy(selection->musicChoices[i].track, identity, sizeof(selection->musicChoices[i].track));
	SDL_strlcpy(selection->musicChoices[i].source, source, sizeof(selection->musicChoices[i].source));
	return 1;
}

#endif
