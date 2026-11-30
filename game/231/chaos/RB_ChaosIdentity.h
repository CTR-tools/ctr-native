#ifndef CTR_NATIVE_RB_CHAOS_IDENTITY_H
#define CTR_NATIVE_RB_CHAOS_IDENTITY_H

struct BigHeader;
struct Driver;
struct GameTracker;
struct Model;

struct ChaosIdentity;

void Chaos_PreloadCharacterModels(struct BigHeader *bigfile);
void Chaos_PreloadCustomCharacterModels(struct BigHeader *bigfile);
void Chaos_SetCharacterModel(struct Driver *driver, int character, struct Model *model);
// The driver's race identity before its first transformation: character, model and custom selection.
void Chaos_RestoreIdentity(struct Driver *driver, const struct ChaosIdentity *identity);
void Chaos_UpdateTransformations(struct GameTracker *tracker);
void Chaos_ChangeIdentity(struct Driver *driver);

#endif
