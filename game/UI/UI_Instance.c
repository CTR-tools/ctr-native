#include <common.h>
#include <game/adventure-rules/AdventureSession.h>

enum UIInstanceConstants
{
	UI_INSTANCE_MENU_READY_SHOW_MENU = 1,
	UI_INSTANCE_DRIVER_COUNT = 8,
	UI_INSTANCE_THREAD_FLAGS = SIZE_RELATIVE_POOL_BUCKET(sizeof(struct UiElement3D), NONE, SMALL, HUD),
	UI_INSTANCE_DEFAULT_LIGHT_X = -3224,
	UI_INSTANCE_DEFAULT_LIGHT_Y = 2463,
	UI_INSTANCE_DEFAULT_LIGHT_Z = 562,
	UI_INSTANCE_CRYSTAL_LIGHT_X = -2912,
	UI_INSTANCE_CRYSTAL_LIGHT_Y = 2912,
	UI_INSTANCE_CRYSTAL_LIGHT_Z = -728,
	UI_INSTANCE_GEM_COLOR = 0x6c08080,
	UI_INSTANCE_CRYSTAL_COLOR = 0xd22fff0,
	UI_INSTANCE_RELIC_COLOR = 0x60a5ff0,
	UI_INSTANCE_KEY_COLOR = 0xdca6000,
	UI_INSTANCE_CTR_COLOR = 0xffc8000,
	UI_INSTANCE_CTR_LETTER_COUNT = 3,
	UI_INSTANCE_CTR_LETTER_VEL_STEP = 4,
	UI_INSTANCE_CTR_LETTER_VEL_Y = 0xc,
	UI_INSTANCE_TOKEN_COLOR_R_SHIFT = 0x14,
	UI_INSTANCE_TOKEN_COLOR_G_SHIFT = 0xc,
	UI_INSTANCE_TOKEN_COLOR_B_SHIFT = 4,
	UI_INSTANCE_PUSHBUFFER_Z = 0x200,
	UI_INSTANCE_DEPTH_BIAS = 0x80,
	UI_INSTANCE_ROTATE_NONE = 0,
	UI_INSTANCE_SCALE = 0x1000,
	UI_INSTANCE_3P4P_BIG_NUM_SCALE = 0xc00,
	UI_INSTANCE_RELIC_PLATINUM_TYPE = 2,
	UI_INSTANCE_RANK_TRANSITION_FRAMES = 5,
	UI_INSTANCE_RELIC_TIME_UNITS_PER_MINUTE = 0xe100,
	UI_INSTANCE_RELIC_TIME_UNITS_PER_10_SECONDS = 0x2580,
	UI_INSTANCE_RELIC_TIME_UNITS_PER_SECOND = 0x3c0,
	UI_INSTANCE_RELIC_TIME_UNITS_PER_TENTH_SECOND = 0x60,
	UI_INSTANCE_SECONDS_TENS_DIGIT_BASE = 6,
	UI_INSTANCE_DECIMAL_DIGIT_BASE = 10,
	UI_INSTANCE_RELIC_HUNDREDTH_SCALE = 100,
};


// A relic race, a crystal challenge and a CTR token run are all shared between
// the pair, so these models are made once and laid out for the whole display
// from the 1P HUD. That layout is also the one their overlays animate against,
// and it keeps the models in the top half of a split screen at their 1P size.
static b32 UI_INSTANCE_IsSharedHudModel(int modelID)
{
	b32 isCtrLetter = (u32)(modelID - STATIC_C) < UI_INSTANCE_CTR_LETTER_COUNT;

	return isCtrLetter || (modelID == STATIC_CRYSTAL) || (modelID == STATIC_TOKEN) || (modelID == STATIC_RELIC) ||
	       (modelID == STATIC_TIME_CRATE_01);
}

static void UI_INSTANCE_BirthRankTens(struct Instance *ones)
{
	struct Thread *parent = ones->thread;
	struct Instance *tens = INSTANCE_Birth2DWithThread(STATIC_BIG1, parent->name, SMALL, HUD, NULL, 0, parent);
	if (tens == NULL)
	{
		return;
	}
	tens->thread->funcThDestroy = PROC_DestroyInstance;
	tens->flags |= HIDE_MODEL;
	tens->depthBiasNormal = ones->depthBiasNormal;
	tens->depthBiasSecondary = ones->depthBiasSecondary;
}

