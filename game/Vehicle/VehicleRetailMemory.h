#ifndef VEHICLE_RETAIL_MEMORY_H
#define VEHICLE_RETAIL_MEMORY_H

// BIOS exception-vector words observed by retail before terrain contact or
// when a level has no restart table. Native must not dereference null memory.
enum VehicleRetailLowMemory
{
	VEH_RETAIL_LOW_MEMORY_DIST_TO_FINISH = 0x275a,
	VEH_RETAIL_LOW_MEMORY_TERRAIN_FLAGS = 0x275a0c80,
	VEH_RETAIL_LOW_MEMORY_SPEED_MULTIPLIER = 0x03400008,
};

#endif
