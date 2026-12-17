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

struct NativeWorker
{
	SDL_Thread *thread;
	SDL_Semaphore *start, *done;
	void (*function)(void *);
	void *context;
};

static int SDLCALL NativeWorker_Run(void *data)
{
	struct NativeWorker *worker = data;
	for (;;)
	{
		SDL_WaitSemaphore(worker->start);
		if (!worker->function)
		{
			return 0;
		}
		worker->function(worker->context);
		SDL_SignalSemaphore(worker->done);
	}
}

void NativeWorker_Destroy(struct NativeWorker *worker)
{
	if (!worker)
	{
		return;
	}
	if (worker->thread)
	{
		worker->function = NULL;
		SDL_SignalSemaphore(worker->start);
		SDL_WaitThread(worker->thread, NULL);
	}
	SDL_DestroySemaphore(worker->start);
	SDL_DestroySemaphore(worker->done);
	SDL_free(worker);
}

struct NativeWorker *NativeWorker_Create(void)
{
	struct NativeWorker *worker = SDL_calloc(1, sizeof(*worker));
	if (!worker)
	{
		return NULL;
	}
	worker->start = SDL_CreateSemaphore(0);
	worker->done = SDL_CreateSemaphore(0);
	if (worker->start && worker->done)
	{
		worker->thread = SDL_CreateThread(NativeWorker_Run, "ctr worker", worker);
	}
	if (!worker->thread)
	{
		NativeWorker_Destroy(worker);
		return NULL;
	}
	return worker;
}

void NativeWorker_Start(struct NativeWorker *worker, void (*function)(void *), void *context)
{
	worker->function = function;
	worker->context = context;
	SDL_SignalSemaphore(worker->start);
}

void NativeWorker_Finish(struct NativeWorker *worker)
{
	SDL_WaitSemaphore(worker->done);
}
