#include <ctr_compiler.h>
#include <macros.h>

// NOTE(aalhendi): Retail PsyQ 4.4 libspu, libcd, libpad, libetc DMA, and
// trailing .sdata sector-pad initialized data blocks across 0x8008c348..0x8008d800.
// Retail code, data, and read-only string pointers resolve through linker
// symbols; 0x1f80xxxx addresses are PlayStation hardware MMIO registers.
extern const char psxCdStrSync[];
extern const char psxCdStrNop[];
extern const char psxCdStrSetloc[];
extern const char psxCdStrPlay[];
extern const char psxCdStrForward[];
extern const char psxCdStrBackward[];
extern const char psxCdStrReadN[];
extern const char psxCdStrStandby[];
extern const char psxCdStrStop[];
extern const char psxCdStrPause[];
extern const char psxCdStrReset[];
extern const char psxCdStrMute[];
extern const char psxCdStrDemute[];
extern const char psxCdStrSetfilter[];
extern const char psxCdStrSetmode[];
extern const char psxCdStrUnknown[];
extern const char psxCdStrGetlocL[];
extern const char psxCdStrGetlocP[];
extern const char psxCdStrGetTN[];
extern const char psxCdStrGetTD[];
extern const char psxCdStrSeekL[];
extern const char psxCdStrSeekP[];
extern const char psxCdStrReadS[];
extern const char psxCdStrNoIntr[];
extern const char psxCdStrDataReady[];
extern const char psxCdStrComplete[];
extern const char psxCdStrAcknowledge[];
extern const char psxCdStrDataEnd[];
extern const char psxCdStrDiskError[];
extern const char psxCdBiosIdStr[];

extern u8 CD_controllerState[];
extern u8 psxCdBiosWork[];
extern u8 CD_com[];
extern u8 CD_status[];
extern u8 CD_pos[];

extern void psxPadIntrCheck(void);
extern void psxPadIntrHandler(void);
extern void _padComInit(void);
extern void _padComSendCmd(void);
extern void _padComRecvId(void);
extern void _padComRecvHeader(void);
extern void psxPadComRecvData(void);

struct PsxSdkSpuVoiceEnvData
{
	u32 header[4];
	u16 voiceCenterNote[24];
	u32 tail[5];
};

struct PsxSdkSpuDmaRegsData
{
	volatile u32 *dmaRegs[5];
	u32 tsa;
};

struct PsxSdkSpuIrqCdTagData
{
	u32 irqCallback;
	u8 voiceStatus[16];
	u32 dmaState[4];
	u32 cdLibTag[2];
};

struct PsxSdkCdTablesData
{
	u32 reserved0;
	const char *comStr[32];
	const char *intStr[8];
	u32 cmdFlags[128];
};

struct PsxSdkPadReverbDmaData
{
	const void *cdBiosPtrs[6];
	volatile u32 *cdDmaRegs[5];
	u32 cdPad0[12];
	volatile u32 *cdRCnt1Mode;
	u32 cdPad1[2];
	u32 padLibTag[2];
	u32 padCallbacks[21];
	u32 padPortMax;
	u32 padPortSubCount[2];
	u32 padIntrNodeLink;
	const void *padIntrCallbacks[2];
	u32 padIntrNodePad[2];
	volatile u32 *padIntReg;
	volatile u32 *padSioReg0;
	u32 padComStatePad[3];
	const void *padComHandlers[5];
	u32 padStatusPad[5];
	volatile u32 *padSioReg1;
	u32 padTailPad;
	u32 spuRevStartAddr[10];
	u32 spuRevPad0[3];
	u32 spuRevPresets[10][17];
	u32 spuRevPad1;
	volatile u32 *dmaDicr;
	u32 dmaCallbacks[8];
	volatile u32 *dmaMadrBase;
	u32 dmaPad0[2];
	u32 cardPatchConsts[2];
	u32 initPadFlag;
	volatile u32 *cardSioReg;
	volatile u32 *cardIntReg;
	u32 cardPad0;
	volatile u32 *cdRegsTail[4];
	u32 spuMemListMeta[4];
	u8 spuZeroBuf[1024];
};

u32 psxSdkSpuRevState[5] CTR_PSX_MATCH_SECTION(".data.psx_sdk_spu_rev_state") = {0};

struct PsxSdkSpuVoiceEnvData psxSdkSpuVoiceEnv CTR_PSX_MATCH_SECTION(".data.psx_sdk_spu_voice_env") = {
    {0},
    {
        0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u,
        0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u, 0xc000u,
    },
    {0},
};

