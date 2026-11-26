#include <ctr_compiler.h>
#include <macros.h>

// NOTE(aalhendi): Retail PsyQ 4.4 libcd, libgpu, libetc, CRT, and libpress
// initialized data blocks across 0x8008ac82..0x8008c344. Retail code and
// read-only string pointers resolve through linker symbols; 0x1f80xxxx
// addresses are PlayStation hardware MMIO registers.
extern const char psxGpuSysIdStr[];
extern const char psxIntrIdStr[];
extern const u8 BOTS_SetGlobalNavData[];
extern const u8 psxExeDataStart[];
extern const u8 psxExeBssStart[];
extern s32 printf(const char *fmt, ...);

extern void psxGpuSysFn0(void);
extern void psxGpuSysFn1(void);
extern void psxGpuSysAddQue(void);
extern void psxGpuSysFn3(void);
extern void psxGpuSysCwc(void);
extern void psxGpuSysFn5(void);
extern void psxGpuSysOtc(void);
extern void psxGpuSysStore(void);
extern void psxGpuSysLoad(void);
extern void psxGpuSysFn9(void);
extern void psxGpuSysFn10(void);
extern void psxGpuSysClearOTagR(void);
extern void psxGpuSysFn12(void);
extern void psxGpuSysReset(void);
extern void psxGpuSysSync(void);

extern void psxIntrDmaCb(void);
extern void psxIntrIrqCb(void);
extern void psxIntrResetCb(void);
extern void psxIntrVsyncCb(void);

struct PsxSdkGpuEtcData
{
	u32 cdDataMode;
	u32 cdDataPad[3];
	u32 gpuInitFlag;
	u32 gpuInitPad[2];
	u32 gpuLibTag[2];
	const void *gpuJtbTable[16];
	const void *const *gpuJtb;
	s32 (*gpuPrintf)(const char *fmt, ...);
	u32 gpuEnv[32];
	u32 gpuVramDims[6];
	u32 gpuMovePrim[5];
	u32 gpuOtTail[5];
	u32 gpuOtHead[4];
	u32 gpuDispTimings[13];
	volatile u32 *gpuMmioRegs[9];
	u32 gpuMmioPad[10];
	u32 vsyncLibTag[2];
	volatile u32 *vsyncGpuStat;
	volatile u32 *vsyncRCnt1;
	u32 vsyncPad0[4];
	volatile u32 *vsyncIntReg;
	u32 vsyncPad1[3];
	u32 cdReadState[16];
	char copyright[88];
	u8 intrStack[4200];
	const void *callbackDispatchTable[8];
	const void *const *callbackDispatch;
	volatile u32 *intrMmioRegs[3];
	u32 intrPad[11];
	const u8 *crtTextStart;
	u32 crtTextSize;
	const u8 *crtDataStart;
	u32 crtDataSize;
	const u8 *crtBssStart;
	u32 crtBssSize;
	volatile u32 *dmaGpuMmioRegs[5];
	u32 dmaGpuPad[3];
	volatile u32 *intReg;
	volatile u32 *rcntRegs;
	u32 rcntIrqMasks[4];
	u32 rcntPad[2];
};

struct PsxSdkStreamPressData
{
	u32 streamPad0[3];
	u32 streamLibTag[2];
	u32 streamPad1[6];
	volatile u32 *streamMmioRegs[18];
	u32 streamPad2[2];
	volatile u32 *streamCdRegs[4];
	u32 mdecQuantCmd;
	u8 mdecQuantLuma[64];
	u8 mdecQuantChroma[64];
	u32 mdecIdctCmd;
	u16 mdecIdctMatrix[64];
	u32 pressLibTag[2];
	volatile u32 *pressMmioRegs[15];
	u32 pressPad0;
	u32 pressMask;
	u32 pressPad1[11];
	volatile u32 *cdStreamRegCopies[7][4];
	u32 spuLibTag[2];
	u32 spuEvDma;
	u32 spuKeyStat;
};

#define PSX_MDEC_QUANT_VALUES                                                                                                           \
	{                                                                                                                                   \
	    2,  16, 16, 19, 16, 19, 22, 22, 22, 22, 22, 22, 26, 24, 26, 27, 27, 27, 26, 26, 26, 26, 27, 27, 27, 29, 29, 29, 34, 34, 34, 29, \
	    29, 29, 27, 27, 29, 29, 32, 32, 34, 34, 37, 38, 37, 35, 35, 34, 35, 38, 38, 40, 40, 40, 48, 48, 46, 46, 56, 56, 58, 69, 69, 83, \
	}

