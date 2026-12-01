#ifndef CTR_MENU_MODEL_PREVIEW_C
#define CTR_MENU_MODEL_PREVIEW_C

// Presentation only: both character selection and content management supply
// their resolved model, position and rotation. This helper owns viewport setup.
static void MenuModelPreview_Present(int player, const RECT *window, struct Model *model, int baseID,
                                     const SVec3 *position, const SVec3 *rotation, int projection, bool visible)
{
	struct GameTracker *gGT = sdata->gGT;
	struct PushBuffer *pb = &gGT->pushBuffer[player];
	struct Driver *driver = gGT->drivers[player];
	struct Instance *inst = driver->instSelf;
	if (visible) { gGT->renderFlags |= RENDER_FLAG_TIRES; }
	pb->rect = *window;
	pb->distanceToScreen_CURR = pb->distanceToScreen_PREV = projection;
	pb->pos = (SVec3){0};
	pb->rot = (SVec3){0};
	gGT->cameraDC[player].cameraMode = CAMERA_MODE_FREECAM;
	for (size_t i = 0; i < len(gGT->pushBuffer); i++)
	{
		inst->idpp[i].pushBuffer = (int)i == player ? pb : NULL;
	}
	inst->flags = visible && model != NULL ? inst->flags & ~HIDE_MODEL : inst->flags | HIDE_MODEL;
	inst->matrix.t[0] = position->x;
	inst->matrix.t[1] = position->y;
	inst->matrix.t[2] = position->z;
	if (baseID >= 0 && baseID < GAME_CHARACTER_COUNT) { VehBirth_SetWheelSizeForCharacter(driver, baseID); }
	inst->animIndex = 0;
	inst->model = model;
	inst->animFrame = (s16)VehFrameInst_GetRestFrame(inst);
	ConvertRotToMatrix(&inst->matrix, (SVec3 *)rotation);
}

static void MenuModelPreview_DrawFrame(const RECT *window, const Color *color)
{
	RECT frame = *window;
	u32 *ot = sdata->gGT->backBuffer->otMem.uiOT;
	RECTMENU_DrawOuterRect_HighLevel(&frame, color, 0, ot);
	RECTMENU_DrawInnerRect(&frame, 9, &ot[3]);
}

static void MenuModelPreview_DrawBackground(int player, const RECT *window)
{
	RECT viewport = {0, 0, window->w, window->h};
	struct GameTracker *gGT = sdata->gGT;
	RECTMENU_DrawRwdBlueRect(&viewport, &MM_CHARACTER_SELECT_BLUE_RECT_COLORS[0],
	                         &gGT->pushBuffer[player].ptrOT[0x3ff], &gGT->backBuffer->primMem);
}

#endif