struct PsxSdkSpuDmaRegsData psxSdkSpuDmaRegs CTR_PSX_MATCH_SECTION(".data.psx_sdk_spu_dma_regs") = {
    {
        (volatile u32 *)0x1f8010c0u,
        (volatile u32 *)0x1f8010c4u,
        (volatile u32 *)0x1f8010c8u,
        (volatile u32 *)0x1f8010f0u,
        (volatile u32 *)0x1f801014u,
    },
    0,
};

u32 psxSdkSpuMemMode[6] CTR_PSX_MATCH_SECTION(".data.psx_sdk_spu_mem_mode") = {
    0, 2, 3, 8, 7, 1,
};

struct PsxSdkSpuIrqCdTagData psxSdkSpuIrqCdTag CTR_PSX_MATCH_SECTION(".data.psx_sdk_spu_irq_cd_tag") = {
    0,
    {7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7},
    {0},
    {0x00047350u, 0x00440000u},
};

struct PsxSdkCdTablesData psxSdkCdTables CTR_PSX_MATCH_SECTION(".data.psx_sdk_cd_tables") = {
    0,
    {
        psxCdStrSync,    psxCdStrNop,     psxCdStrSetloc,  psxCdStrPlay,  psxCdStrForward, psxCdStrBackward,  psxCdStrReadN,   psxCdStrStandby,
        psxCdStrStop,    psxCdStrPause,   psxCdStrReset,   psxCdStrMute,  psxCdStrDemute,  psxCdStrSetfilter, psxCdStrSetmode, psxCdStrUnknown,
        psxCdStrGetlocL, psxCdStrGetlocP, psxCdStrUnknown, psxCdStrGetTN, psxCdStrGetTD,   psxCdStrSeekL,     psxCdStrSeekP,   psxCdStrUnknown,
        psxCdStrUnknown, psxCdStrUnknown, psxCdStrUnknown, psxCdStrReadS, psxCdStrUnknown, psxCdStrUnknown,   psxCdStrUnknown, psxCdStrUnknown,
    },
    {
        psxCdStrNoIntr,
        psxCdStrDataReady,
        psxCdStrComplete,
        psxCdStrAcknowledge,
        psxCdStrDataEnd,
        psxCdStrDiskError,
        psxCdStrUnknown,
        psxCdStrUnknown,
    },
    {
        0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    },
};

volatile u8 *psxSdkCdReg1 CTR_PSX_MATCH_SECTION(".data.psx_sdk_cd_reg1") = (volatile u8 *)0x1f801801u;
volatile u16 *psxSdkCdSpuReg CTR_PSX_MATCH_SECTION(".data.psx_sdk_cd_spu_reg") = (volatile u16 *)0x1f801c00u;
u8 psxSdkCdStatePad CTR_PSX_MATCH_SECTION(".data.psx_sdk_cd_state_pad") = 0;