static void UI_INSTANCE_SetDefaultLight(struct UiElement3D *ui3D)
{
	ui3D->lightDir.x = UI_INSTANCE_DEFAULT_LIGHT_X;
	ui3D->lightDir.y = UI_INSTANCE_DEFAULT_LIGHT_Y;
	ui3D->lightDir.z = UI_INSTANCE_DEFAULT_LIGHT_Z;
}

// Color and light of the HUD models that have their own.
static void UI_INSTANCE_LightModel(struct Instance *inst, struct UiElement3D *ui3D, int modelID)
{
	if ((u32)(modelID - STATIC_C) < UI_INSTANCE_CTR_LETTER_COUNT)
	{
		// -4 for C
		// +0 for T
		// +4 for R
		ui3D->vel[0] = (modelID - STATIC_T) * UI_INSTANCE_CTR_LETTER_VEL_STEP;
		ui3D->vel[1] = UI_INSTANCE_CTR_LETTER_VEL_Y;
		inst->colorRGBA = UI_INSTANCE_CTR_COLOR;
		UI_INSTANCE_SetDefaultLight(ui3D);
		inst->flags |= (DRAW_TRANSPARENT | USE_SPECULAR_LIGHT);
	}
	else if (modelID == STATIC_TOKEN)
	{
		int advCupID = AdventureSession_PadTokenColor(AdventureSession_PadOfLevel(sdata->gGT->levelID));
		s16 *cupColor = &data.AdvCups[advCupID].color[0];

		inst->colorRGBA = (cupColor[0] << UI_INSTANCE_TOKEN_COLOR_R_SHIFT) | (cupColor[1] << UI_INSTANCE_TOKEN_COLOR_G_SHIFT) |
		                  (cupColor[2] << UI_INSTANCE_TOKEN_COLOR_B_SHIFT);
		UI_INSTANCE_SetDefaultLight(ui3D);
		inst->flags |= (DRAW_TRANSPARENT | USE_SPECULAR_LIGHT);
	}
	else if (modelID == STATIC_CRYSTAL)
	{
		inst->colorRGBA = UI_INSTANCE_CRYSTAL_COLOR;
		ui3D->lightDir.x = UI_INSTANCE_CRYSTAL_LIGHT_X;
		ui3D->lightDir.y = UI_INSTANCE_CRYSTAL_LIGHT_Y;
		ui3D->lightDir.z = UI_INSTANCE_CRYSTAL_LIGHT_Z;
		inst->flags |= USE_SPECULAR_LIGHT;
	}
	else if (modelID == STATIC_GEM || modelID == STATIC_RELIC || modelID == STATIC_KEY)
	{
		inst->colorRGBA = modelID == STATIC_GEM     ? UI_INSTANCE_GEM_COLOR
		                  : modelID == STATIC_RELIC ? UI_INSTANCE_RELIC_COLOR
		                                            : UI_INSTANCE_KEY_COLOR;
		UI_INSTANCE_SetDefaultLight(ui3D);
		inst->flags |= USE_SPECULAR_LIGHT;
	}
}

static void UI_INSTANCE_SetScreenPosition(struct Instance *inst, int x, int y, int depth)
{
	inst->matrix.t[0] = UI_ConvertX_2(x, depth);
	inst->matrix.t[1] = UI_ConvertY_2(y, depth);
	inst->matrix.t[2] = depth;
}

// Sizes a placed HUD model and, when asked, turns it toward the camera.
static void UI_INSTANCE_Orient(struct Instance *inst, struct UiElement3D *ui3D, s16 scale, int rotateToHud)
{
	SVec3 rot = {0};

	inst->scale.x = scale;
	inst->scale.y = scale;
	inst->scale.z = scale;
	inst->depthBiasNormal = UI_INSTANCE_DEPTH_BIAS;
	inst->depthBiasSecondary = UI_INSTANCE_DEPTH_BIAS;
	if (rotateToHud != UI_INSTANCE_ROTATE_NONE)
	{
		rot.x = -(s16)ratan2(inst->matrix.t[1], inst->matrix.t[2]);
	}

	// converted to TEST in rebuildPS1
	ConvertRotToMatrix(&ui3D->m, &rot);

	ui3D->rot.x = 0;
	ui3D->rot.y = 0;
	ui3D->rot.z = 0;
	ui3D->scale = UI_INSTANCE_SCALE;
}

