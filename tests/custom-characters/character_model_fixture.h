#ifndef CTR_TEST_CHARACTER_MODEL_FIXTURE_H
#define CTR_TEST_CHARACTER_MODEL_FIXTURE_H

#include <shared/ctr_test_files.h>
#include <stdbool.h>
#include <string.h>

enum { CHARACTER_FIXTURE_MODEL_BYTES = 4 + 24 + 64 + 8, CHARACTER_FIXTURE_POSE_ID = 0x82 };

/* Smallest model envelope accepted by NativeCharacterModel_Read; tag varies its content.
   Racer models carry no model ID and podium poses a dance model's. */
static void CharacterModelFixture_Build(unsigned char *model, unsigned char tag, bool pose)
{
	memset(model, 0, CHARACTER_FIXTURE_MODEL_BYTES);
	CtrTest_PutLE32(model, 24 + 64);
	model[4] = tag;
	model[4 + 16] = pose ? CHARACTER_FIXTURE_POSE_ID : 0xff;
	model[4 + 17] = pose ? 0 : 0xff;
	model[4 + 18] = 1;
	CtrTest_PutLE32(model + 4 + 20, 24);
	CtrTest_PutLE32(model + 4 + 24 + 64, 4);
	CtrTest_PutLE32(model + 8 + 24 + 64, 20);
}

#endif
