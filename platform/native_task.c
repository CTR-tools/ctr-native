#include <platform/native_task.h>

#include <SDL3/SDL.h>

struct NativeTask
{
	SDL_Thread *thread;
	void (*function)(void *context);
	void *context;
};

static int SDLCALL NativeTask_Run(void *data)
{
	const struct NativeTask *task = data;
	task->function(task->context);
	return 0;
}

struct NativeTask *NativeTask_Start(void (*function)(void *context), void *context)
{
	struct NativeTask *task = SDL_malloc(sizeof(*task));
	if (task != NULL)
	{
		*task = (struct NativeTask){.function = function, .context = context};
		task->thread = SDL_CreateThread(NativeTask_Run, "ctr task", task);
		if (task->thread != NULL)
		{
			return task;
		}
		SDL_free(task);
	}
	function(context);
	return NULL;
}

bool NativeTask_IsDone(const struct NativeTask *task)
{
	return task == NULL || SDL_GetThreadState(task->thread) == SDL_THREAD_COMPLETE;
}

void NativeTask_Finish(struct NativeTask *task)
{
	if (task == NULL)
	{
		return;
	}
	SDL_WaitThread(task->thread, NULL);
	SDL_free(task);
}
