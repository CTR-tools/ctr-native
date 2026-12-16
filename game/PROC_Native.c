#include <setjmp.h>

struct ThTickNativeContext
{
	jmp_buf env;
	struct Thread *currentThread;
	struct ThTickNativeContext *prev;
};

static struct ThTickNativeContext *s_thTickContext;

enum
{
	THTICK_MAX_PENDING = 128
};

static void ThTick_PushPending(struct Thread **pending, int *count, struct Thread *thread)
{
	if (thread == NULL)
	{
		return;
	}

	if (*count >= THTICK_MAX_PENDING)
	{
		return;
	}

	pending[*count] = thread;
	(*count)++;
}

internal struct Thread *ThTick_RunThreadNative(struct ThTickNativeContext *context, struct Thread *thread)
{
	context->currentThread = thread;
	if (setjmp(context->env) == 0)
	{
		thread->funcThTick(thread);
	}

	return context->currentThread;
}

void ThTick_RunBucket(struct Thread *thread)
{
	struct Thread *pending[THTICK_MAX_PENDING];
	int count = 0;

	struct ThTickNativeContext context;
	context.currentThread = NULL;
	context.prev = s_thTickContext;
	s_thTickContext = &context;

	ThTick_PushPending(pending, &count, thread);

	while (count > 0)
	{
		struct Thread *t = pending[--count];

		ThTick_PushPending(pending, &count, t->siblingThread);

		if (t->cooldownFrameCount < 0)
		{
			continue;
		}

		if (t->cooldownFrameCount != 0)
		{
			t->cooldownFrameCount--;
			continue;
		}

		if (t->funcThTick != NULL)
		{
			t = ThTick_RunThreadNative(&context, t);
		}

		ThTick_PushPending(pending, &count, t->childThread);
	}

	s_thTickContext = context.prev;
}

void ThTick_FastRET(struct Thread *thread)
{
	(void)thread;
}

void ThTick_SetAndExec(struct Thread *thread, void (*funcThTick)(struct Thread *))
{
	thread->funcThTick = funcThTick;
	funcThTick(thread);

	// NOTE(aalhendi): Retail restores the ThTick_RunBucket stack from
	// scratchpad after the replacement tick returns. Native must not resume the
	// stale caller that requested the tick switch.
	if (s_thTickContext != NULL && s_thTickContext->currentThread != NULL)
	{
		longjmp(s_thTickContext->env, 1);
	}
}
