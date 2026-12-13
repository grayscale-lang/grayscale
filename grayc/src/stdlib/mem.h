/*
 * mem.h — Public interface for the mem stdlib module.
 * Declares arena creation, destruction, reset, usage queries, and
 * raw memory copy/zero operations for manual memory management.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_MEM_H
#define GRAY_MEM_H

#include "../runtime/runtime.h"
#include "../runtime/array.h"

/*@man Arena
 *@module mem
 *@group Types
 *@kind type
 *@field size i64
 *@field used i64
 *@field is_destroyed bool
 *@desc A memory arena. size is the initial block size given to mem.arena(), used the bytes allocated, and is_destroyed whether destroy() was called. Members are read-only; a destroyed arena reads 0, 0 and true.
 *@example
 *   import @mem
 *   unsafe {
 *       mut a Arena = mem.arena(1024)
 *       println(a.used)
 *       mem.destroy(a)
 *   }
 *@end
 */

/*@man arena
 *@module mem
 *@group Arena
 *@sig arena(size i64) -> Arena
 *@desc Create a new arena with the given initial block size in bytes. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @mem
 *   unsafe {
 *       mut a Arena = mem.arena(4096)
 *   }
 *@end
 */
/* mem.arena(size) — create a new arena with initial block size */
GrayArena *gray_mem_arena(int64_t size);

/*@man destroy
 *@module mem
 *@group Arena
 *@sig destroy(a Arena)
 *@desc Destroy an arena and free all its memory. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @mem
 *   unsafe {
 *       mem.destroy(a)
 *   }
 *@end
 */
/* mem.destroy(arena) — destroy an arena and free all its memory */
void gray_mem_destroy(GrayArena **arena, const char *file, int line);

/* The arena, or a P0171 panic naming `function_name` when it is a zero-value
 * or destroyed handle. */
GrayArena *gray_mem_live(GrayArena *arena, const char *function_name);

/*@man reset
 *@module mem
 *@group Arena
 *@sig reset(a Arena)
 *@desc Reset an arena for reuse. Keeps allocated blocks but marks all memory as free. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @mem
 *   unsafe {
 *       mem.reset(a)
 *   }
 *@end
 */
/* mem.reset(arena) — reset arena for reuse (keeps allocated blocks) */
void gray_mem_reset(GrayArena *arena);

/*@man usage
 *@module mem
 *@group Arena
 *@sig usage(a Arena) -> i64
 *@desc Return the number of bytes currently used in the arena. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @mem
 *   unsafe {
 *       mut used i64 = mem.usage(a)
 *       println("${used} bytes used")
 *   }
 *@end
 */
/* mem.usage(arena) — return bytes currently used in the arena */
int64_t gray_mem_usage(GrayArena *arena);

/* Members of a Arena value, read by generated code. */
int64_t gray_member_Arena_size(GrayArena *arena);
int64_t gray_member_Arena_used(GrayArena *arena);
bool gray_member_Arena_is_destroyed(GrayArena *arena);

/*@man alloc
 *@module mem
 *@group Allocation
 *@sig alloc(a Arena, value T) -> ^T
 *@desc Allocate a value on the given arena and return a pointer to it. Works with primitives, strings, and arrays. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @mem
 *   unsafe {
 *       mut a Arena = mem.arena(4096)
 *       mut p ^i64 = mem.alloc(a, 42)
 *   }
 *@end
 */
/*
 * mem.alloc(arena, value) is handled by the codegen directly —
 * it emits the allocation on the specified arena instead of
 * gray_default_arena. No C function needed.
 */

/*@man init
 *@module mem
 *@group Allocation
 *@sig init(a Arena, Type) -> ^Type
 *@desc Allocate a zero-initialized value of the given type on the arena and return a pointer to it. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @mem
 *   unsafe {
 *       mut a Arena = mem.arena(4096)
 *       mut p ^i64 = mem.init(a, i64)
 *   }
 *@end
 */
/* mem.init(arena, Type) — handled by codegen */

/*@man raw_copy
 *@module mem
 *@group Raw
 *@sig raw_copy(dest ^T, src ^T, n i64)
 *@desc Copy n bytes from src to dest. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @mem
 *   unsafe {
 *       mem.raw_copy(dest, src, 64)
 *   }
 *@end
 */
/* mem.copy(dest, src, n) — copy n bytes from src to dest (memcpy) */
void gray_mem_copy(void *dest, const void *source, int64_t byte_count);

/*@man zero
 *@module mem
 *@group Raw
 *@sig zero(ptr ^T, n i64)
 *@desc Zero n bytes starting at ptr. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @mem
 *   unsafe {
 *       mem.zero(ptr, 128)
 *   }
 *@end
 */
/* mem.zero(ptr, n) — zero n bytes starting at ptr (memset 0) */
void gray_mem_zero(void *pointer, int64_t byte_count);

/*@man fill
 *@module mem
 *@group Raw
 *@sig fill(ptr ^T, val i64, n i64)
 *@desc Set n bytes starting at ptr to val. Unsafe: requires an unsafe block or an unsafe function.
 *@example
 *   import @mem
 *   unsafe {
 *       mem.fill(ptr, 0xFF, 64)
 *   }
 *@end
 */
/* mem.set(ptr, val, n) — set n bytes to val (memset) */
void gray_mem_set(void *pointer, int64_t value, int64_t byte_count);


#endif
