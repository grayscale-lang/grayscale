/*
 * threads.h — Public interface for the threads stdlib module.
 * Declares thread spawning, joining, detaching, ID queries, and
 * yield functions built on POSIX pthreads.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_THREADS_H
#define GRAY_THREADS_H

#include "../runtime/runtime.h"
#include <stdint.h>
#include <stdbool.h>

/* Basename collides with the C11 <threads.h>: in a grayc-generated program
 * this directory shadows libc, so step past it so `extern import "threads.h"`
 * reaches the real header where it exists (absent on macOS). See math.h for
 * the full rationale. */
#ifdef GRAY_GENERATED_C
#  if defined(__TINYC__)
/* TinyCC's include_next re-finds this header when a quoted include from its
 * own .c file reached it; <arpa/..> steps past this directory instead (<sys/..> on Windows,
 * which has no arpa/; Debian keeps no /usr/include/sys). */
#    if defined(_WIN32)
#      if __has_include(<sys/../threads.h>)
#        include <sys/../threads.h>
#      endif
#    elif __has_include(<arpa/../threads.h>)
#      include <arpa/../threads.h>
#    endif
#  elif defined(__has_include_next)
#    if __has_include_next(<threads.h>)
#      include_next <threads.h>
#    endif
#  endif
#endif

/*@man Thread
 *@module threads
 *@group Types
 *@kind type
 *@field is_alive bool
 *@desc A handle to a spawned thread. is_alive is whether it is still running; it is read-only, and false once join() or detach() has taken the handle.
 *@example
 *   import @threads
 *   do worker() {}
 *   unsafe {
 *       mut t Thread = threads.spawn(()worker)
 *       println(t.is_alive)
 *       threads.join(t)
 *   }
 *@end
 */
typedef struct {
    void *_internal; /* points to an internal {pthread_t, alive flag} */
} GrayThread;

/*@man spawn
 *@module threads
 *@group Lifecycle
 *@sig spawn(fn func()) -> Thread
 *@desc Spawn a new thread running fn. To pass arguments to fn, use spawn_arg. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @threads
 *   unsafe {
 *       mut t Thread = threads.spawn(()my_func)
 *       threads.join(t)
 *   }
 *@end
 */

/*@man spawn_arg
 *@module threads
 *@group Lifecycle
 *@sig spawn_arg(fn func(T1, ...), arg1 T1, ...) -> Thread
 *@desc Run fn in a new thread with one or more arguments. Each argument must match its parameter type exactly. Each parameter receives an independent copy. An & parameter can modify its copy without changing the caller's value. Arguments cannot contain pointers or function values. Strings, arrays and maps are deep-copied. Channel, Mutex and SpinLock handles still refer to the same objects. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @threads
 *
 *   fn increment(&x i64, amount i64) {
 *       x += amount
 *       assert(x == 11)
 *   }
 *
 *   unsafe fn main() {
 *       mut x i64 = 10
 *       mut t = threads.spawn_arg(()increment, x, 1)
 *       threads.join(t)
 *       assert(x == 10)
 *   }
 *@end
 */
/* Spawn a new thread running the given function.
 * spawn_arg takes a generated `call` that applies `entry` to the `argument_size`
 * bytes at `argument`, which are copied; `argument_arena` (or NULL) holds the
 * strings, arrays and maps in them and becomes the thread's default arena.
 * Returns a thread handle for joining. */
GrayThread gray_threads_spawn(void (*fn)(void));
GrayThread gray_threads_spawn_arg(void (*call)(void *, void *), void *entry, const void *argument, size_t argument_size, GrayArena *argument_arena);

/*@man join
 *@module threads
 *@group Lifecycle
 *@sig join(t Thread)
 *@desc Wait for a thread to finish. Frees the underlying handle. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @threads
 *   unsafe {
 *       mut t Thread = threads.spawn(()work)
 *       threads.join(t)
 *   }
 *@end
 */
/* Wait for a thread to finish. Frees the underlying handle. */
void gray_threads_join(GrayThread *thread);

/*@man detach
 *@module threads
 *@group Lifecycle
 *@sig detach(t Thread)
 *@desc Release ownership; the thread runs independently. After detach the handle must not be joined or queried. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @threads
 *   unsafe {
 *       mut t Thread = threads.spawn(()background_work)
 *       threads.detach(t)
 *   }
 *@end
 */
/* Release ownership; the thread runs to completion independently and its
 * underlying handle is freed by pthread itself. After detach() the
 * GrayThread must not be joined or queried for is_alive(). */
void gray_threads_detach(GrayThread *thread);

/*@man is_alive
 *@module threads
 *@group Query
 *@sig is_alive(t Thread) -> bool
 *@desc True while the thread's body has not returned. Not valid after detach or join. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @threads
 *   unsafe {
 *       mut t Thread = threads.spawn(()work)
 *       if threads.is_alive(t) { println("still running") }
 *   }
 *@end
 */
/* True while the thread's entry function has not returned. Safe to call
 * before join() (and meaningless after). Not valid after detach(). */
bool gray_threads_is_alive(GrayThread thread);

/* Members of a Thread value, read by generated code. */
bool gray_member_Thread_is_alive(GrayThread thread);

/*@man get_id
 *@module threads
 *@group Query
 *@sig get_id() -> i64
 *@desc Get the current thread's ID. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @threads
 *   unsafe {
 *       mut id i64 = threads.get_id()
 *       println("thread ${id}")
 *   }
 *@end
 */
/* Get current thread id (for debugging). */
int64_t gray_threads_id(void);

/*@man yield
 *@module threads
 *@group Control
 *@sig yield()
 *@desc Hint the scheduler to run another runnable thread. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @threads
 *   unsafe {
 *       threads.yield()
 *   }
 *@end
 */
/* Hint the scheduler to run another runnable thread. */
void gray_threads_yield(void);

/*@man thread_count
 *@module threads
 *@group Query
 *@sig thread_count() -> i64
 *@desc Number of live threads spawned through this module. Excludes the main thread and non-Grayscale threads. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @threads
 *   unsafe {
 *       mut n i64 = threads.thread_count()
 *       println("${n} threads running")
 *   }
 *@end
 */
/* Number of live threads currently spawned through this module. Excludes
 * the main thread and any non-Grayscale threads in the process. */
int64_t gray_threads_thread_count(void);

#endif
