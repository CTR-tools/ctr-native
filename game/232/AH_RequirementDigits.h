#pragma once

#include <common.h>

// STATIC_BIG1 holds the digits 1 to 8, one per header; 0 and 9 are separate models.
static inline b32 AH_Requirements_DigitHasHeader(s32 digit)
{
	return digit >= 1 && digit <= 8;
}

static inline s32 AH_Requirements_DigitModel(s32 digit)
{
	if (AH_Requirements_DigitHasHeader(digit))
	{
		return STATIC_BIG1;
	}
	return digit == 0 ? STATIC_BIG0 : STATIC_BIG9;
}

static inline void AH_Requirements_SelectDigit(struct Instance *inst, s32 digit, struct Instance *(*sample)(struct Instance *))
{
	if (inst == NULL || !AH_Requirements_DigitHasHeader(digit))
	{
		return;
	}
	// The sampled queue has its own instance storage. A culled glyph may
	// have no copy, in which case the live draw must remain untouched.
	if (sample)
	{
		inst = sample(inst);
		if (!inst)
		{
			return;
		}
	}
	const struct ModelHeader *header = &inst->model->headers[digit - 1];
	struct InstDrawPerPlayer *idpp = INST_GETIDPP(inst);
	idpp->ptrCommandList = header->ptrCommandList;
	idpp->ptrColorLayout = (u32)header->ptrColors;
	idpp->ptrTexLayout = header->ptrTexLayout;
	idpp->ptrCurrFrame = header->ptrFrameData;
}

// The render queue picks a model's first header, so the digits are chosen again every frame.
static inline void AH_Requirements_SelectDigits(const struct AHRequirements *shown, struct Instance *(*sample)(struct Instance *))
{
	for (int i = 0; i < shown->count; i++)
	{
		AH_Requirements_SelectDigit(shown->parts[i][AH_REQUIREMENT_ONES], shown->amounts[i] % 10, sample);
		AH_Requirements_SelectDigit(shown->parts[i][AH_REQUIREMENT_TENS], shown->amounts[i] / 10, sample);
	}
}