struct PsxSdkPadReverbDmaData psxSdkPadReverbDma CTR_PSX_MATCH_SECTION(".data.psx_sdk_pad_reverb_dma") = {
    {
        CD_controllerState,
        psxCdBiosWork,
        CD_com,
        CD_status,
        CD_pos,
        psxCdBiosIdStr,
    },
    {
        (volatile u32 *)0x1f801018u,
        (volatile u32 *)0x1f8010f0u,
        (volatile u32 *)0x1f8010b0u,
        (volatile u32 *)0x1f8010b4u,
        (volatile u32 *)0x1f8010b8u,
    },
    {0},
    (volatile u32 *)0x1f801114u,
    {0},
    {0x000c7350u, 0x10460000u},
    {0},
    1u,
    {0xffffffffu, 0xffffffffu},
    0,
    {
        (const void *)psxPadIntrCheck,
        (const void *)psxPadIntrHandler,
    },
    {0},
    (volatile u32 *)0x1f801070u,
    (volatile u32 *)0x1f801040u,
    {0},
    {
        (const void *)_padComInit,
        (const void *)_padComSendCmd,
        (const void *)_padComRecvId,
        (const void *)_padComRecvHeader,
        (const void *)psxPadComRecvData,
    },
    {0},
    (volatile u32 *)0x1f801040u,
    0,
    {0xfffeu, 0xfb28u, 0xfc18u, 0xf6f8u, 0xf204u, 0xea44u, 0xe128u, 0xcff8u, 0xcff8u, 0xf880u},
    {0},
    {
        {0},
        {
            0x005b007du,
            0x54b86d80u,
            0x0000bed0u,
            0xba800000u,
            0x53005800u,
            0x033304d6u,
            0x022703f0u,
            0x01ef0374u,
            0x01b50334u,
            0x00000000u,
            0x00000000u,
            0x00000000u,
            0x00000000u,
            0x013601b4u,
            0x005c00b8u,
            0x80008000u,
            0x00000000u,
        },
        {
            0x00250033u,
            0x4fa870f0u,
            0x4410bce0u,
            0x9c00c0f0u,
            0x4ec05280u,
            0x031b03e4u,
            0x02af03a4u,
            0x02660372u,
            0x025d031cu,
            0x018e025cu,
            0x0135022fu,
            0x00b701d2u,
            0x00b5018fu,
            0x008000b4u,
            0x0026004cu,
            0x80008000u,
            0x00000000u,
        },
        {
            0x007f00b1u,
            0x4fa870f0u,
            0x4510bce0u,
            0xb4c0bef0u,
            0x4ec05280u,
            0x076b0904u,
            0x065f0824u,
            0x061607a2u,
            0x05ed076cu,
            0x042e05ecu,
            0x0305050fu,
            0x02b70462u,
            0x0265042fu,
            0x01b20264u,
            0x00800100u,
            0x80008000u,
            0x00000000u,
        },
        {
            0x00a900e3u,
            0x4fa86f60u,
            0x4510bce0u,
            0xa680bef0u,
            0x52c05680u,
            0x0b580dfbu,
            0x0a3c0d09u,
            0x09730bd9u,
            0x08da0b59u,
            0x05e908d9u,
            0x04b007ecu,
            0x03d206efu,
            0x031d05eau,
            0x0238031cu,
            0x00aa0154u,
            0x80008000u,
            0x00000000u,
        },
        {
            0x013901a5u,
            0x50006000u,
            0xb8004c00u,
            0xc000bc00u,
            0x5c006000u,
            0x11bb15bau,
            0x10bd14c2u,
            0x0dc111bcu,
            0x0dc311c0u,
            0x09c10dc0u,
            0x07c10bc4u,
            0x06cd0a00u,
            0x05c109c2u,
            0x041a05c0u,
            0x013a0274u,
            0x80008000u,
            0x00000000u,
        },
        {
            0x0231033du,
            0x50007e00u,
            0xb000b400u,
            0xb0004c00u,
            0x54006000u,
            0x1a311ed6u,
            0x183b1d14u,
            0x16b21bc2u,
            0x15ef1a32u,
            0x105515eeu,
            0x0f2d1334u,
            0x0c5d11f6u,
            0x0ae11056u,
            0x07a20ae0u,
            0x02320464u,
            0x80008000u,
            0x00000000u,
        },
        {
            0x00010001u,
            0x7fff7fffu,
            0x00000000u,
            0x81000000u,
            0x00000000u,
            0x0fff1fffu,
            0x00051005u,
            0x00000000u,
            0x00051005u,
            0x00000000u,
            0x00000000u,
            0x00000000u,
            0x00000000u,
            0x10021004u,
            0x00020004u,
            0x80008000u,
            0x00000000u,
        },
        {
            0x00010001u,
            0x7fff7fffu,
            0x00000000u,
            0x00000000u,
            0x00000000u,
            0x0fff1fffu,
            0x00051005u,
            0x00000000u,
            0x00051005u,
            0x00000000u,
            0x00000000u,
            0x00000000u,
            0x00000000u,
            0x10021004u,
            0x00020004u,
            0x80008000u,
            0x00000000u,
        },
        {
            0x00130017u,
            0x4fa870f0u,
            0x4510bce0u,
            0x8500bef0u,
            0x54c05f80u,
            0x02af0371u,
            0x01df02e5u,
            0x01d702b0u,
            0x026a0358u,
            0x011e01d6u,
            0x00b1012du,
            0x0059011fu,
            0x00e301a0u,
            0x00400058u,
            0x00140028u,
            0x80008000u,
            0x00000000u,
        },
    },
    0,
    (volatile u32 *)0x1f8010f4u,
    {0},
    (volatile u32 *)0x1f801080u,
    {0},
    {0x00008000u, 0x00800000u},
    0,
    (volatile u32 *)0x1f801040u,
    (volatile u32 *)0x1f801070u,
    0,
    {
        (volatile u32 *)0x1f801800u,
        (volatile u32 *)0x1f801801u,
        (volatile u32 *)0x1f801802u,
        (volatile u32 *)0x1f801803u,
    },
    {0},
    {0},
};

u8 psxExeSdataTailPad[408] CTR_PSX_MATCH_SECTION(".data.psx_exe_sdata_tail_pad") = {0};