struct Instance *UI_INSTANCE_BirthWithThread(int modelID, int tickFunc, int hudSlot, int rotateToHud, int pushBuffer, int threadName)
{
	struct GameTracker *gGT = sdata->gGT;
	struct Model *model = gGT->modelPtr[modelID];
	struct UiElement2D *hudStruct;
	struct Instance *inst = NULL;
	struct Thread *driverThread;

	if (model == 0)
	{
		return NULL;
	}

	hudStruct = data.hudStructPtr[gGT->numPlyrCurrGame - 1];
	driverThread = gGT->threadBuckets[PLAYER].thread;

	while (driverThread != 0)
	{
		struct Driver *driver = driverThread->object;
		struct UiElement3D *ui3D;
		struct Thread *hudThread;
		s16 createdModelID;
		s16 scale;

		hudThread = PROC_BirthWithObject(UI_INSTANCE_THREAD_FLAGS, (void *)tickFunc, (char *)threadName, NULL);

		// Get the object attached to the thread
		ui3D = hudThread->object;

		// Big Number HUD element
		inst = INSTANCE_Birth2D(model, 0, hudThread);

		// give the Instance to the thread
		hudThread->inst = inst;

		createdModelID = model->id;

		// The Adventure HUD keeps one shared pointer for each CTR letter and
		// token, and only that instance is ever animated, so it starts hidden
		// and is revealed by the pickup fly-in or by the end-of-race award.
		if ((u32)(createdModelID - STATIC_C) < UI_INSTANCE_CTR_LETTER_COUNT || createdModelID == STATIC_TOKEN)
		{
			inst->flags |= HIDE_MODEL;
		}

		if (createdModelID == STATIC_TOKEN)
		{
			inst->scale.x = 0;
			inst->scale.y = 0;
			inst->scale.z = 0;
		}

		// bigNum
		if (createdModelID == STATIC_BIG1)
		{
			driver->instBigNum = inst;
		}

		// fruitDisp
		else if (createdModelID == STATIC_FRUITDISP)
		{
			driver->instFruitDisp = inst;
		}

		UI_INSTANCE_LightModel(inst, ui3D, createdModelID);

		// if pushBuffer is not supplied,
		// which means this draws in Player pushBuffer
		if (pushBuffer == 0)
		{
			struct UiElement2D *currUI2D = &hudStruct[hudSlot];

			// A shared model belongs to the whole display rather than to one
			// viewport, so read it from the 1P layout instead of shifting it.
			// Overlays 221 to 223 lay their shared elements out against that
			// layout, which keeps the models in the top half of a split screen.
			if (UI_INSTANCE_IsSharedHudModel(createdModelID) && (gGT->numPlyrCurrGame > 1))
			{
				currUI2D = &data.hudStructPtr[0][hudSlot];
			}

			const int shiftX = createdModelID == STATIC_FRUITDISP ? UI_WumpaHudShift(driver->driverID) : 0;
			UI_INSTANCE_SetScreenPosition(inst, currUI2D->x + shiftX, currUI2D->y, currUI2D->z);
		}

		// if pushBuffer is supplied,
		// for decalMP and fruitDisp
		else
		{
			struct InstDrawPerPlayer *idpp = INST_GETIDPP(inst);
			idpp[0].pushBuffer = (struct PushBuffer *)pushBuffer;

			inst->flags |= PUSHBUFFER_EXISTS;

			inst->matrix.t[0] = 0;
			inst->matrix.t[1] = 0;
			inst->matrix.t[2] = UI_INSTANCE_PUSHBUFFER_Z;
		}

		scale = hudStruct[hudSlot].scale;
		if (UI_INSTANCE_IsSharedHudModel(createdModelID) && (gGT->numPlyrCurrGame > 1))
		{
			// Same as the position above: the 1P layout carries the display scale,
			// which is the size these elements are authored at.
			scale = data.hudStructPtr[0][hudSlot].scale;
		}

		UI_INSTANCE_Orient(inst, ui3D, scale, rotateToHud);
		if ((createdModelID == STATIC_BIG1) && (gGT->numPlyrCurrGame > 2))
		{
			ui3D->scale = UI_INSTANCE_3P4P_BIG_NUM_SCALE;
		}
		if (createdModelID == STATIC_BIG1 && gGT->numPlyrCurrGame + gGT->numBotsNextGame >= 10)
		{
			UI_INSTANCE_BirthRankTens(inst);
		}

		// next thread
		driverThread = driverThread->siblingThread;

		hudStruct += UI_HUD_SLOT_COUNT;

		// A shared model is one element for the whole display, so keep one
		// instance instead of one per viewport; the overlays hold a single
		// pointer to it and the spare ones would sit on the other half of a
		// split screen. Do not create duplicates for player 2.
		if (UI_INSTANCE_IsSharedHudModel(createdModelID))
		{
			break;
		}
	}

