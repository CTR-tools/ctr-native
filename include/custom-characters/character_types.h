#ifndef CTR_CUSTOM_CHARACTER_TYPES_H
#define CTR_CUSTOM_CHARACTER_TYPES_H

#include <stdbool.h>
#include <platform/custom-characters/native_character_library.h>

struct Model;

struct CustomCharacterSelection
{
	char identity[256];
	// Indexed by NativeCharacterModelDetail; empty selects the retail base.
	char modelPaths[NATIVE_CHARACTER_MODEL_DETAILS][1024];
	// NativeCharacterSource for each racing animation.
	unsigned char animations[NATIVE_CHARACTER_ANIMATIONS];
	// NativeCharacterSource of the voices, and what a custom choice plays for a voice
	// the package lacks.
	unsigned char voices;
	bool muteMissingVoices;
	char iconPixels[1024];
	char iconClut[1024];
	char audioDirectory[1024];
	int baseID;
	int engine;
	bool maskAku;
	bool wheels;
	// Minimap dot colour as 0xRRGGBB, when the character sets one.
	bool hasMapColor;
	unsigned mapColor;
};

struct CustomCharacterModelCache
{
	struct Model *model;
	char identity[256];
	bool attempted;
	int detail;
};

struct CustomCharacterAdventureSelection
{
	char identity[ADV_MULTIPLAYER_NUM_PLAYERS_MAX][sizeof(((struct CustomCharacterSelection *)0)->identity)];
};

#endif
