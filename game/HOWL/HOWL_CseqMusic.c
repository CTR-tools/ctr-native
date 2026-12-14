#include <common.h>
extern struct CseqHeader *ptrCseqHeader CTR_PSX_MATCH_SECTION(".bss");

u16 noteFrequency[0x6C] = {0x0080, 0x0087, 0x008F, 0x0098, 0x00A1, 0x00AA, 0x00B5, 0x00BF, 0x00CB, 0x00D7, 0x00E4, 0x00F1, 0x0100, 0x010F, 0x011F, 0x0130,
                           0x0142, 0x0155, 0x016A, 0x017F, 0x0196, 0x01AE, 0x01C8, 0x01E3, 0x0200, 0x021E, 0x023E, 0x0260, 0x0285, 0x02AB, 0x02D4, 0x02FF,
                           0x032C, 0x035D, 0x0390, 0x03C6, 0x0400, 0x043C, 0x047D, 0x04C1, 0x050A, 0x0556, 0x05A8, 0x05FE, 0x0659, 0x06BA, 0x0720, 0x078D,
                           0x0800, 0x0879, 0x08FA, 0x0983, 0x0A14, 0x0AAD, 0x0B50, 0x0BFC, 0x0CB2, 0x0D74, 0x0E41, 0x0F1A, 0x1000, 0x10F3, 0x11F5, 0x1306,
                           0x1428, 0x155B, 0x16A0, 0x17F9, 0x1965, 0x1AE8, 0x1C82, 0x1E34, 0x2000, 0x21E7, 0x23EB, 0x260D, 0x2851, 0x2AB7, 0x2D41, 0x2FF2,
                           0x32CB, 0x35D1, 0x3904, 0x3C68, 0x4000, 0x43CE, 0x47D6, 0x4C1B, 0x50A2, 0x556E, 0x5A82, 0x5FE4, 0x6597, 0x6BA2, 0x7208, 0x78D0,
                           0x8000, 0x879C, 0x8FAC, 0x9837, 0xA145, 0xAADC, 0xB504, 0xBFC8, 0xCB2F, 0xD744, 0xE411, 0xF1A1};
u16 distortConst_Music[0x40] = {0x0000, 0x03B2, 0x0766, 0x0B1A, 0x0ED0, 0x1286, 0x163D, 0x19F5, 0x1DAE, 0x2168, 0x2522, 0x28DD, 0x2C9A, 0x3057, 0x3415, 0x37D4,
                                0x3B93, 0x3F54, 0x4315, 0x46D8, 0x4A9B, 0x4E5F, 0x5224, 0x55EA, 0x59B0, 0x5D78, 0x6140, 0x650A, 0x68D4, 0x6C9F, 0x706B, 0x7437,
                                0x7805, 0x7BD4, 0x7FA3, 0x8373, 0x8745, 0x8B17, 0x8EEA, 0x92BD, 0x9692, 0x9A68, 0x9E3E, 0xA216, 0xA5EE, 0xA9C7, 0xADA1, 0xB17C,
                                0xB558, 0xB935, 0xBD12, 0xC0F1, 0xC4D0, 0xC8B0, 0xCC92, 0xD074, 0xD457, 0xD83B, 0xDC1F, 0xE005, 0xE3EC, 0xE7D3, 0xEBBC, 0xEFA5};

int CseqMusic_Start(u16 songID, s32 deltaBPM, struct SongSet *songSet, int songSetActiveBits, b32 boolLoopAtEnd)
{
	int i;
	int started = 0;
	struct Song *song;

	if (boolAudioEnabled == 0)
	{
		return started;
	}
	if (ptrCseqHeader == 0)
	{
		return started;
	}

	if (ptrCseqHeader->numSongs <= songID)
	{
		return started;
	}

	Smart_EnterCriticalSection();

	for (i = 0; i < 2; i++)
	{
		song = &songPool[i];

		// if pool is free
		if ((song->flags & 1) == 0)
		{
			// start song in this pool
			SongPool_Start(song, songID, deltaBPM, boolLoopAtEnd, songSet, songSetActiveBits);
			started = 1;
			break;
		}
	}

	Smart_ExitCriticalSection();
	return started;
}

// pause all songs
void CseqMusic_Pause()
{
	int i;
	struct Song *song;

	if (boolAudioEnabled == 0)
	{
		return;
	}
	if (ptrCseqHeader == 0)
	{
		return;
	}

	Smart_EnterCriticalSection();

	for (i = 0; i < 2; i++)
	{
		song = &songPool[i];

		// if pool is taken
		if ((song->flags & 1) != 0)
		{
			// pause song
			song->flags |= 2;
		}
	}

	Smart_ExitCriticalSection();
}