	return inst;
}

int UI_RelicHudShift(void)
{
	// The shared 1P weapon and Wumpa slots would cover the time crate counter.
	enum { RELIC_ITEM_HUD_SHIFT_X = 40 };
	const struct GameTracker *gGT = sdata->gGT;
	const bool shifted = (gGT->gameMode1 & RELIC_RACE) != 0 && gGT->numPlyrCurrGame == 1;
	return shifted ? Widescreen_ScaleWidth(RELIC_ITEM_HUD_SHIFT_X) : 0;
}

int UI_WumpaHudShift(int driverID)
{
	// The shared crystal counter sits right after the 1P Wumpa count, and on top
	// of P1's slot in a split screen.
	enum
	{
		CRYSTAL_WUMPA_HUD_SHIFT_X = -4,
		CRYSTAL_2P_FIRST_WUMPA_SHIFT_X = -120,
	};
	const struct GameTracker *gGT = sdata->gGT;
	if ((gGT->gameMode1 & CRYSTAL_CHALLENGE) != 0)
	{
		if (gGT->numPlyrCurrGame == 1)
		{
			return Widescreen_ScaleWidth(CRYSTAL_WUMPA_HUD_SHIFT_X);
		}
		return gGT->numPlyrCurrGame == 2 && driverID == 0 ? CRYSTAL_2P_FIRST_WUMPA_SHIFT_X : 0;
	}
	return UI_RelicHudShift();
}

