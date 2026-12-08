// Fase 2: HLE de nn::os y primitivas de sincronización del SDK de Switch 2.
// El juego enlaza el SDK estáticamente; estas funciones reemplazan las del SDK
// al recompilar (sustituciones-switch2.txt) y se implementan sobre pthreads.
#pragma once

#include "nxrt.h"

// nn::os – Mutex
void nx_os_init_mutex(Ctx *c);        // InitializeMutex(MutexType*, bool recursive)
void nx_os_lock_mutex(Ctx *c);        // LockMutex(MutexType*)
void nx_os_try_lock_mutex(Ctx *c);    // TryLockMutex(MutexType*) → bool
void nx_os_unlock_mutex(Ctx *c);      // UnlockMutex(MutexType*)
void nx_os_finalize_mutex(Ctx *c);    // FinalizeMutex(MutexType*)

// nn::os – ConditionVariable
void nx_os_init_condvar(Ctx *c);      // InitializeConditionVariable(ConditionVariableType*)
void nx_os_wait_condvar(Ctx *c);      // WaitConditionVariable(ConditionVariableType*, MutexType*)
void nx_os_timed_wait_condvar(Ctx *c);// TimedWaitConditionVariable(ConditionVariableType*, MutexType*, TimeSpan) → ConditionVariableStatus
void nx_os_signal_condvar(Ctx *c);    // SignalConditionVariable(ConditionVariableType*)
void nx_os_broadcast_condvar(Ctx *c); // BroadcastConditionVariable(ConditionVariableType*)
void nx_os_finalize_condvar(Ctx *c);  // FinalizeConditionVariable(ConditionVariableType*)

// nn::os – Semaphore
void nx_os_init_semaphore(Ctx *c);    // InitializeSemaphore(SemaphoreType*, int initial, int max)
void nx_os_acquire_semaphore(Ctx *c); // AcquireSemaphore(SemaphoreType*)
void nx_os_try_acquire_semaphore(Ctx *c); // TryAcquireSemaphore(SemaphoreType*) → bool
void nx_os_release_semaphore(Ctx *c);     // ReleaseSemaphore(SemaphoreType*)
void nx_os_finalize_semaphore(Ctx *c);    // FinalizeSemaphore(SemaphoreType*)

// nn::os – Barrier
void nx_os_init_barrier(Ctx *c);      // InitializeBarrier(BarrierType*, int count)
void nx_os_await_barrier(Ctx *c);     // AwaitBarrier(BarrierType*)
void nx_os_finalize_barrier(Ctx *c);  // FinalizeBarrier(BarrierType*)

// nn::os – Event
void nx_os_init_event(Ctx *c);        // InitializeEvent(EventType*, bool signaled, EventClearMode)
void nx_os_signal_event(Ctx *c);      // SignalEvent(EventType*)
void nx_os_wait_event(Ctx *c);        // WaitEvent(EventType*)
void nx_os_try_wait_event(Ctx *c);    // TryWaitEvent(EventType*) → bool
void nx_os_clear_event(Ctx *c);       // ClearEvent(EventType*)
void nx_os_timed_wait_event(Ctx *c);  // TimedWaitEvent(EventType*, TimeSpan) → bool
void nx_os_finalize_event(Ctx *c);    // FinalizeEvent(EventType*)

// nn::os – SystemEvent (wrapper de kernel event para el SDK)
void nx_os_create_system_event(Ctx *c);   // CreateSystemEvent(SystemEventType*, EventClearMode, bool interprocess)
void nx_os_destroy_system_event(Ctx *c);  // DestroySystemEvent(SystemEventType*)
void nx_os_wait_system_event(Ctx *c);     // WaitSystemEvent(SystemEventType*)
void nx_os_try_wait_system_event(Ctx *c); // TryWaitSystemEvent(SystemEventType*) → bool
void nx_os_clear_system_event(Ctx *c);    // ClearSystemEvent(SystemEventType*)

// nn::os – Sleep / Yield / Tick
void nx_os_sleep_thread(Ctx *c);      // SleepThread(TimeSpan)
void nx_os_yield_thread(Ctx *c);      // YieldThread()
void nx_os_get_system_tick(Ctx *c);   // GetSystemTick() → Tick
void nx_os_get_system_tick_frequency(Ctx *c); // GetSystemTickFrequency() → int64_t
void nx_os_get_current_thread(Ctx *c);        // GetCurrentThread() → ThreadType*

// nn::os – Timer
void nx_os_init_timer_event(Ctx *c);     // InitializeTimerEvent(TimerEventType*, EventClearMode)
void nx_os_start_one_shot_timer(Ctx *c); // StartOneShotTimerEvent(TimerEventType*, TimeSpan)
void nx_os_start_periodic_timer(Ctx *c); // StartPeriodicTimerEvent(TimerEventType*, TimeSpan first, TimeSpan interval)
void nx_os_stop_timer_event(Ctx *c);     // StopTimerEvent(TimerEventType*)
void nx_os_wait_timer_event(Ctx *c);     // WaitTimerEvent(TimerEventType*)
void nx_os_try_wait_timer_event(Ctx *c); // TryWaitTimerEvent(TimerEventType*) → bool
void nx_os_finalize_timer_event(Ctx *c); // FinalizeTimerEvent(TimerEventType*)

// nn::gs – BootGraphicsSystem (stub: no mostramos splash de arranque)
void nx_gs_init(Ctx *c);             // nn::gs::BootGraphicsSystem::Initialize(...)
void nx_gs_finalize(Ctx *c);         // nn::gs::BootGraphicsSystem::Finalize()
void nx_gs_show(Ctx *c);             // nn::gs::BootGraphicsSystem::Show/Update(...)

// nn::oe – stubs (el juego como applet ya arrancado)
void nx_oe_init(Ctx *c);                     // nn::oe::Initialize()
void nx_oe_set_perf_mode(Ctx *c);            // nn::oe::SetPerformanceConfiguration(mode, config)
void nx_oe_get_operation_mode(Ctx *c);        // nn::oe::GetOperationMode() → 1 (docked)
void nx_oe_get_perf_mode(Ctx *c);             // nn::oe::GetPerformanceMode() → 0 (normal)
void nx_oe_get_display_version(Ctx *c);       // nn::oe::GetDisplayVersion(char[16])
void nx_oe_get_desired_language(Ctx *c);      // nn::oe::GetDesiredLanguage(u64*)
void nx_oe_is_user_inactivity_detection(Ctx *c); // → true
void nx_oe_set_user_inactivity_detection(Ctx *c); // noop
void nx_oe_report_user_is_active(Ctx *c);     // noop
void nx_oe_get_default_display_resolution(Ctx *c); // → 1920, 1080
void nx_oe_get_default_display_resolution_change_event(Ctx *c); // noop event

// nn::account – stubs
void nx_account_init(Ctx *c);                 // nn::account::Initialize()
void nx_account_get_last_opened(Ctx *c);      // nn::account::GetLastOpenedUser(Uid*) → uid ficticio

// nn::time – stubs
void nx_time_init(Ctx *c);                            // nn::time::Initialize()
void nx_time_get_standard_steady_clock(Ctx *c);       // → puntero a un reloj ficticio
void nx_time_get_current_posix(Ctx *c);               // → time(NULL)
void nx_time_to_calendar(Ctx *c);                     // → gmtime
