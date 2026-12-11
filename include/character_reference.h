#ifndef CTR_CHARACTER_REFERENCE_H
#define CTR_CHARACTER_REFERENCE_H

struct AdvProgress;
struct HighScoreEntry;
struct GhostProfile;

// Borrowed identity remains valid for the lifetime of its owning selection/profile.
struct CharacterReference
{
	int baseID;
	const char *identity;
};

struct CharacterReference Character_FromDriver(int driver);
struct CharacterReference Character_FromSavedID(int characterID);
struct CharacterReference Character_FromAdventure(const struct AdvProgress *profile, int slot, int player);
struct CharacterReference Character_FromHighScore(const struct HighScoreEntry *entry);
struct CharacterReference Character_FromGhostProfile(const struct GhostProfile *profile);

#endif