#define PSX_CD_MMIO_TUPLE {(volatile u32 *)0x1f801800u, (volatile u32 *)0x1f801801u, (volatile u32 *)0x1f801802u, (volatile u32 *)0x1f801803u}

u16 psxSdkRatanTailPad CTR_PSX_MATCH_SECTION(".data.psx_sdk_ratan_pad") = 0;

u32 psxSdkCdControlFlags[35] CTR_PSX_MATCH_SECTION(".data.psx_sdk_cd_control") = {
    0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0,
};

struct PsxSdkGpuEtcData psxSdkGpuEtcData CTR_PSX_MATCH_SECTION(".data.psx_sdk_gpu_etc") = {
    0,
    {0, 0, 0},
    0xffffffffu,
    {0, 0},
    {0x00077350u, 0x00440000u},
    {
        (const void *)psxGpuSysIdStr,
        (const void *)psxGpuSysFn0,
        (const void *)psxGpuSysFn1,
        (const void *)psxGpuSysAddQue,
        (const void *)psxGpuSysFn3,
        (const void *)psxGpuSysCwc,
        (const void *)psxGpuSysFn5,
        (const void *)psxGpuSysOtc,
        (const void *)psxGpuSysStore,
        (const void *)psxGpuSysLoad,
        (const void *)psxGpuSysFn9,
        (const void *)psxGpuSysFn10,
        (const void *)psxGpuSysClearOTagR,
        (const void *)psxGpuSysFn12,
        (const void *)psxGpuSysReset,
        (const void *)psxGpuSysSync,
    },
    psxSdkGpuEtcData.gpuJtbTable,
    printf,
    {0},
    {0x400u, 0x400u, 0x400u, 0x200u, 0x200u, 0x400u},
    {0x04ffffffu, 0x80000000u, 0, 0, 0},
    {0x04ffffffu, 0, 0, 0, 0},
    {0, 0x80000000u, 0, 0},
    {
        0x00010002u,
        0x0c4e024eu,
        0x0c580258u,
        0x0c9b021bu,
        0x0c670267u,
        0x0c6c026cu,
        0x0c620262u,
        0x0c700270u,
        0x0cb00230u,
        0x0c7b027bu,
        0x0c800280u,
        0x0507080au,
        0x00000004u,
    },
    {
        (volatile u32 *)0x1f801810u,
        (volatile u32 *)0x1f801814u,
        (volatile u32 *)0x1f8010a0u,
        (volatile u32 *)0x1f8010a4u,
        (volatile u32 *)0x1f8010a8u,
        (volatile u32 *)0x1f8010e0u,
        (volatile u32 *)0x1f8010e4u,
        (volatile u32 *)0x1f8010e8u,
        (volatile u32 *)0x1f8010f0u,
    },
    {0},
    {0x00067350u, 0x00440000u},
    (volatile u32 *)0x1f801814u,
    (volatile u32 *)0x1f801110u,
    {0},
    (volatile u32 *)0x1f801070u,
    {0},
    {0},
    "Library Programs (c) 1993-1997 Sony Computer Entertainment Inc., All Rights Reserved.",
    {0},
    {
        (const void *)psxIntrIdStr,
        NULL,
        (const void *)psxIntrDmaCb,
        (const void *)psxIntrIrqCb,
        (const void *)psxIntrResetCb,
        NULL,
        (const void *)psxIntrVsyncCb,
        (const void *)psxSdkGpuEtcData.intrStack,
    },
    psxSdkGpuEtcData.callbackDispatchTable,
    {
        (volatile u32 *)0x1f801070u,
        (volatile u32 *)0x1f801074u,
        (volatile u32 *)0x1f8010f0u,
    },
    {0},
    BOTS_SetGlobalNavData,
    0x0006e5c0u,
    psxExeDataStart,
    0x0000c5ccu,
    psxExeBssStart,
    0x00011cf4u,
    {
        (volatile u32 *)0x1f8010a0u,
        (volatile u32 *)0x1f8010a4u,
        (volatile u32 *)0x1f8010a8u,
        (volatile u32 *)0x1f801810u,
        (volatile u32 *)0x1f801814u,
    },
    {0},
    (volatile u32 *)0x1f801070u,
    (volatile u32 *)0x1f801100u,
    {0x10u, 0x20u, 0x40u, 0x01u},
    {0},
};

