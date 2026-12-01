#ifndef CTR_PSX_SDK_CD_BIOS_INTERNAL_H
#define CTR_PSX_SDK_CD_BIOS_INTERNAL_H

#include <common.h>

extern CdlCB CD_cbsync;
extern CdlCB CD_cbready;
extern s32 CD_debug;
extern u32 CD_status;
extern u32 CD_status1;
extern u32 CD_nopen;
extern CdlLOC CD_pos;
extern u8 CD_mode;
extern u8 CD_com;

extern const char *psxCdComStr[32];
extern const char *psxCdIntStr[8];
extern s32 psxCdCmdInfo[4][32];

extern volatile u8 *psxCdReg0;
extern volatile u8 *psxCdReg1;
extern volatile u8 *psxCdReg2;
extern volatile u8 *psxCdReg3;
extern volatile u32 *CD_resetWordReg;
extern volatile u8 CD_controllerState[3];
extern const void *const psxCdDebugAddrs[];
extern volatile u32 *psxCdDmaChcr;
extern s32 psxCdCmdNeedsLoc[32];

extern const char psxCdTimeoutPrefix[16];
extern const char psxCdTimeoutFmt[28];

extern u8 psxCdSyncResult[8];
extern u8 psxCdReadyResult[8];
extern u8 psxCdDataEndResult[8];
extern s32 psxCdAlarmVSync;
extern s32 psxCdAlarmCount;
extern const char *psxCdAlarmTag;

extern int CD_ResetController(void);
extern int CheckCallback(void);
extern int puts(const char *s);
extern void *InterruptCallback(s32 irq, void *func);
extern void CD_InterruptHandler(void);

extern s32 psxCdBiosIntr(void);
extern s32 CD_sync(s32 mode, u8 *result);
extern int CD_ReadyController(int mode, u8 *result);
extern s32 CD_cw(s32 com, u8 *param, u8 *result, s32 noblock);
extern s32 CD_init(void);
extern s32 CD_datasync(s32 mode);

#endif
