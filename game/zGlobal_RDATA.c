#include <common.h>

// NOTE(aalhendi): MIPS owns these initialized fragments, not the intervening
// compiler tables. Derive its storage widths from the shared rData view.

CTR_STATIC_ASSERT(offsetof(struct rData, uiVsQuipDispatchStorage) == 0x1718);
CTR_STATIC_ASSERT(offsetof(struct rData, s_oxide) == 0x1740);

struct RdataModelStrings
{
#define RDATA_MODEL_STRING(field, text) char field[sizeof(((struct rData *)0)->field)];
#include "zGlobal_RDATA_models.inc"
#undef RDATA_MODEL_STRING
};

struct RdataVehicleStrings
{
#define RDATA_VEHICLE_STRING(field, text) char field[sizeof(((struct rData *)0)->field)];
#include "zGlobal_RDATA_vehicle.inc"
#undef RDATA_VEHICLE_STRING
};

#ifdef CTR_NATIVE
#define RDATA_MODEL_STRING(field, text)                                                                                                        \
	CTR_STATIC_ASSERT(offsetof(struct RdataModelStrings, field) == offsetof(struct rData, field) - offsetof(struct rData, s_STATIC_GNORMALZ)); \
	CTR_STATIC_ASSERT(sizeof(text) <= sizeof(((struct rData *)0)->field));
#include "zGlobal_RDATA_models.inc"
#undef RDATA_MODEL_STRING
CTR_STATIC_ASSERT(sizeof(struct RdataModelStrings) == offsetof(struct rData, rdataPauseData) - offsetof(struct rData, s_STATIC_GNORMALZ));

#define RDATA_VEHICLE_STRING(field, text)                                                                                              \
	CTR_STATIC_ASSERT(offsetof(struct RdataVehicleStrings, field) == offsetof(struct rData, field) - offsetof(struct rData, s_oxide)); \
	CTR_STATIC_ASSERT(sizeof(text) <= sizeof(((struct rData *)0)->field));
#include "zGlobal_RDATA_vehicle.inc"
#undef RDATA_VEHICLE_STRING
CTR_STATIC_ASSERT(sizeof(struct RdataVehicleStrings) == sizeof(struct rData) - offsetof(struct rData, s_oxide));

// NOTE(aalhendi): Native MainInit reuses part of rdata as RenderBucket scratch.
// Keep this aggregate writable; model-name contents there are not persistent.
struct rData rdata = {
#define RDATA_MODEL_STRING(field, text) .field = text,
#include "zGlobal_RDATA_models.inc"
#undef RDATA_MODEL_STRING

#define RDATA_VEHICLE_STRING(field, text) .field = text,
#include "zGlobal_RDATA_vehicle.inc"
#undef RDATA_VEHICLE_STRING
};
#else
struct RdataModelStrings rdataModelStrings __attribute__((section(".rdata.model_names"))) = {
#define RDATA_MODEL_STRING(field, text) .field = text,
#include "zGlobal_RDATA_models.inc"
#undef RDATA_MODEL_STRING
};

struct RdataVehicleStrings rdataVehicleStrings __attribute__((section(".rdata.vehicle_names"))) = {
#define RDATA_VEHICLE_STRING(field, text) .field = text,
#include "zGlobal_RDATA_vehicle.inc"
#undef RDATA_VEHICLE_STRING
};
#endif