void UI_INSTANCE_InitAll(void)
{
	struct GameTracker *gGT;
	struct Instance *token;
	u32 gameMode1;
	u32 relicType;
	u32 relicTime;
	int i;

	gGT = sdata->gGT;
	sdata->menuReadyToPass &= ~UI_INSTANCE_MENU_READY_SHOW_MENU;
	gGT->renderFlags |= RENDER_FLAG_SPLIT_SCREEN_LINES;

	gameMode1 = gGT->gameMode1;

	// used for multiplayer wumpa
	sdata->ptrPushBufferUI = (int)NULL;
	if ((gGT->numPlyrCurrGame >= 2) && !sdata->fullDetailSplitScreenLevel)
	{
		sdata->ptrPushBufferUI = (int)&sdata->pushBuffer_DecalMP;
	}

	sdata->pushBuffer_DecalMP.matrix_ViewProj = gGT->pushBuffer_UI.matrix_ViewProj;
	sdata->pushBuffer_DecalMP.pos = gGT->pushBuffer_UI.pos;
	sdata->pushBuffer_DecalMP.rect = gGT->pushBuffer_UI.rect;
	sdata->pushBuffer_DecalMP.ptrOT = gGT->pushBuffer_UI.ptrOT;
	sdata->pushBuffer_DecalMP.distanceToScreen_PREV = gGT->pushBuffer_UI.distanceToScreen_PREV;

	// If you're in Crystal Challenge
	if ((gameMode1 & CRYSTAL_CHALLENGE) != 0)
	{
		sdata->ptrMenuCrystal = UI_INSTANCE_BirthWithThread(STATIC_CRYSTAL, (int)UI_ThTick_Reward, UI_HUD_SLOT_CRYSTAL, 0, 0, (int)rdata.s_crystal1);
		sdata->ptrHudCrystal = UI_INSTANCE_BirthWithThread(STATIC_CRYSTAL, (int)UI_ThTick_Reward, UI_HUD_SLOT_CRYSTAL, 0, 0, (int)rdata.s_crystal1);

		// Make a token
		sdata->ptrToken = UI_INSTANCE_BirthWithThread(STATIC_TOKEN, (int)UI_ThTick_Reward, UI_HUD_SLOT_TOKEN_OR_CTR, 0, 0, (int)sdata->s_token);

		// make Crystal invisible
		// NOTE(aalhendi): Menu-storage can carry CRYSTAL_CHALLENGE into tracks
		// that did not publish crystal HUD models.
		if (sdata->ptrHudCrystal != NULL)
		{
			sdata->ptrHudCrystal->flags |= HIDE_MODEL;
		}

		// make copy of Token pointer
		token = sdata->ptrToken;

		if (token == NULL)
		{
			return;
		}

		// set Token scale (x, y, z) to zero
		token->scale.x = 0;
		token->scale.y = 0;
		token->scale.z = 0;

		// make Token invisible
		token->flags |= HIDE_MODEL;
		return;
	}

	// If you're in Adventure Arena
	if ((gameMode1 & ADVENTURE_ARENA) != 0)
	{
		if (AdventureSession_IsCustom())
		{
			UI_AdventureCounters_Birth();
		}
		else
		{
			// is ignoring the return value of these calls intentional?
			UI_INSTANCE_BirthWithThread(STATIC_RELIC, (int)UI_ThTick_Reward, UI_HUD_SLOT_RELIC, 1, 0, (int)sdata->s_relic1);
			UI_INSTANCE_BirthWithThread(STATIC_KEY, (int)UI_ThTick_Reward, UI_HUD_SLOT_KEY, 1, 0, (int)sdata->s_key1);
			UI_INSTANCE_BirthWithThread(STATIC_TROPHY, (int)UI_ThTick_Reward, UI_HUD_SLOT_TROPHY, 0, 0, (int)sdata->s_trophy1);
		}

		GAMEPROG_AdvPercent(&sdata->advProgress);

		return;
	}

	if ((gameMode1 & (RELIC_RACE | ADVENTURE_ARENA | TIME_TRIAL)) != 0)
	{
		for (i = 0; i < UI_INSTANCE_DRIVER_COUNT; i++)
		{
			// NOTE(aalhendi): PSX low-memory reads are non-fatal for unused driver slots.
			if (gGT->drivers[i] == NULL)
			{
				data.rankIconsCurr[i] = 0;
			}
			else
			{
				data.rankIconsCurr[i] = gGT->drivers[i]->driverRank;
			}

			// if more than 1 screen
			if (1 < gGT->numPlyrCurrGame)
			{
				data.rankIconsTransitionTimer[i] = UI_INSTANCE_RANK_TRANSITION_FRAMES;
			}
		}

		// If you're not in a Relic Race
		if ((gameMode1 & RELIC_RACE) == 0)
		{
			return;
		}

		// The rest of this block only happens in Relic Mode
		sdata->ptrRelic = UI_INSTANCE_BirthWithThread(STATIC_RELIC, (int)UI_ThTick_Reward, UI_HUD_SLOT_RELIC, 1, 0, (int)sdata->s_relic1);
		sdata->ptrTimebox1 = UI_INSTANCE_BirthWithThread(STATIC_TIME_CRATE_01, (int)UI_ThTick_CountPickup, UI_HUD_SLOT_TIMEBOX, 1, 0, (int)rdata.s_timebox1);

		// if instance
		if (sdata->ptrRelic != 0)
		{
			// set scale to zero
			sdata->ptrRelic->scale.z = 0;
			sdata->ptrRelic->scale.y = 0;
			sdata->ptrRelic->scale.x = 0;
		}

		// Get Relic Time for next target
		if ((gameMode1 & ADVENTURE_MODE) == 0)
		{
			relicType = 0;
		}
		else
		{
			relicType = AdventureSession_RelicNext(AdventureSession_PadOfLevel(gGT->levelID));
		}

		// get relic time on this track, for this relic type (sapphire, gold, platinum)
		relicTime = GAMEPROG_RelicTargetTime(gGT->levelID, relicType);

		// store globally for HUD to access later
		sdata->relicTime_1min = relicTime / UI_INSTANCE_RELIC_TIME_UNITS_PER_MINUTE;
		sdata->relicTime_10sec = (relicTime / UI_INSTANCE_RELIC_TIME_UNITS_PER_10_SECONDS) % UI_INSTANCE_SECONDS_TENS_DIGIT_BASE;
		sdata->relicTime_1sec = (relicTime / UI_INSTANCE_RELIC_TIME_UNITS_PER_SECOND) % UI_INSTANCE_DECIMAL_DIGIT_BASE;
		sdata->relicTime_10ms = (relicTime / UI_INSTANCE_RELIC_TIME_UNITS_PER_TENTH_SECOND) % UI_INSTANCE_DECIMAL_DIGIT_BASE;
		sdata->relicTime_1ms = ((relicTime * UI_INSTANCE_RELIC_HUNDREDTH_SCALE) / UI_INSTANCE_RELIC_TIME_UNITS_PER_SECOND) % UI_INSTANCE_DECIMAL_DIGIT_BASE;

		return;
	}

	sdata->ptrFruitDisp = (int)UI_INSTANCE_BirthWithThread(STATIC_FRUITDISP, (int)UI_ThTick_CountPickup, UI_HUD_SLOT_FRUIT_MODEL, 1, sdata->ptrPushBufferUI,
	                                                       (int)rdata.s_fruitdisp);

	// Every racing viewport uses the same 3D rank-number model.
	if ((gameMode1 & BATTLE_MODE) == 0)
	{
		UI_INSTANCE_BirthWithThread(STATIC_BIG1, (int)UI_ThTick_big1, UI_HUD_SLOT_BIG1, 0, 0, (int)sdata->s_big1);
	}

	// If you're not in Token Race
	if ((gGT->gameMode2 & TOKEN_RACE) == 0)
	{
		return;
	}

	sdata->ptrHudC = UI_INSTANCE_BirthWithThread(STATIC_C, (int)UI_ThTick_CtrLetters, UI_HUD_SLOT_TOKEN_OR_CTR, 0, 0, (int)sdata->s_hudc);
	sdata->ptrHudT = UI_INSTANCE_BirthWithThread(STATIC_T, (int)UI_ThTick_CtrLetters, UI_HUD_SLOT_TOKEN_OR_CTR, 0, 0, (int)sdata->s_hudt);
	sdata->ptrHudR = UI_INSTANCE_BirthWithThread(STATIC_R, (int)UI_ThTick_CtrLetters, UI_HUD_SLOT_TOKEN_OR_CTR, 0, 0, (int)sdata->s_hudr);

	// Make a token
	sdata->ptrToken = UI_INSTANCE_BirthWithThread(STATIC_TOKEN, (int)UI_ThTick_Reward, UI_HUD_SLOT_TOKEN_OR_CTR, 0, 0, (int)sdata->s_token);

	// NOTE(aalhendi): PSX writes the hidden C/T/R flags through null HUD pointers in Garage; native cannot.
	if (sdata->ptrHudC != NULL)
	{
		sdata->ptrHudC->flags |= HIDE_MODEL;
	}
	if (sdata->ptrHudT != NULL)
	{
		sdata->ptrHudT->flags |= HIDE_MODEL;
	}
	if (sdata->ptrHudR != NULL)
	{
		sdata->ptrHudR->flags |= HIDE_MODEL;
	}

	// make copy of Token pointer
	token = sdata->ptrToken;

	// set Token scale (x, y, z) to zero
	token->scale.x = 0;
	token->scale.y = 0;
	token->scale.z = 0;

	// make Token invisible
	token->flags |= HIDE_MODEL;
	return;
}