// resume all songs
void CseqMusic_Resume()
{
	int i;
	struct Song *song;

	if (boolAudioEnabled == 0)
	{
		return;
	}
	if (ptrCseqHeader == 0)
	{
		return;
	}

	Smart_EnterCriticalSection();

	for (i = 0; i < 2; i++)
	{
		song = &songPool[i];

		// if pool is taken
		if ((song->flags & 1) != 0)
		{
			// unpause song
			song->flags &= ~(2);
		}
	}

	Smart_ExitCriticalSection();
}

void CseqMusic_ChangeVolume(u16 songID, int newVol, int newStep)
{
	struct Song *song;
	int i;
	// NOTE(aalhendi): These copies preserve the retail argument-save order and registers.
	u16 id = songID;
	register int volume CTR_PSX_REGISTER("$19") = newVol;
	register int step CTR_PSX_REGISTER("$20") = newStep;

	if (boolAudioEnabled == 0)
	{
		return;
	}
	if (ptrCseqHeader == 0)
	{
		return;
	}
	if (ptrCseqHeader->numSongs <= id)
	{
		return;
	}

	Smart_EnterCriticalSection();

	for (i = 0; i < 2; i++)
	{
		song = &songPool[i];

		// if pool is taken
		if (((song->flags & 1) != 0) && (song->id == id))
		{
			SongPool_Volume(song, volume & 0xff, step & 0xff, 0);
		}
	}

	Smart_ExitCriticalSection();
}

void CseqMusic_Restart(u16 songID, int newStep)
{
	int i;
	struct Song *song;
	// NOTE(aalhendi): These copies preserve the retail argument-save order and registers.
	u16 id = songID;
	register int step CTR_PSX_REGISTER("$19") = newStep;

	if (boolAudioEnabled == 0)
	{
		return;
	}
	if (ptrCseqHeader == 0)
	{
		return;
	}
	if (ptrCseqHeader->numSongs <= id)
	{
		return;
	}

	Smart_EnterCriticalSection();

	for (i = 0; i < 2; i++)
	{
		song = &songPool[i];

		// if pool is taken
		if (((song->flags & 1) != 0) && (song->id == id))
		{
			song->flags |= 4;
			SongPool_Volume(song, 0, step & 0xff, 0);
		}
	}

	Smart_ExitCriticalSection();
}

void CseqMusic_ChangeTempo(u16 songID, s32 deltaBPM)
{
	int i;
	struct Song *song;
	// NOTE(aalhendi): These copies preserve the retail argument-save order and registers.
	u16 id = songID;
	register s32 tempoDelta CTR_PSX_REGISTER("$19") = deltaBPM;

	if (boolAudioEnabled == 0)
	{
		return;
	}
	if (ptrCseqHeader == 0)
	{
		return;
	}
	if (ptrCseqHeader->numSongs <= id)
	{
		return;
	}

	Smart_EnterCriticalSection();

	for (i = 0; i < 2; i++)
	{
		song = &songPool[i];

		// if pool is taken
		if (((song->flags & 1) != 0) && (song->id == id))
		{
			SongPool_ChangeTempo(song, tempoDelta);
		}
	}

	Smart_ExitCriticalSection();
}

void CseqMusic_AdvHubSwap(u16 songID, struct SongSet *songSet, int songSetActiveBits)
{
	struct Song *song;
	int i;

	if (boolAudioEnabled == 0)
	{
		return;
	}
	if (ptrCseqHeader == 0)
	{
		return;
	}
	if (ptrCseqHeader->numSongs <= songID)
	{
		return;
	}

	Smart_EnterCriticalSection();

	for (i = 0; i < 2; i++)
	{
		song = &songPool[i];

		// if song is playing
		if (song->flags & 1)
		{
			if (song->id == songID)
			{
				SongPool_AdvHub2(song, songSet, songSetActiveBits);
			}
		}
	}

	Smart_ExitCriticalSection();
}

void CseqMusic_Stop(u16 songID)
{
	int i;
	struct Song *song;

	if (boolAudioEnabled == 0)
	{
		return;
	}
	if (ptrCseqHeader == 0)
	{
		return;
	}
	if (ptrCseqHeader->numSongs <= songID)
	{
		return;
	}

	Smart_EnterCriticalSection();

	for (i = 0; i < 2; i++)
	{
		song = &songPool[i];

		// if pool is taken
		if (((song->flags & 1) != 0) && (song->id == songID))
		{
			SongPool_StopAllCseq(song);
		}
	}

	Smart_ExitCriticalSection();
}

void CseqMusic_StopAll()
{
	int i;
	struct Song *song;

	if (boolAudioEnabled == 0)
	{
		return;
	}
	if (ptrCseqHeader == 0)
	{
		return;
	}

	Smart_EnterCriticalSection();

	for (i = 0; i < 2; i++)
	{
		song = &songPool[i];

		// if pool is taken
		if ((song->flags & 1) != 0)
		{
			SongPool_StopAllCseq(song);
		}
	}

	Smart_ExitCriticalSection();
}