struct PsxSdkStreamPressData psxSdkStreamPressData CTR_PSX_MATCH_SECTION(".data.psx_sdk_stream_press") = {
    {0},
    {0x00037350u, 0x00440000u},
    {0},
    {
        (volatile u32 *)0x1f801800u,
        (volatile u32 *)0x1f801801u,
        (volatile u32 *)0x1f801802u,
        (volatile u32 *)0x1f801803u,
        (volatile u32 *)0x1f801018u,
        (volatile u32 *)0x1f801020u,
        (volatile u32 *)0x1f8010f0u,
        (volatile u32 *)0x1f8010f4u,
        (volatile u32 *)0x1f801098u,
        (volatile u32 *)0x1f801090u,
        (volatile u32 *)0x1f8010a8u,
        (volatile u32 *)0x1f8010a0u,
        (volatile u32 *)0x1f8010b8u,
        (volatile u32 *)0x1f8010b0u,
        (volatile u32 *)0x1f8010d8u,
        (volatile u32 *)0x1f8010d0u,
        (volatile u32 *)0x1f801070u,
        (volatile u32 *)0x1f801074u,
    },
    {0, 0},
    {(volatile u32 *)0x1f801800u, (volatile u32 *)0x1f801801u, (volatile u32 *)0x1f801802u, (volatile u32 *)0x1f801803u},
    0x40000001u,
    PSX_MDEC_QUANT_VALUES,
    PSX_MDEC_QUANT_VALUES,
    0x60000000u,
    {
        0x5a82u, 0x5a82u, 0x5a82u, 0x5a82u, 0x5a82u, 0x5a82u, 0x5a82u, 0x5a82u, 0x7d8au, 0x6a6du, 0x471cu, 0x18f8u, 0xe707u, 0xb8e3u, 0x9592u, 0x8275u,
        0x7641u, 0x30fbu, 0xcf04u, 0x89beu, 0x89beu, 0xcf04u, 0x30fbu, 0x7641u, 0x6a6du, 0xe707u, 0x8275u, 0xb8e3u, 0x471cu, 0x7d8au, 0x18f8u, 0x9592u,
        0x5a82u, 0xa57du, 0xa57du, 0x5a82u, 0x5a82u, 0xa57du, 0xa57du, 0x5a82u, 0x471cu, 0x8275u, 0x18f8u, 0x6a6du, 0x9592u, 0xe707u, 0x7d8au, 0xb8e3u,
        0x30fbu, 0x89beu, 0x7641u, 0xcf04u, 0xcf04u, 0x7641u, 0x89beu, 0x30fbu, 0x18f8u, 0xb8e3u, 0x6a6du, 0x8275u, 0x7d8au, 0x9592u, 0x471cu, 0xe707u,
    },
    {0x000e7350u, 0x00440000u},
    {
        (volatile u32 *)0x1f801080u,
        (volatile u32 *)0x1f801084u,
        (volatile u32 *)0x1f801088u,
        (volatile u32 *)0x1f801090u,
        (volatile u32 *)0x1f801094u,
        (volatile u32 *)0x1f801098u,
        (volatile u32 *)0x1f8010a0u,
        (volatile u32 *)0x1f8010a4u,
        (volatile u32 *)0x1f8010a8u,
        (volatile u32 *)0x1f8010b0u,
        (volatile u32 *)0x1f8010b4u,
        (volatile u32 *)0x1f8010b8u,
        (volatile u32 *)0x1f801820u,
        (volatile u32 *)0x1f801824u,
        (volatile u32 *)0x1f8010f0u,
    },
    0,
    0x00ffffffu,
    {0},
    {
        PSX_CD_MMIO_TUPLE,
        PSX_CD_MMIO_TUPLE,
        PSX_CD_MMIO_TUPLE,
        PSX_CD_MMIO_TUPLE,
        PSX_CD_MMIO_TUPLE,
        PSX_CD_MMIO_TUPLE,
        PSX_CD_MMIO_TUPLE,
    },
    {0x00117350u, 0x00440000u},
    0,
    0,
};
