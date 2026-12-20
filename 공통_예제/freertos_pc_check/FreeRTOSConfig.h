/* FreeRTOSConfig.h for the PC check examples (FreeRTOS POSIX port).
 * Kernel: FreeRTOS-Kernel V11.1.0.
 * Scheduling settings follow the board configuration: 56 priorities,
 * preemption, time slicing, 1000 Hz tick.
 * Memory settings are for a PC: heap_3 (malloc/free) and task stacks of
 * PTHREAD_STACK_MIN elements (StackType_t is 8 bytes on a 64-bit PC). */
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H
#include <assert.h>
#include <limits.h>

/* Scheduler */
#define configUSE_PREEMPTION 1
#define configUSE_TIME_SLICING 1
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 0
#define configTICK_RATE_HZ 1000U
#define configMAX_PRIORITIES 56
#define configUSE_16_BIT_TICKS 0
#define configIDLE_SHOULD_YIELD 1

/* Memory: each task thread needs at least PTHREAD_STACK_MIN bytes */
#define configMINIMAL_STACK_SIZE ((unsigned long)PTHREAD_STACK_MIN)
#define configTOTAL_HEAP_SIZE (256U * 1024U)
#define configMAX_TASK_NAME_LEN 16
#define configSUPPORT_STATIC_ALLOCATION 0
#define configSUPPORT_DYNAMIC_ALLOCATION 1

/* Kernel objects */
#define configUSE_MUTEXES 1
#define configUSE_RECURSIVE_MUTEXES 1
#define configUSE_COUNTING_SEMAPHORES 1
#define configUSE_TASK_NOTIFICATIONS 1
#define configUSE_QUEUE_SETS 1
#define configQUEUE_REGISTRY_SIZE 8
#define configUSE_TRACE_FACILITY 1

/* Software timers */
#define configUSE_TIMERS 1
#define configTIMER_TASK_PRIORITY 40
#define configTIMER_QUEUE_LENGTH 5
#define configTIMER_TASK_STACK_DEPTH configMINIMAL_STACK_SIZE

/* Hooks and checks */
#define configCHECK_FOR_STACK_OVERFLOW 0
#define configUSE_MALLOC_FAILED_HOOK 0
#define configUSE_IDLE_HOOK 0
#define configUSE_TICK_HOOK 0
#define configASSERT(x) assert(x)

/* Optional API functions */
#define INCLUDE_vTaskDelay 1
#define INCLUDE_xTaskDelayUntil 1
#define INCLUDE_vTaskDelete 1
#define INCLUDE_vTaskSuspend 1
#define INCLUDE_xTaskGetSchedulerState 1
#define INCLUDE_uxTaskPriorityGet 1
#define INCLUDE_vTaskPrioritySet 1
#define INCLUDE_eTaskGetState 1
#define INCLUDE_xTaskGetCurrentTaskHandle 1
#define INCLUDE_uxTaskGetStackHighWaterMark 1
#define INCLUDE_xSemaphoreGetMutexHolder 1
#endif
