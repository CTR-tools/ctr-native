#include <ctr_compiler.h>
#include <macros.h>

// NOTE(aalhendi): Retail PsyQ 4.4 read-only string literals and compiler switch
// jump tables across 0x80011a30..0x800123e0 (excluding ranges already owned by
// matched PSX SDK code targets). Retail branch targets resolve via linker
// symbols; native builds do not compile this unit.
extern void psxVsprintfCaseL(void);
extern void psxVsprintfCaseDefault(void);
extern void psxVsprintfCaseXUpper(void);
extern void psxVsprintfCaseC(void);
extern void psxVsprintfCaseD(void);
extern void psxVsprintfCaseH(void);
extern void psxVsprintfCaseLong(void);
extern void psxVsprintfCaseN(void);
extern void psxVsprintfCaseO(void);
extern void psxVsprintfCaseP(void);
extern void psxVsprintfCaseS(void);
extern void psxVsprintfCaseU(void);
extern void psxVsprintfCaseXLower(void);

extern void psxCdIntrCaseDataReady(void);
extern void psxCdIntrCaseComplete(void);
extern void psxCdIntrCaseAcknowledge(void);
extern void psxCdIntrCaseDataEnd(void);
extern void psxCdIntrCaseDiskError(void);

struct PsxSdkRodataCdNone
{
	char noneStr[16];
};

struct PsxSdkRodataCdInitPad
{
	char alignPad[11];
};

struct PsxSdkRodataCdGpuMid
{
	char alignPad[1];
	char cdPathLevelErr[28];
	char cdDirNotFound[24];
	char cdSearchDiscErr[28];
	char cdSearchFmt[32];
	char cdFoundFmt[12];
	char cdNotFoundFmt[16];
	char cdNewmediaReadPvdErr[44];
	char cdIsoMagic[8];
	char cdNewmediaFmtErr[48];
	char cdNewmediaPtErr[36];
	char cdNewmediaSearchDir[32];
	char cdNewmediaEntryFmt[20];
	char cdNewmediaDirCount[36];
	char cdCacheDirNotFound[32];
	char cdCacheSearching[28];
	char cdDot[4];
	char cdDotDot[4];
	char cdCacheFileFmt[28];
	char cdCacheFileCount[36];
	char gpuSysId[56];
};

struct PsxSdkRodataGpuSetQue
{
	char alignPad[1];
	char gpuSetGraphQue[20];
};

struct PsxSdkRodataGpuSyncTailPad
{
	char alignPad[3];
};

struct PsxSdkRodataGpuClearImage
{
	char clearImageName[12];
	char clearImage2Name[12];
};

struct PsxSdkRodataGpuClearOTag
{
	char alignPad[2];
	char clearOTagCall[24];
};

struct PsxSdkRodataGpuDrawOTagEnv
{
	char alignPad[3];
	char drawOTagEnvCall[28];
};

struct PsxSdkRodataGpuTimeoutPrePad
{
	char alignPad[3];
};

struct PsxSdkRodataGpuLoadImage2
{
	char alignPad[2];
	char loadImage2Name[12];
};

struct PsxSdkRodataCdReadPrePad
{
	char padAlign[12];
};

struct PsxSdkRodataIntrId
{
	char padAlign[14];
	char intrId[52];
};

struct PsxSdkRodataIntrPad
{
	char alignPad[7];
};

struct PsxSdkRodataVsprintfDma
{
	char hexUpper[20];
	char hexLower[20];
	const void *vsprintfJumpTable[45];
	u32 vsprintfTablePad;
	char cdCmdError[16];
	char cdIsoMagic2[16];
	char dmaStatusErr[32];
};

struct PsxSdkRodataMdecPad
{
	char alignPad[7];
};

struct PsxSdkRodataCdTables
{
	char alignPad[8];
	char cdlReadS[12];
	char cdlSeekP[12];
	char cdlSeekL[12];
	char cdlGetTD[12];
	char cdlGetTN[12];
	char cdlGetlocP[12];
	char cdlGetlocL[12];
	char cdlUnknown[4];
	char cdlSetmode[12];
	char cdlSetfilter[16];
	char cdlDemute[12];
	char cdlMute[8];
	char cdlReset[12];
	char cdlPause[12];
	char cdlStop[8];
	char cdlStandby[12];
	char cdlReadN[12];
	char cdlBackward[12];
	char cdlForward[12];
	char cdlPlay[8];
	char cdlSetloc[12];
	char cdlNop[8];
	char cdlSync[8];
	char cdiDiskError[12];
	char cdiDataEnd[8];
	char cdiAcknowledge[12];
	char cdiComplete[12];
	char cdiDataReady[12];
	char cdiNoIntr[8];
	char cdTimeoutPrefix[16];
	char cdTimeoutFmt[28];
	char cdDiskErrorPrefix[12];
	char cdDiskErrorFmt[28];
	char cdUnknownIntr[20];
	char cdUnknownIntrArg[12];
	const void *cdIntrJumpTable[5];
	char cdSyncName[8];
	char cdReadyName[12];
	char cdEllipsisFmt[8];
	char cdNoParamFmt[16];
	char cdCwName[8];
	char cdBiosId[56];
	char cdInitLabel[12];
	char cdAddrFmt[12];
	char cdDatasyncName[24];
};

const struct PsxSdkRodataCdNone psxSdkRodataCdNone CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_cd_none") = {
    "none",
};

const struct PsxSdkRodataCdInitPad psxSdkRodataCdInitPad CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_cd_init_pad") = {
    {0},
};

