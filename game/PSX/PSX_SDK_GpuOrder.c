#include "PSX_SDK_GpuInternal.h"

u32 *ClearOTagR(u32 *ot, int n)
{
	u32 *head;

	if (psxGpuEnv.debug >= 2)
	{
		psxGpuPrintf("ClearOTagR(%08x,%d)...\n", ot, n);
	}
	psxGpuJtb->clearOTagR(ot, n);
	head = &psxGpuOtHead;
	*head = ((u32)&psxGpuOtTail & 0x00ffffffu) | 0x04000000u;
	ot[0] = (u32)head & 0x00ffffffu;
	return ot;
}

void DrawOTag(void *p)
{
	if (psxGpuEnv.debug >= 2)
	{
		psxGpuPrintf("DrawOTag(%08x)...\n", p);
	}
	psxGpuJtb->addque(psxGpuJtb->otc, p, 0, NULL);
}

DRAWENV *PutDrawEnv(DRAWENV *env)
{
	if (psxGpuEnv.debug >= 2)
	{
		psxGpuPrintf("PutDrawEnv(%08x)...\n", env);
	}
	psxGpuBuildDrawEnv(&env->dr_env, env);
	env->dr_env.tag |= 0x00ffffffu;
	psxGpuJtb->addque(psxGpuJtb->otc, &env->dr_env, 64, NULL);
	memcpy(&psxGpuEnv.drawEnv, env, sizeof(DRAWENV));
	return env;
}
