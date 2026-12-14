#ifndef PLATFORM_NATIVE_TASK_H
#define PLATFORM_NATIVE_TASK_H

#include <stdbool.h>

// A function running on its own thread. It must only touch data handed to it.
struct NativeTask;

// Runs the function before returning, and gives no task, when no thread can be made.
struct NativeTask *NativeTask_Start(void (*function)(void *context), void *context);
// True for no task.
bool NativeTask_IsDone(const struct NativeTask *task);
// Waits for the function and frees the task. Does nothing for no task.
void NativeTask_Finish(struct NativeTask *task);

#endif
