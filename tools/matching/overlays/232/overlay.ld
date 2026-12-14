OUTPUT_ARCH(mips)

SECTIONS
{
	.overlay __overlay_load_address : SUBALIGN(2)
	{
		LONG(__overlay_id)
		*AH_WarpPad.o(.rodata .rodata.*)
		. = ALIGN(4);
		*AH_Garage.o(.rodata .rodata.*)
		. = ALIGN(4);
		*AH_SaveObj.o(.rodata .rodata.*)
		. = ALIGN(4);
		*AH_Door.o(.rodata .rodata.*)
		. = ALIGN(4);
		*AH_Map.o(.rodata .rodata.*)
		*AH_Pause.o(.rodata .rodata.*)
		. = ALIGN(4);
		*AH_MaskHint.o(.rodata .rodata.*)
		*(.rodata)
		*(.AH_WarpPad_GetSpawnPosRot)
		*(.AH_WarpPad_AllWarppadNum)
		*(.AH_WarpPad_MenuProc)
		*(.AH_WarpPad_SpinRewards)
		*(.AH_WarpPad_ThTick)
		*(.AH_WarpPad_ThDestroy)
		*(.AH_WarpPad_LInB)
		*(.AH_Garage_ThDestroy)
		*(.AH_Garage_Open)
		*(.AH_Garage_ThTick)
		*(.AH_Garage_LInB)
		*(.AH_SaveObj_ThDestroy)
		*(.AH_SaveObj_ThTick)
		*(.AH_SaveObj_LInB)
		*(.AH_Door_ThDestroy)
		*(.AH_Door_ThTick)
		*(.AH_Door_LInB)
		*(.AH_Map_LoadSave_Prim)
		*(.AH_Map_LoadSave_Full)
		*(.AH_Map_HubArrow)
		*(.AH_Map_HubArrowOuter)
		*(.AH_Map_HubItems)
		*(.AH_Map_Warppads)
		*(.AH_Map_Main)
		*(.AH_Pause_Destroy)
		*(.AH_Pause_Draw)
		*(.AH_Pause_Update)
		*(.AH_HintMenu_FiveArrows)
		*(.AH_HintMenu_MaskPosRot)
		*(.AH_HintMenu_MenuProc)
		*(.AH_MaskHint_Start)
		*(.AH_MaskHint_boolCanSpawn)
		*(.AH_MaskHint_SetAnim)
		*(.AH_MaskHint_SpawnParticles)
		*(.AH_MaskHint_LerpVol)
		*(.AH_MaskHint_Update)
		*(.AH_Sign_LInB)
		*(.AH_*)
		. = ALIGN(4);
		*(.text)
		*(.data.ah_lightDirGem)
		. = ALIGN(4);
		*(.data.ah_lightDirRelic)
		. = ALIGN(4);
		*(.data.ah_lightDirToken)
		. = ALIGN(4);
		*(.data.ah_rowsTokenRelic)
		. = ALIGN(4);
		*(.data.ah_menuTokenRelic)
		*(.data.ah_keysNeededByHub)
		*(.data.ah_warpNearestLevelID)
		*(.data.ah_battleCrystalEventTime)
		*(.data.ah_saveObjCameraOffset)
		. = ALIGN(4);
		*(.data.ah_loadSavePrimOffset)
		*(.data.ah_hubArrowPrimOffset)
		*(.data.ah_hubItems_hub1)
		*(.data.ah_hubItems_hub2)
		*(.data.ah_hubItems_hub3)
		*(.data.ah_hubItems_hub4)
		*(.data.ah_hubItems_hub5)
		*(.data.ah_hubItemsXY_ptrArray)
		*(.data.ah_hubArrowInnerOffset)
		*(.data.ah_hubArrowOuterOffset)
		*(.data.ah_loadSavePos)
		*(.data.ah_loadSave_col)
		*(.data.ah_hubArrowPos)
		*(.data.ah_hubArrowColors)
		*(.data.ah_advPausePages)
		*(.data.ah_advPauseInst)
		*(.data.ah_menuHintMenu)
		*(.data.ah_fiveArrowPos)
		*(.data.ah_fiveArrowColors)
		*(.data.ah_maskPos)
		. = ALIGN(4);
		*(.data.ah_maskRot)
		. = ALIGN(4);
		*(.data.ah_maskScale)
		*(.bss.ah_maskCooldown)
		*(.data.ah_maskOffsetPos)
		. = ALIGN(4);
		*(.data.ah_maskOffsetRot)
		. = ALIGN(4);
		*(.data.ah_maskHintPositions)
		*(.data.ah_maskHintRotations)
		*(.bss.ah_maskFrameCurr)
		*(.data.ah_emSet_maskSpawn)
		*(.data.ah_emSet_maskLeave)
		*(.data.ah_maskAudioTargetVolume)
		*(.data.ah_hintMenuLngIndex)
		*(.data.ah_eyePos)
		. = ALIGN(4);
		*(.data.ah_lookAtPos)
		. = ALIGN(4);
		*(.bss.ah_colorQuad)
		*(.bss.ah_colorTri)
		*(.bss.ah_pausePageDir)
		*(.bss.ah_pausePageTimer)
		*(.bss.ah_pausePagePrev)
		*(.bss.ah_pausePageCurr)
		*(.bss.ah_pausePageDir_dup)
		. = ALIGN(4);
		*(.bss.ah_maskHintID)
		. = ALIGN(4);
		*(.bss.ah_maskAngle)
		*(.bss.ah_maskCamPosStart)
		. = ALIGN(4);
		*(.bss.ah_maskCamRotStart)
		. = ALIGN(4);
		*(.bss.ah_maskWarppadDelayFrames)
		. = ALIGN(4);
		*(.bss.ah_maskWarppadBoolInterrupt)
		. = ALIGN(4);
		*(.bss.ah_ptrPauseObject)
		*(.bss.ah_pauseObject)
		*(.bss.ah_hintMenu_boolViewHint)
		. = ALIGN(4);
		*(.bss.ah_hintMenu_scrollIndex)
		. = ALIGN(4);
		*(.bss.ah_audioBackup)
		*(.bss.ah_maskSpawnFrame)
		*(.bss.ah_mapPriorityArrowDrawn)
		. = ALIGN(4);
		*(.data)
		*(.sdata)
	}

	/DISCARD/ :
	{
		*(.bss) *(.sbss) *(COMMON)
		*(.reginfo) *(.MIPS.abiflags) *(.pdr)
		*(.gnu.attributes) *(.comment)
	}
}
