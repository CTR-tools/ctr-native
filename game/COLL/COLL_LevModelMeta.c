#include <common.h>

struct MetaDataMODEL *COLL_LevModelMeta(u32 id)
{
	// NOTE(aalhendi): Invalid unsigned IDs, including -1, select the fallback row.
	if (id >= NUM_MDM)
	{
		return &data.MetaDataModels[0];
	}

	return &data.MetaDataModels[id];
}
