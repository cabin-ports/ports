#include <stdint.h>
#include <stdio.h>

#include "TaskScheduler_c.h"

#define THREADS 4

static int failures = 0;

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      fprintf(stderr, "main.c:%d: check failed: %s\n", __LINE__, #cond);  \
      ++failures;                                                         \
    }                                                                     \
  } while (0)

/* One partial sum per thread, so tasks never share a slot. */
static uint64_t partial[THREADS];

static void sum_range(uint32_t start, uint32_t end, uint32_t threadnum, void *args) {
  uint32_t i;
  (void)args;
  for (i = start; i < end; ++i) partial[threadnum] += i;
}

int main(void) {
  enkiTaskScheduler *ets = enkiNewTaskScheduler();
  enkiTaskSet *task;
  uint64_t total = 0;
  int i;

  enkiInitTaskSchedulerNumThreads(ets, THREADS);
  CHECK(enkiGetNumTaskThreads(ets) == THREADS);

  task = enkiCreateTaskSet(ets, sum_range);
  enkiSetPriorityTaskSet(task, ENKITS_TASK_PRIORITIES_NUM - 1);
  CHECK(enkiGetParamsTaskSet(task).priority == ENKITS_TASK_PRIORITIES_NUM - 1);
  enkiAddTaskSetArgs(ets, task, NULL, 1000);
  enkiWaitForTaskSet(ets, task);
  CHECK(enkiIsTaskSetComplete(ets, task));
  for (i = 0; i < THREADS; ++i) total += partial[i];
  CHECK(total == 499500u);

  enkiDeleteTaskSet(ets, task);
  enkiWaitforAllAndShutdown(ets);
  enkiDeleteTaskScheduler(ets);
  return failures ? 1 : 0;
}