const struct PsxSdkRodataCdGpuMid psxSdkRodataCdGpuMid CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_cd_gpu_mid") = {
    {0},
    "%s: path level (%d) error\n",
    "%s: dir was not found\n",
    "CdSearchFile: disc error\n",
    "CdSearchFile: searching %s...\n",
    "%s:  found\n",
    "%s: not found\n",
    "CD_newmedia: Read error in cd_read(PVD)\n",
    "CD001",
    "CD_newmedia: Disc format error in cd_read(PVD)\n",
    "CD_newmedia: Read error (PT:%08x)\n",
    "CD_newmedia: sarching dir..\n",
    "\t%08x,%04x,%04x,%s\n",
    "CD_newmedia: %d dir entries found\n",
    "CD_cachefile: dir not found\n",
    "CD_cachefile: searching...\n",
    ".",
    "..",
    "\t(%02x:%02x:%02x) %8d %s\n",
    "CD_cachefile: %d files found\n",
    "$Id: sys.c,v 1.140 1998/01/12 07:52:27 noda Exp yos $",
};

const struct PsxSdkRodataGpuSetQue psxSdkRodataGpuSetQue CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_gpu_set_que") = {
    {0},
    "SetGrapQue(%d)...\n",
};

const struct PsxSdkRodataGpuSyncTailPad psxSdkRodataGpuSyncTailPad CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_gpu_sync_tail_pad") = {
    {0},
};

const struct PsxSdkRodataGpuClearImage psxSdkRodataGpuClearImage CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_gpu_clear_image") = {
    "ClearImage",
    "ClearImage2",
};

const struct PsxSdkRodataGpuClearOTag psxSdkRodataGpuClearOTag CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_gpu_clear_otag") = {
    {0},
    "ClearOTag(%08x,%d)...\n",
};

const struct PsxSdkRodataGpuDrawOTagEnv psxSdkRodataGpuDrawOTagEnv CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_gpu_draw_otag_env") = {
    {0},
    "DrawOTagEnv(%08x,&08x)...\n",
};

const struct PsxSdkRodataGpuTimeoutPrePad psxSdkRodataGpuTimeoutPrePad CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_gpu_timeout_pre_pad") = {
    {0},
};

const struct PsxSdkRodataGpuLoadImage2 psxSdkRodataGpuLoadImage2 CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_gpu_load_image2") = {
    {0},
    "LoadImage2",
};

const struct PsxSdkRodataCdReadPrePad psxSdkRodataCdReadPrePad CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_cd_read_pre_pad") = {
    {0},
};

const struct PsxSdkRodataIntrId psxSdkRodataIntrId CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_intr_id") = {
    {0},
    "$Id: intr.c,v 1.75 1997/02/07 09:00:36 makoto Exp $",
};

const struct PsxSdkRodataIntrPad psxSdkRodataIntrPad CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_intr_pad") = {
    {0},
};

const struct PsxSdkRodataVsprintfDma psxSdkRodataVsprintfDma CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_vsprintf_dma") = {
    "0123456789ABCDEF",
    "0123456789abcdef",
    {
        (const void *)psxVsprintfCaseL,       (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault,
        (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault,
        (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault,
        (const void *)psxVsprintfCaseXUpper,  (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault,
        (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault,
        (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseC,
        (const void *)psxVsprintfCaseD,       (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault,
        (const void *)psxVsprintfCaseH,       (const void *)psxVsprintfCaseD,       (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault,
        (const void *)psxVsprintfCaseLong,    (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseN,       (const void *)psxVsprintfCaseO,
        (const void *)psxVsprintfCaseP,       (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseS,
        (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseU,       (const void *)psxVsprintfCaseDefault, (const void *)psxVsprintfCaseDefault,
        (const void *)psxVsprintfCaseXLower,
    },
    0,
    "Command Error: ",
    "CD001",
    "DMA STATUS ERROR %x\n",
};

const struct PsxSdkRodataMdecPad psxSdkRodataMdecPad CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_mdec_pad") = {
    {0},
};

const struct PsxSdkRodataCdTables psxSdkRodataCdTables CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_cd_tables") = {
    {0},
    "CdlReadS",
    "CdlSeekP",
    "CdlSeekL",
    "CdlGetTD",
    "CdlGetTN",
    "CdlGetlocP",
    "CdlGetlocL",
    "?",
    "CdlSetmode",
    "CdlSetfilter",
    "CdlDemute",
    "CdlMute",
    "CdlReset",
    "CdlPause",
    "CdlStop",
    "CdlStandby",
    "CdlReadN",
    "CdlBackward",
    "CdlForward",
    "CdlPlay",
    "CdlSetloc",
    "CdlNop",
    "CdlSync",
    "DiskError",
    "DataEnd",
    "Acknowledge",
    "Complete",
    "DataReady",
    "NoIntr",
    "CD timeout: ",
    "%s:(%s) Sync=%s, Ready=%s\n",
    "DiskError: ",
    "com=%s,code=(%02x:%02x)\n",
    "CDROM: unknown intr",
    "(%d)\n",
    {
        (const void *)psxCdIntrCaseDataReady,
        (const void *)psxCdIntrCaseComplete,
        (const void *)psxCdIntrCaseAcknowledge,
        (const void *)psxCdIntrCaseDataEnd,
        (const void *)psxCdIntrCaseDiskError,
    },
    "CD_sync",
    "CD_ready",
    "%s...\n",
    "%s: no param\n",
    "CD_cw",
    "$Id: bios.c,v 1.86 1997/03/28 07:42:42 makoto Exp yos $",
    "CD_init:",
    "addr=%08x\n",
    "CD_datasync",
};

const u8 psxSdkRodataTailPad[5] CTR_PSX_MATCH_SECTION(".rdata.psx_sdk_tail_pad") = {0};
