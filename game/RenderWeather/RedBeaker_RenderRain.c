#include <common.h>
#include "RenderWeather_common.h"

#ifdef CTR_NATIVE
#include "RedBeaker_RenderRain_Native.c"
#else
#include "RedBeaker_Retail.inc"
#endif
