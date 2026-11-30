/*
 * scope.h — Declares the Symbol, Scope, and hash-table structures that back
 * lexical scoping and variable resolution during type checking.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAYC_SCOPE_H
#define GRAYC_SCOPE_H

#include "types.h"
#include <stdint.h>

struct AstNode;

typedef struct {
    const char *name;
    GrayType *type;
    const char *declared_type; /* original declared type name (e.g., "u64", "i8") */
    bool is_mutable;
    bool is_reference;   /* true if created via ref() — transparent reference */
    bool is_const_source; /* true if pointer was taken from a const variable via addr() */
    bool is_heap;        /* true if bound to a new() result — the pointee lives in
                            the heap arena and outlives every function scope */
    /* The extern C call a variable with no declared type was initialised
     * from, so a later use of the variable can be checked against the C
     * function's real return type. */
    const struct AstNode *c_call;
    /* Lifetime origin of a pointer value: the depth of the scope declaring
     * the variable whose address this pointer holds, biased by +1 so that 0
     * means "no tracked origin", plus that variable's name for diagnostics.
     * Set at addr()/raw() and propagated through pointer assignment so the
     * escape checks (E3162, E3163) survive laundering through intermediate
     * pointer variables. */
    int origin_depth;
    const char *origin_name;
    /* Lifetime origin of a pointer stored in a *field* of this aggregate
     * variable — a struct value initialised or updated with a pointer whose
     * pointee is shorter-lived than the variable itself. Same +1 bias as
     * origin_depth. Lets the escape checks (E3162) see through a struct that
     * carries a dangling pointer field. */
    int field_origin_depth;
    const char *field_origin_name;
    /* This local pointer, or the aggregate returned alongside it, was bound to
     * memory the caller owns: a copy of a pointer parameter, or a pointer read
     * out of what one reaches. A write through it outlives every local of the
     * function (E3163). */
    bool points_to_caller_memory;
    /* Pointer checker: if this pointer was bound from mem.init()/mem.alloc()
     * on a @mem arena, the arena variable's name and the arena epoch at the
     * time of binding. A read of this variable after that arena is destroyed
     * (E3164) or reset past this epoch (E3165) is a use-after-free. */
    const char *mem_arena;
    int mem_epoch;
    /* Same, for a pointer buried in a *field* of this aggregate variable — a
     * struct/array/map literal initialised or updated with a pointer bound
     * to a @mem arena. Lets pointer_checker_check_mem_deref() catch `b.p^` after the
     * arena backing `b.p` is destroyed, the same way field_origin_depth lets
     * the escape checks see through a struct carrying a dangling pointer
     * field. */
    const char *field_mem_arena;
    int field_mem_epoch;
    /* Pointer checker: for a @mem arena *handle* variable (mut a =
     * mem.arena(n)) or an alias of one (mut b mem.Arena = a, mut h ^mem.Arena
     * = addr(a)), the stable identity key of the arena it refers to. Lets a
     * mem.destroy()/mem.reset() reached through any alias update the one
     * shared ArenaLifetime, so E3164/E3165/E3166 fire regardless of which
     * name the lifecycle call went through. */
    const char *arena_identifier;
    bool was_used;       /* true if variable was read */
    int definition_line;   /* line where variable was defined */
    int definition_column; /* column where variable was defined */
    int parameter_line;    /* line of the function a parameter belongs to; 0 for a non-parameter */
    int binding_line;      /* line of a loop variable or `when` binding; 0 for any other symbol */
    int constant_index;    /* a local const integer's value in const_integer_values,
                            * plus 1; 0 for any other symbol */
    GrayType **return_types; /* for multi-return temporaries: all return types */
    int return_count;    /* number of return types */
    bool are_return_types_owned; /* true if return_types was xmalloc'd by the typechecker */
    const char *function_reference_name; /* for func-typed variables: name of the referenced
                                  function, used for call-site arity/type
                                  validation (NULL if not assigned from a
                                  static func ref) */
} Symbol;

typedef struct {
    const char *name;  /* NULL = empty slot */
    int index;         /* index into Scope.symbols[] */
} ScopeHashEntry;

typedef struct Scope {
    struct Scope *parent;
    int depth;         /* 0 for the root scope, parent->depth + 1 otherwise */
    Symbol *symbols;
    int count;
    int capacity;
    ScopeHashEntry *hash;  /* open-addressing hash table; NULL until first define */
    int hash_capacity;     /* always a power of 2 */
} Scope;

/* djb2 string hash, shared with the module symbol table. */
uint32_t scope_string_hash(const char *string);

Scope *scope_create(Scope *parent);
void scope_destroy(Scope *scope);
void scope_define(Scope *scope, const char *name, GrayType *type, bool is_mutable);
Symbol *scope_lookup(Scope *scope, const char *name);
Symbol *scope_lookup_local(Scope *scope, const char *name);

#endif
