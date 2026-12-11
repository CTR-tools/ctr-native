#include <common.h>

// MainInit reuses part of rdata as RenderBucket scratch; keep it writable.
struct rData rdata = {
    .uiVsWait = {{{0x55, 0x35}, {0xaa, 0x35}, {0x55, 0x43}, {0xaa, 0x43}}, "p%d:%2.02d"},
#define RDATA_MODEL_STRING(field, text) .field = text,
#include "zGlobal_RDATA_models.inc"
#undef RDATA_MODEL_STRING

#define RDATA_MISC_BEGIN(cluster, firstField, sectionName)
#define RDATA_MISC_NATIVE_0(field, text)
#define RDATA_MISC_NATIVE_1(field, text) .field = text,
#define RDATA_MISC_STRING(cluster, field, text, nativeSeed) CTR_JOIN(RDATA_MISC_NATIVE_, nativeSeed)(field, text)
#define RDATA_MISC_END(cluster, nextField)
#include "zGlobal_RDATA_misc.inc"
#undef RDATA_MISC_BEGIN
#undef RDATA_MISC_NATIVE_0
#undef RDATA_MISC_NATIVE_1
#undef RDATA_MISC_STRING
#undef RDATA_MISC_END

#define RDATA_VEHICLE_STRING(field, text) .field = text,
#include "zGlobal_RDATA_vehicle.inc"
#undef RDATA_VEHICLE_STRING

#define RDATA_LOADING_STRING(field, text) .field = text,
#include "zGlobal_RDATA_loading.inc"
#undef RDATA_LOADING_STRING

#define RDATA_RESOURCE_STRING(field, text) .field = text,
#include "zGlobal_RDATA_resources.inc"
#undef RDATA_RESOURCE_STRING
};
