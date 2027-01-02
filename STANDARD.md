# The Grayscale Programming Language Standard

> **Notice**
>
> This specification is a living document and subject to change as the language evolves.
>
> Every compile-time error, warning, and runtime panic has a code, a category, and a message listed in [ERRORS.md](ERRORS.md).

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [Lexical Structure](#2-lexical-structure)
3. [Types](#3-types)
4. [Variables and Constants](#4-variables-and-constants)
5. [Expressions](#5-expressions)
6. [Statements](#6-statements)
7. [Functions](#7-functions)
8. [Modules](#8-modules)
9. [Standard Library](#9-standard-library)
10. [Error Handling](#10-error-handling)
11. [Memory Model](#11-memory-model)
12. [Program Execution](#12-program-execution)
13. [CLI Commands](#13-cli-commands)

---

## 1. Introduction

### 1.1 Purpose

This document defines the Grayscale programming language. It serves as the authoritative reference for the language's syntax, semantics, and behavior. Implementations of Grayscale must conform to this specification.

### 1.2 Overview

Grayscale is a programming language for software that's simple to write and safe to run. Inspired by C, Odin, Rust, and Go. The language emphasizes:

- **Simplicity** — Readable, opinionated syntax — bitwise and membership operators are real keywords (`bit_and`, `bit_xor`, `not_in`), not punctuation — with familiar per-file aliases (`fn`, `switch`/`case`, `elif`/`else`, `while`, `defer`) for devs who prefer them. Helpful compile-time errors & warnings and runtime panics. Useful CLI commands like `gray man`, `gray check`, `gray new`, and `gray watch`.
- **Flexibility** — Build scripts and dev tooling, cross-platform CLI utilities, HTTP/JSON backend services, SQLite-backed apps, network daemons, and batch data processing, or learning systems programming fundamentals.
- **Modularity** — Beyond a small builtin core, everything else needs an import. Stdlib modules, your own `.gray/.grayscale` files, and C headers can all be imported.
- **Safety** — An automatic scope-based arena management memory model, bounds-checked arrays, strings, and maps, overflow-checked arithmetic, division-by-zero protection, nil pointer checks, stack depth guards, no implicit narrowing, **NO** pointer arithmetic. The guardrails are on unless you explicitly opt in to unsafe operations like raw pointers (`raw()`), manual memory management (`@mem`), threading (`@threads`), wrapping arithmetic (`wrap_add()`), or C interop (`extern import`)

---

## 2. Lexical Structure

### 2.1 Source Encoding

Grayscale source files must be encoded in UTF-8. However, identifiers are restricted to ASCII characters.

A leading UTF-8 byte order mark (BOM) is skipped. Malformed UTF-8 inside a string literal is a compile-time error.

### 2.2 Line Terminators

Line terminators are the ASCII line feed character (LF, U+000A) or the ASCII carriage return character (CR, U+000D) optionally followed by a line feed.

### 2.2.1 Separators

Statements and struct and enum members are separated by newlines. A semicolon `;` is an optional separator equivalent to a newline, needed only to put more than one statement or member on a line:

```gray
const Point struct { x i64; y i64 }
const Color enum { RED; GREEN; BLUE }
do add(a i64, b i64) -> i64 { mut sum i64 = a + b; return sum }
```

Struct fields or enum variants on the same line are separated by `;`.

### 2.3 Comments

Grayscale supports two forms of comments:

**Single-line comments** begin with `//` and extend to the end of the line:

```gray
// This is a single-line comment
mut x i64 = 42  // inline comment
```

**Multi-line comments** begin with `/*` and end with `*/`:

```gray
/* This is a
   multi-line comment */
```

Multi-line comments can also be used inline within a statement:

```gray
mut x i64 = /* default value */ 10
```

Multi-line comments do not nest. A `/*` inside a multi-line comment has no special meaning.

### 2.4 Identifiers

Identifiers name program entities such as variables, functions, types, and modules.

Identifiers must:
- Begin with an ASCII letter or underscore
- Contain only ASCII letters, digits, and underscores
- Not be a reserved keyword
- Not use the reserved prefixes `gray_`, `_gray_`, or `Gray` (reserved for the compiler)
- Not be `main`, except as the name of the top-level entry-point function

The standalone `_` is the blank identifier (see §4.5) and is not a valid variable or function name.

Valid identifiers: `x`, `count`, `myVariable`, `point_2d`, `MAX_SIZE`, `_helper`, `_x`

Invalid identifiers: `2fast`, `my-var`, `café`

### 2.5 Keywords

The following words are reserved and may not be used as identifiers:

**Control flow:**
```
as_long_as   break       case        continue    default
defer        elif        else        ensure      for
for_each     if          is          loop        or
or_default   or_panic    or_return   otherwise   return
switch       when        while
```

**Declarations:**
```
alias        const       distinct    do          enum        extern
fn           generic     import      mut         new         private
struct       unsafe      use*        using
```

> 💡 **Tip:** `use*` is reserved exclusively for the `import and use` statement. It has no other syntactic role.

**Types (reserved names):**
```
bool         char        Error       func        map
nil          SourceLocation          string
```

`Error`, `ErrorCode`, and `SourceLocation` are compiler-provided types (returned by `error()` / fallible calls and by `here()`), so they are always reserved. A stdlib module's type — `Database`, `Router`, `Thread`, `Mutex`, `Channel`, `Socket`, `Listener`, `SpinLock`, `Arena`, `UUID`, `HttpRequest`, `HttpResponse`, `ExecResult`, `FileInfo` — or provided enum — `OpenFlag` (`@io`), `Platform` (`@os`) — is reserved only while that module is imported; otherwise the name is free for a user struct or enum.

**Sized types (reserved names):**
```
i8    i16    i32    i64    i128    i256
u8    u16    u32    u64    u128    u256
f32   f64
```

**Operators and values:**
```
bit_and      bit_not     bit_or      bit_shift_left   bit_shift_right
bit_xor      cast        false       in          not_in      range
true
```

#### Syntax Aliases

Some keywords have shorter or more familiar aliases. Both forms are identical and produce the same token:

| Alias    | Canonical      | Purpose               |
|----------|----------------|-----------------------|
| `else`   | `otherwise`    | Default branch        |
| `elif`   | `or`           | Else-if branch        |
| `while`  | `as_long_as`   | Condition loop        |
| `fn`     | `do`           | Function declaration  |
| `switch` | `when`         | Pattern match         |
| `case`   | `is`           | Pattern match branch  |
| `defer`  | `ensure`       | Deferred call         |
| `!in`    | `not_in`       | Non-membership test   |

Each pair is tracked independently, so one file may write `while` and `fn` while another writes
`as_long_as` and `do`. A single pair is spelled one way throughout a file.

**Joint pairs.** Two of the pairs span two keywords each, and both words move together — a file must
take both from the same side or neither:

| Dialect     | Pattern match      | Branch chain        |
|-------------|--------------------|---------------------|
| Canonical   | `when` … `is`      | `or` … `otherwise`  |
| Alias       | `switch` … `case`  | `elif` … `else`     |

```gray
switch x { case 1 { } default { } }    // ok
when x   { is 1 { } default { } }      // ok

if a { } elif b { } else { }           // ok
if a { } or b { } otherwise { }        // ok
```

`if` and `default` are spelled the same in both dialects and never vary.

> 💡 **Tip:** The `map` keyword is optional in type position — `[string:i64]` and `map[string:i64]` are identical. The parser normalizes both to the same canonical form.

### 2.6 Operators and Punctuation

```
+    -    *    /    %
==   !=   <    >    <=   >=
&&   ||   !
=    +=   -=   *=   /=   %=
++   --
^    &    @    #
(    )    {    }    [    ]
,    :    .    ->
```

- `^` — pointer type prefix and dereference postfix (`^Type`, `ptr^`)
- `&` — mutable parameter marker in function signatures
- `@` — module prefix in imports (`import @math`)
- `#` — attribute prefix (`#doc`, `#flags`, `#strict`)

Bitwise operations use keyword syntax (`bit_and`, `bit_or`, etc.) because `^` and `&` are already used for pointer types and mutable parameters. See [Section 5.2.7](#527-bitwise-operators).

### 2.7 Literals

#### 2.7.1 Integer Literals

Integer literals represent integer values.

Underscores may be used for readability but:
- Must not appear at the beginning or end
- Must not appear consecutively
- Must not appear adjacent to the decimal point

Examples: `42`, `1_000_000`, `0xFF`, `0xDEAD_BEEF`, `0o777`, `0o1_2_3`, `0b1010`, `0b1111_0000`

#### 2.7.2 Floating-Point Literals

Floating-point literals represent floating-point values.

Examples: `3.14159`, `0.5`, `100.0`

#### 2.7.3 String Literals

String literals represent string values.

Escape sequences:
- `\n` - line feed (U+000A)
- `\r` - carriage return (U+000D)
- `\t` - horizontal tab (U+0009)
- `\a` - bell (U+0007)
- `\b` - backspace (U+0008)
- `\f` - form feed (U+000C)
- `\v` - vertical tab (U+000B)
- `\0` - NUL byte (U+0000)
- `\\` - backslash
- `\"` - double quote
- `\'` - single quote
- `\$` - literal `$` (suppresses string interpolation, e.g. `"\${x}"` is the text `${x}`)
- `\xNN` - hex byte value (e.g., `\x48` = 'H', `\x0a` = newline). In a character literal `\xNN` is instead the codepoint U+00NN (see 2.7.5)
- `\u{H…}` - the UTF-8 encoding of a codepoint given by 1–6 hex digits (U+0000–U+10FFFF, no surrogates), the same as in a character literal (e.g., `"\u{65E5}"` is `日`)

String interpolation allows embedding expressions within strings:

```gray
mut name string = "World"
mut greeting string = "Hello, ${name}!"  // "Hello, World!"
```

`${x}` takes any value the built-in print functions (`print`, `println`, `eprint`, `eprintln`) take and produces the same text, including structs, pointers and `Error`.

Strings may also be joined with the `+` operator (`"Hello, " + name + "!"`); see
[Section 5.2.1](#521-arithmetic-operators).

#### 2.7.4 Raw String Literals

Raw string literals are enclosed in backticks and do not process escape sequences or string interpolation:

Raw strings:
- Do not process escape sequences (`\n` is a literal backslash followed by `n`)
- Do not process string interpolation (`${x}` is literal text)
- May span multiple lines
- Cannot contain backticks (no escape mechanism)

```gray
mut path string = `C:\Users\test\file.txt`
mut pattern string = `\d+\.\d+`
mut multi string = `line1
line2
line3`
```

#### 2.7.5 Character Literals

A character literal is one Unicode codepoint between single quotes — one character or one escape sequence. Its type is `char`.

```gray
'A'   '7'   ' '   'é'   '日'   '\n'   '\u{1F600}'
```

Escape sequences:

| Escape | Meaning |
|--------|---------|
| `\n` `\r` `\t` | LF, CR, tab |
| `\\` `\'` `\"` | backslash, single quote, double quote |
| `\0` | NUL (U+0000) |
| `\xNN` | codepoint U+00NN — exactly two hex digits |
| `\u{H…}` | codepoint from 1–6 hex digits (U+0000–U+10FFFF) |

- A character literal contains exactly one codepoint.
- The bytes between the quotes are decoded as UTF-8.
- In a character literal `\xNN` is codepoint U+00NN, not a raw byte (unlike a string literal, where `\xNN` is a byte). For sub-codepoint byte values use `u8`.

#### 2.7.6 Boolean Literals

`true` and `false` are the two boolean literals.

#### 2.7.7 Nil Literal

The literal `nil` represents the absence of a value.

---

## 3. Types

Grayscale is statically typed. Every variable and expression has a type known at check time.

### 3.1 Primitive Types

#### 3.1.1 Integer Types

Grayscale's integer types are named by signedness and width:

| Type | Width | Signed | Range |
|------|-------|--------|-------|
| `i8` | 8-bit | yes | -128 to 127 |
| `i16` | 16-bit | yes | -32,768 to 32,767 |
| `i32` | 32-bit | yes | -2^31 to 2^31-1 |
| `i64` | 64-bit | yes | -2^63 to 2^63-1 |
| `u8` | 8-bit | no | 0 to 255 |
| `u16` | 16-bit | no | 0 to 65,535 |
| `u32` | 32-bit | no | 0 to 2^32-1 |
| `u64` | 64-bit | no | 0 to 2^64-1 |

An integer literal with no other type to take is an `i64`. Arithmetic is overflow-checked: overflow or underflow produces a runtime panic rather than silent wrapping. Code that needs modular arithmetic, such as a hash or a random number generator, uses `wrap_add`, `wrap_sub`, `wrap_mult` and `wrap_div`, which only an `unsafe` block or an unsafe function may call (see 11.7).

```gray
mut small i64 = 42
mut large i64 = 9223372036854775807   // max i64
mut count u64 = 18446744073709551615  // max u64
mut flags u8 = 0xFF
```

A literal outside the declared type's range, or a negative literal assigned to an unsigned type, is a check-time error. Byte data is `u8`: a `[u8]` stores one byte per element, and the stdlib's byte-oriented functions (`io.read_bytes`, `encoding`, `binary`, `uuid.to_bytes`) take and return `[u8]`.

Use `cast` to convert between integer types: `cast(value, i32)`, `cast(value, u16)`. A narrowing cast is range-checked at runtime.

The names `int`, `uint`, `float`, and `byte` are not built in. Code that prefers them declares them as aliases:

```gray
alias int = i64
alias uint = u64
alias float = f64
alias byte = u8
```

#### 3.1.2 Floating-Point Types

| Type | Width | C Type | Precision |
|------|-------|--------|-----------|
| `f32` | 32-bit | `float` | ~7 decimal digits (IEEE 754 single-precision) |
| `f64` | 64-bit | `double` | ~15 decimal digits (IEEE 754 double-precision) |

A float literal with no other type to take is an `f64`. Use `f32` when interfacing with C APIs that expect single-precision or when memory is constrained.

Division by zero with floating-point operands produces a runtime panic. However, special IEEE 754 values (`NaN`, `Infinity`, `-Infinity`) can appear through stdlib math functions (e.g., edge cases in trigonometric or logarithmic functions). Use `math.is_nan()`, `math.is_infinite()`, and `math.is_finite()` to check for these values.

Every `f32` and `f64` operation is rounded on its own: a multiply followed by an add or subtract is never fused into one step, so a program prints the same result under every C compiler. Use `math.fma()` to ask for a fused multiply-add.

```gray
mut pi f64 = 3.14159
mut ratio f32 = 0.5
```

Integer values are implicitly promoted to a floating-point type when the target type is `f32` or `f64`. This applies to variable declarations, assignments, function arguments, map literal values, and return statements:

```gray
mut x f64 = 5          // 5.0
mut y f32 = 1          // 1.0
x = 42                 // 42.0
```

No explicit cast is needed. The promotion is lossless for values within the floating-point range.

#### 3.1.3 String Type (`string`)

The `string` type represents a UTF-8 encoded byte sequence. A string literal must be well-formed UTF-8 (a compile-time error otherwise). Every stdlib function that decodes UTF-8 uses one strict decoder: overlong forms, surrogates (U+D800–U+DFFF) and values above U+10FFFF are invalid, and each invalid byte decodes as one U+FFFD and consumes exactly one byte. String indexing (`str[i]`) returns the byte at byte position `i`, not a Unicode codepoint; the byte is typed `char` and holds the raw byte value. `len()` returns the byte length, not the character count.

For ASCII strings, one byte equals one character, so indexing works as expected:

```gray
mut greeting string = "Hello, World!"
mut first_char char = greeting[0]  // 'H'
```

For multi-byte UTF-8 strings, individual bytes may not form complete characters:

```gray
mut s string = "日本語"
println(len(s))              // 9 (byte length, not 3 characters)
println(char_count(s))       // 3 (Unicode character count)
println(to_char(s, 0))       // 日 (the character at codepoint index 0)
println(cast(to_char(s, 0), i64))  // 26085 (its Unicode codepoint value)
```

Use `to_char()` to access characters by codepoint index and `char_count()` to get the true character count. `to_char()` returns a `char`; apply `cast(c, i64)` to it for the numeric codepoint.

#### 3.1.4 Boolean Type (`bool`)

The `bool` type has exactly two values: `true` and `false`.

```gray
mut flag bool = true
mut result bool = 10 > 5  // true
```

#### 3.1.5 Character Type (`char`)

The `char` type is a 32-bit integer holding a single Unicode codepoint in the range U+0000–U+10FFFF, excluding the surrogates U+D800–U+DFFF. It is distinct from `u8` (8-bit, 0–255) and from the other integer types. At the C boundary a `char` is `int32_t`.

```gray
mut letter char = 'A'          // U+0041
mut newline char = '\n'        // U+000A
mut eacute char = '\u{E9}'     // U+00E9  é
mut cjk    char = char(26085)  // U+65E5  日
```

- `cast(c, i64)` yields the numeric codepoint; `char(n)` converts an integer codepoint to a `char`. A value of `n` outside U+0000–U+10FFFF, or a surrogate U+D800–U+DFFF, is a compile-time error for a constant argument and a runtime panic otherwise. `cast(n, char)` follows the same rule.
- Byte-indexing a string (`s[i]`) yields the raw byte as a `char` in 0–255. Use `to_char(s, i)` for the codepoint at codepoint index `i`.
- `char` values compare and order by codepoint. Arithmetic on `char` is evaluated as `i64`.
- `char` is a primitive, hashable type: valid as a map key, in `when`, and for `mut` array/map literal inference.

#### 3.1.6 Wide Integer Types (`i128`, `u128`, `i256`, `u256`)

Grayscale provides portable wide integer types backed by struct-based arithmetic (no compiler extensions required):

| Type | Width | Signed | `size_of` |
|------|-------|--------|-----------|
| `i128` | 128-bit | yes | 16 |
| `u128` | 128-bit | no | 16 |
| `i256` | 256-bit | yes | 32 |
| `u256` | 256-bit | no | 32 |

Wide integers support all standard arithmetic (`+`, `-`, `*`, `/`, `%`) and comparison operators (`==`, `!=`, `<`, `>`, `<=`, `>=`). Values are constructed using the type name as a function:

```gray
mut a i128 = i128(42)
mut b i128 = i128(100)
mut c i128 = a + b          // i128 addition
println(c)                   // prints "142"
println(type_of(c))          // "i128"
println(size_of(i128))       // 16

mut x i64 = cast(c, i64)           // cast back to i64
mut s string = string(c)     // convert to string
```

Wide integers use the same overflow-checked arithmetic as `i64` and `u64`; overflow produces a runtime panic, unless the operation is a `wrap_add`, `wrap_sub`, `wrap_mult` or `wrap_div` call.


#### 3.1.7 Pointer Type (`^Type`)

The pointer type `^Type` represents a memory address pointing to a value of `Type`.

| Syntax | Meaning |
|--------|---------|
| `^i64` | Pointer to an `i64` |
| `^MyStruct` | Pointer to a `MyStruct` |
| `addr(x)` | Get the address of `x` |
| `p^` | Dereference pointer `p` |

```gray
mut x i64 = 42
mut p ^i64 = addr(x)
println(p)   // 0x16d1ab9f8, prints the address as hex
println(p^)  // 42, explicit dereference reads the pointee
p^ = 100
println(x)   // 100
```

Printing a pointer value (`println(p)`, `print(p)`, etc.) outputs the address in hex (`0x...`) when non-nil and `nil` when null. Use `p^` to access the pointee.

Dereferencing a `nil` pointer causes a runtime panic.

`nil` is assignable anywhere a pointer type is expected — variable initialization, assignment, struct fields, and function call arguments (including struct function calls and default parameter values):

```gray
do make_node(parent ^Node) -> ^Node {
    n = new(Node)
    return n
}

root = make_node(nil)  // OK: nil satisfies the ^Node parameter
```

**Const-sourced pointers:** `addr()` can be called on a const-declared variable. The resulting pointer allows reading the value, but the compiler rejects any attempt to write through it (`p^ = ...`, `p^.field = ...`, `p.field = ...`, `p^ += ...`). This protection follows the pointer wherever it goes — if `q = p` and `p` points to a const-declared variable, `q` inherits the restriction, and so does a pointer read back out of a function's return value, a struct field, an array element, or a map value. Passing such a pointer to a function that writes through that parameter is rejected at the call. This matches the behavior of `ref()` on const sources — the address is safe to take, the mutation is not.

```gray
const x i64 = 42
mut p = addr(x)
println(p^)     // 42 — reading is allowed
p^ = 99         // ERROR — writing through a const-sourced pointer
mut q = p
q^ = 99         // ERROR — const origin propagates through assignment
```

**Pointer aliasing:** Calling `addr()` more than once on the same variable produces pointers that all refer to the same memory. Changing the value through one pointer changes it for all of them. In multithreaded code, protect shared variables with `sync.lock()` to avoid data races.

```gray
mut x i64 = 10
mut p1 = addr(x)
mut p2 = addr(x)
p1^ = 99
println(p2^)    // 99 — p1 and p2 point to the same variable
```

**Raw pointers with `raw()`:** `raw()` takes the address of a variable just like `addr()`, but returns a **raw pointer** — an unsafe pointer with no safety guards. Dereferences skip the nil-check panic, and the compiler does not enforce const-source write protection. The same argument rules apply — `raw()` requires a variable, field, or index expression (not a literal or call result), and cannot take the address of a map index or a dynamic `[T]` array element.

```gray
const x i64 = 42
unsafe {
    mut p = raw(x)
    p^ = 99           // allowed — raw() bypasses const-source protection
    println(p^)        // 99

    mut q ^i64 = raw(x)
    // q^ dereference has no nil-check — if q were nil, behavior is undefined
}
```

`raw()` is considered unsafe and is intended for performance-critical code where nil checks are a measurable overhead and the programmer guarantees pointer validity. Prefer `addr()` in all other cases. `raw()` may only appear inside an `unsafe` block or an unsafe function (see 11.7).

> 💡 **Tip:** You can dereference directly on a call result without storing the pointer first. `new(Foo)^` allocates a `Foo` and immediately gives you the value, handy when a function returns `^Type` and you want the value right at the call site: `return new(Foo)^` or `mut val = make_thing()^`.

> 💡 **Tip:** The dot operator (`.`) automatically dereferences pointers to structs. If `p` is a `^MyStruct`, writing `p.field` is equivalent to `p^.field`. This auto-dereference applies to field access and struct function calls but does **not** apply in other contexts. For example, `println(p)` prints the address, and `return p` returns the pointer itself. Use explicit `p^` when you need the pointee value rather than field access.

#### 3.1.8 Sized Types

These rules decide the type of every number value and where it may go. They
are the same in every position a value can be written.

**Literals take their type from context.** A number literal — or an expression
built only from number literals, such as `200 + 100 - 50` or
`1 bit_shift_left 9` — has no type of its own until something gives it one:

- the slot it is stored into (see below): `mut b u8 = 200` makes `200` a `u8`;
- the other operand of a binary operator: in `x == 0.1` with `x f32`, `0.1` is an `f32`;
- the target of a `cast` it is the operand of: in `cast(1.0e300, f32)`, the literal is an `f32`.

Otherwise it becomes an `i64`, or an `f64` if it contains a decimal literal.
An expression made only of literals is computed exactly (up to 256 bits)
before it takes its type, so `mut a u8 = 200 + 100 - 50` stores `250`. A literal
must fit the type it takes, so `mut b u8 = 300`, `mut n u8 = -1`, and
`mut f f32 = 1.0e300` do not compile. An integer literal fits in the range
-2^255 up to 2^256 - 1. An array, map or struct literal passes its element, key, value and
field types down to each entry, so `mut xs [i8] = {a, 7}` makes `7` an `i8`.

**Every slot converts a value the same way.** A slot is any place a value is
stored: a variable declaration, a reassignment, a compound assignment `x op= v`
(`v` is checked as `x`'s type), an element, map key or map value, a pointer's
target, a field, a struct literal field, a field or parameter default, an enum
payload, a `when` arm (checked as the subject's type), each position of a
multi-value declaration, an array or map literal entry, a call argument (user,
struct and func-typed functions, builtins and stdlib functions), a `return`
value, an array or string index (an `i64`), a map index (the key type), and a
`range()` bound or step (an `i64`, or the widest wide integer type among its
bounds). A value of type `S` stored into a slot of type `T`:

| `S` to `T` | Example | Result |
|---|---|---|
| the same type | `i32` to `i32` | allowed |
| wider, same signedness | `i32` to `i64`, `u8` to `u16`, `f32` to `f64` | allowed |
| unsigned to strictly wider signed | `u32` to `i64` | allowed |
| integer to float | `i64` to `f64` | allowed |
| narrower | `i64` to `i32`, `u64` to `u8`, `i64` to `u8`, `f64` to `f32`, `i128` to `i64` | needs `cast` |
| other signedness, same or greater width | `i64` to `u64`, `u8` to `i8`, `i8` to `u64` | needs `cast` |
| float to integer | `f64` to `i64` | the position's type mismatch error |

An array or map never converts its elements: a `[i64]` value is not a `[u8]`.
A narrowing or signedness-crossing conversion is written with `cast`.

**Binary operators keep their operands' type.** For `+ - * / %`, the bitwise
operators and the comparisons:

- two operands of the same type compute (or compare) at that type: `f32 + f32` is `f32`;
- operands of one signedness and different widths compute at the wider type: `i8 + i32` is `i32`, `i128 + i256` is `i256`;
- a literal operand takes the other operand's type: `x == 0.1` with `x f32` compares as `f32`;
- two literals give a literal (computed exactly, as above);
- `bit_shift_left` and `bit_shift_right` take a count of any integer type, and the result has the left operand's type; a count outside `[0, width - 1]` of that type panics;
- any other pair of typed operands — `i64 + u8`, `i64 + f64`, `u64 == i64` — needs one side converted with `cast`.

Arithmetic is overflow-checked at the result type, whatever expression or
compound assignment it appears in: `xs[0] += 10` on a `[u8]` holding 250 panics,
whether `xs` is a variable, a field, a map value, or reached through a pointer.

#### 3.1.9 Source Location Type (`SourceLocation`)

`SourceLocation` is a compiler-provided struct returned by `here()`. It records where the call appears, filled in at compile time:

| Field | Type | Meaning |
|---|---|---|
| `file` | `string` | source file path |
| `line` | `i64` | line number (1-based) |
| `column` | `i64` | column number (1-based) |

```gray
do main() {
    const loc SourceLocation = here()
    println("${loc.file}:${loc.line}:${loc.column}")
}
```

### 3.2 Composite Types

#### 3.2.1 Arrays

Arrays are ordered collections of elements of the same type.

**Dynamic arrays** have variable length:

```gray
mut numbers [i64] = {1, 2, 3, 4, 5}
mut empty [string] = {}
```

**Fixed-size arrays** have a length specified at declaration:

```gray
const fixed [i64, 3] = {10, 20, 30}
```

Fixed-size arrays must be declared with `const`. Providing fewer values than the declared size is permitted; providing more values than the declared size is an error.

```gray
const a [i64, 5] = {1, 2, 3}           // OK (3 of 5 slots used, remaining zero-initialized)
const b [i64, 5] = {1, 2, 3, 4, 5, 6}  // Error: 6 values exceeds size of 5
```

The size specifier `N` may also be a compile-time integer constant of any integer type (`i8`–`i64`, `u8`–`u64`). The constant must be declared before the array and must resolve to a value greater than zero.

```gray
const SIZE i64 = 4
const buf [u8, SIZE] = {0x01, 0x02, 0x03, 0x04}
```

**Multi-dimensional arrays**:

```gray
mut matrix [[i64]] = {{1, 2}, {3, 4}}
mut cube [[[i64]]] = {{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}}
```

Array indexing is zero-based. Accessing an index outside the valid range produces a runtime error.

#### 3.2.2 Maps

Maps are unordered collections of key-value pairs. The `map` keyword is optional — `[K:V]` and `map[K:V]` are identical:

```gray
mut ages [string:i64] = {
    "alice": 30,
    "bob": 25
}
mut empty [string:i64] = {:}  // Empty map

// Long form is also valid:
mut scores map[string:i64] = {"math": 95}
```

> 💡 **Tip:** Empty maps use `{:}`, not `{}`. The `{}` literal is an empty array; the colon is the tell!

```gray
mut arr [i64] = {}       // Empty array
mut m [string:i64] = {:}  // Empty map
```

**Bracket disambiguation:**

| Syntax    | Meaning                   | Example                   |
|-----------|---------------------------|---------------------------|
| `[T]`     | Dynamic array of `T`      | `[i64]`                   |
| `[T,N]`   | Fixed-size array of `T`   | `[i64,3]`                 |
| `[K:V]`   | Map from `K` to `V`       | `[string:i64]`            |

Maps must be declared with `mut`. Declaring a map with `const` is a compile-time error. If the keys are known at compile time, use a struct instead.

Keys must be of a hashable type: an integer or float type, `string`, `bool`, or `char`.

Accessing a key that does not exist produces a runtime error.

#### 3.2.3 Structs

Structs are user-defined composite types with named fields.

```gray
const Point struct {
    x i64
    y i64
}

const Person struct {
    name string
    age i64
    active bool
}
```

> 💡 **Tip:** Struct and enum declarations must be at the top level of a file, never inside a function or block. Fields go on separate lines or, on one line, are separated by `;`. This is intentional. Unlike functions and control flow, structs and enums define *types*, not logic. Types belong where they are visible, nameable, and reusable. Burying a type inside a function makes it invisible to the rest of your program and harder to find when reading code.

A field may be a fixed-size array (`[T,N]`), the same spelling used for a local `const f [T,N]`. Its length never changes: `arrays.append`, `prepend`, `insert_at`, `remove`, `remove_at`, `remove_first`, `remove_last`, `clear`, and `deduplicate` are not available on it, whether called directly or through a member-expression chain like `o.inner.items`. Reading and writing individual elements works as long as the containing instance is `mut`. A struct literal that under-initializes the field zero-fills the rest; it cannot hold more entries than its length — the same rules as a local fixed-size array.

```gray
const Buffer struct {
    data [u8, 256]
}
```

#### Recursive Structs

A struct may reference itself through a **pointer field**. Value-type self-reference is rejected at compile time.

```gray
const Node struct {
    val  i64
    next ^Node   // OK: pointer field
}

// Value-type self-reference is an error:
const Bad struct {
    val  i64
    next Bad     // error: struct 'Bad' cannot contain itself by value; use a pointer field '^Bad'
}
```

To traverse a recursive struct, dot notation automatically dereferences pointer fields with no explicit `^` required. The `^` suffix is also accepted if preferred:

```gray
mut a = new(Node)
mut b = new(Node)
a.val  = 1
b.val  = 2
a.next = b

println(a.val)        // 1
println(a.next.val)   // 2, implicit dereference
println(a.next^.val)  // 2, explicit dereference (also valid)
```

Mutual recursion through pointer fields is supported. Both structs must use pointer fields (`^Type`) to reference each other; value-type mutual reference is rejected at compile time.

#### Nesting Limit

A struct or tagged enum may span at most 64 levels. Each struct, tagged enum, array, and map held by value inside another counts as one level; a pointer ends the count. Types that reach each other through arrays or maps count together.

Struct instantiation uses named field syntax:

```gray
mut origin Point = Point{x: 0, y: 0}
mut p Point = Point{}  // Zero-initialized: x=0, y=0
```

#### Default Field Values

Struct fields may specify a default value using `= expr` after the type. When a struct is created with `new()` or a struct literal that omits a field, the default value is used instead of zero-initialization.

```gray
const Config struct {
    host string = "localhost"
    port i64 = 8080
    verbose bool = false
}

do main() {
    mut c = new(Config)       // c.host = "localhost", c.port = 8080, c.verbose = false
    mut c2 = Config{port: 3000}  // c2.host = "localhost", c2.port = 3000, c2.verbose = false
}
```

Grouped fields share the same default:

```gray
const Point struct {
    x, y i64 = 0
    z i64 = 1
}
```

Fields without a default value remain zero-initialized when omitted.

`#json` structs cannot have default field values. They are data-only and always zero-initialized from JSON input.

Fields are accessed using dot notation:

```gray
mut x_value i64 = origin.x
origin.x = 10  // Modification (if variable is mut)
```

#### 3.2.4 Enums

Enums define a type with a fixed set of named values.

**Integer enums** (default, auto-incrementing from 0):

```gray
const Direction enum {
    NORTH    // 0
    EAST     // 1
    SOUTH    // 2
    WEST     // 3
}
```

**Explicit values** can be assigned to enum variants. Subsequent variants without an explicit value auto-increment from the last:

```gray
const Foobar enum {
    BAZ = 10    // 10
    QUX         // 11
    QUUX = 50   // 50
    CORGE       // 51
}
```

Enum values are `i64`. An explicit value outside the `i64` range is a compile-time error, and a variant that follows `9223372036854775807` is a compile-time error instead of wrapping.

> 💡 **Tip:** Enum variants go on separate lines or, on one line, are separated by `;`, as in `const Color enum { RED; GREEN; BLUE }`.

> 💡 **Tip:** Enums are not integers. Even though integer enums are backed by numeric values under the hood, you cannot compare an enum variable with an integer (`d == 0`), assign an integer to an enum variable (`d = 2`), or perform arithmetic on enum values. Enums can only be compared with values of the same enum type using `==` and `!=`. Use `Direction.NORTH`, `.NORTH`, or another `Direction` variable — never a raw number. The same holds in the other direction: an enum value does not convert implicitly to an integer or, for a string-backed enum, to a `string` (assignment, arguments, returns, collection elements, `+=`, and `==` against a `string` are all rejected). Use `cast(Direction.NORTH, i64)` to get the underlying integer value.

> 💡 **Tip:** If you genuinely need to compare an enum value against an integer, use `cast()` to bridge the gap: `if cast(Direction.NORTH, i64) == 0 { ... }`. You can also cast the other way: `cast(0, Direction)`.

**Printing enum values** depends on the enum's backing:

| Enum kind | `println(value)` prints |
|-----------|--------------------------|
| Plain integer-backed (default) | The underlying integer (e.g. `0` for the first variant) |
| String-backed | The variant's string value (e.g. `"todo"`) |
| `#error_code`-tagged (and `ErrorCode` itself) | The variant's name (e.g. `"PAYMENT_DECLINED"`) — see [Section 10.5](#105-errorcode) |

```gray
const Color enum { RED; GREEN; BLUE }
println(Color.RED)              // "0" — plain enums print their integer

const Status enum { TODO = "todo"; DONE = "done" }
println(Status.TODO)            // "todo" — string enums print their string

#error_code
const PaymentErrors enum { PAYMENT_DECLINED; PAYMENT_CANCELED }
println(PaymentErrors.PAYMENT_DECLINED)  // "PAYMENT_DECLINED" — error-code enums print their name
```

Printing a plain enum falls back to its widened integer value — consistent with the earlier tip that a plain enum's underlying value is a real integer under the hood. To get a variant's name, use `names()` (below). String-backed and `#error_code`-tagged enums each carry an obvious human-readable form already (the string literal, or the compiler-owned error-code name table), so those print that instead.

**Flags enums** (powers of 2, annotated with `#flags`):

```gray
#flags
const Permissions enum {
    READ      // 1
    WRITE     // 2
    EXECUTE   // 4
    DELETE    // 8
}
```

A `#flags` enum may have at most 63 variants — one per usable bit of `int64` (bit 63 is the sign bit).

Enum values are accessed using dot notation:

```gray
mut dir = Direction.NORTH
mut status = Status.TODO
```

**Variant names and values:**

Every plain enum (not `#flags`, not tagged) has two generated functions, both in declaration order:

```gray
const TokenKind enum { INT; FLOAT; PLUS }

TokenKind.names()      // {"INT", "FLOAT", "PLUS"}  ([string])
TokenKind.variants()   // {TokenKind.INT, TokenKind.FLOAT, TokenKind.PLUS}  ([TokenKind])

do kind_name(kind TokenKind) -> string {
    return TokenKind.names()[cast(kind, i64)]
}
```

`names()` returns each variant's identifier as written, also for a string-backed enum (`Status.names()` is `{"TODO", "DONE"}`, not the string values). The two arrays line up index for index. Calling either on a `#flags` or tagged enum is a compile error.

`names()` is indexed by declaration position, not by value. `names()[cast(kind, i64)]` is correct only when each variant's value equals its position, as in `TokenKind` above. An enum with explicit values that differ from their positions needs the lookup to go through `variants()`, which lines up with `names()`:

```gray
const Level enum { LOW = 10; MID = 5; HIGH = 1 }

do level_name(level Level) -> string {
    mut found string = ""
    for index in range(0, len(Level.variants())) {
        if Level.variants()[index] == level {
            found = Level.names()[index]
        }
    }
    return found
}
```

**Implicit enum selector (`.VARIANT`):**

When the expected enum type is known from context, you can use the shorthand `.VARIANT` instead of the full `EnumName.VARIANT`. The compiler resolves the enum type automatically.

```gray
// Variable declaration with type annotation
mut dir Direction = .NORTH

// Assignment
dir = .SOUTH

// Function arguments
do move(d Direction) -> i64 { return 0 }
move(.EAST)

// When/is branches
when dir {
    is .NORTH { println("north") }
    is .SOUTH { println("south") }
    default { println("other") }
}

// Comparisons
if dir == .WEST { println("west") }

// Return statements
do get_dir() -> Direction { return .NORTH }

// Struct literal fields
const Config struct {
    dir Direction
}
mut c = Config{ dir: .EAST }

// Array literals
mut dirs [Direction] = {.NORTH, .SOUTH}
```

The full `EnumName.VARIANT` form is always valid and is required when no type context is available.

**Tagged Enums (Variants with Data):**

Enum variants can carry associated data (payloads), making the enum a tagged union. A variant's payload is declared with positional types in parentheses:

```gray
const Shape enum {
    Circle(f64)
    Rect(f64, f64)
    Point
}
```

An enum becomes a tagged union if ANY variant has a payload. Variants without payloads (like `Point` above) are plain tag-only variants. Payloads and explicit values (`= 5`) are mutually exclusive per variant. String enums and `#flags` enums cannot have payloads.

**Construction:**

Tagged enum values are constructed by calling the variant with arguments:

```gray
mut s Shape = Shape.Circle(3.14)
mut r Shape = Shape.Rect(10.0, 20.0)
mut p Shape = Shape.Point
```

The implicit selector syntax also works with tagged constructors:

```gray
mut s Shape = .Circle(3.14)
```

**Destructuring with `when/is`:**

Use pattern destructuring in `when/is` to extract payload values. Use the fully-qualified form:

```gray
when shape {
    is Shape.Circle(radius) {
        println("Circle with radius ${radius}")
    }
    is Shape.Rect(w, h) {
        println("Rectangle ${w} x ${h}")
    }
    is Shape.Point {
        println("Just a point")
    }
}
```

The implicit selector form (dot-prefix) also works:

```gray
when shape {
    is .Circle(r) { println("radius: ${r}") }
    is .Rect(w, h) { println("${w}x${h}") }
    is .Point { println("point") }
}
```

The number of bindings in a pattern must match the variant's payload count. `#strict` exhaustiveness checking works with tagged enums.

#### 3.2.5 Function References

`func` is a type keyword that represents a reference to a named function. Function references are created with `()name` or `ref(name)` and are always `const`. The `func` type is used in parameter declarations, struct fields, arrays, and maps to accept or store callable references.

```gray
do double(n i64) -> i64 { return n * 2 }
const f = ()double
f(5)   // 10
```

A typed `func` signature specifies parameter and return types:

```gray
do apply(x i64, f func(i64) -> i64) -> i64 {
    return f(x)
}
```

See [§7.6 Function References](#76-function-references) for full documentation including calling conventions, parameter usage, and struct field storage.

### 3.3 Type Inference

Grayscale is a statically-typed language with type inference. The type of every variable is known at compile time, and explicit type annotations are optional in most contexts when the compiler can determine the type from the initializer.

Type inference works with:

1. **Standalone literals** - The type is inferred from the literal value
2. **Function return values** - The variable's type is inferred from the function's return type
3. **Struct literals** - The type is known from the struct name
4. **Built-in constructors** - `new(Type)` (returns `^Type`) and `copy(value)`
5. **Multiple return values** - Each variable's type is inferred from the corresponding return type
6. **`mut` array and map literals of primitives** - `[T]` is inferred from the element type, `map[K:V]` from the first pair

> 💡 **Tip:** Array and map literal inference applies only to `mut` declarations whose elements
> are all primitives (integer and float types, `string`, `bool`, `char`) — for maps, both
> keys and values must be primitive. Empty literals (`{}`, `{:}`), `const` declarations, and
> literals containing structs, enums, pointers, or nested containers still require an explicit
> annotation (e.g. `mut arr [Point] = {Point{x: 1, y: 2}}`).

> ⚠️ **File-scope `const` declarations** of primitive types and arrays require explicit type annotations. Type inference for `const` is only supported inside function bodies. For example, `const MAX_SIZE i64 = 100` is required at file scope, while `const x = 42` is valid inside a function.

```gray
// Inferred from literals
mut x = 42                    // Inferred: i64
mut name = "Alice"            // Inferred: string
mut pi = 3.14                 // Inferred: f64
mut flag = true               // Inferred: bool

// Explicit annotations are always accepted
mut y i64 = 42                // Explicit: i64

// Inferred from function return type
do sum(a i64, b i64) -> i64 {
    return a + b
}
mut result = sum(1, 2)        // Inferred: i64
println(type_of(result))        // Output: i64

// Inferred from struct literal
const p = Point{x: 1, y: 2}    // Inferred: Point

// Inferred from built-in constructors
mut val = new(Person)         // Inferred: ^Person (pointer)
mut dup = copy(val^)          // Inferred: Person (copy() needs a value, not a pointer)

// mut array/map literals of primitives are inferred
mut arr = {1, 2, 3}                 // Inferred: [i64]
mut letters = {'a', 'b', 'c'}       // Inferred: [char]
mut scores = {"alice": 10, "bob": 7} // Inferred: map[string:i64]
mut fixed [Point] = {Point{x: 1, y: 2}}  // Explicit: non-primitive elements

// Multiple return values
do divide(a, b i64) -> (i64, i64) {
    return a / b, a % b
}
mut quotient, remainder = divide(10, 3)  // Both inferred: i64
```

Explicit type annotations are generally optional but can be used for clarity or documentation. The exceptions are file-scope `const` declarations of primitive types and arrays, and any `const` or non-primitive array/map literal, which always require explicit type annotations.

> 💡 **Tip:** You don't need to write the type if the compiler can figure it out, but adding it never hurts for readability. At file scope, `const` declarations of primitives and arrays always need the type.

### 3.4 Type Conversions

Explicit type conversions are performed with `cast`, `string()`, and `char()`:

```gray
mut i i64 = cast('A', i64)   // 65 - char to i64 (code point)
mut f f64 = cast(42, f64)    // 42.0 - i64 to f64
mut s string = string(123)   // "123" - i64 to string
mut c char = char(65)        // 'A' - i64 to char
```

Conversions that would lose information or are invalid produce check-time or runtime errors.

#### 3.4.1 The `cast` Keyword

The `cast` keyword provides explicit type conversion for values and arrays:

```gray
mut small u8 = cast(42, u8)
mut truncated i64 = cast(3.7, i64)     // 3
mut text string = cast(123, string)    // "123"
mut parsed i64 = cast("42", i64)       // 42
```

A string cast to an integer or float type is parsed at runtime; a string that is not a number panics.

For array conversions, `cast` converts each element to the target element type:

```gray
mut ints [i64] = {1, 2, 3}
mut bytes [u8] = cast(ints, [u8])
```

Range constraints are enforced at runtime (e.g., `u8` values must be 0-255).

> 💡 **Tip:** `cast` truncates floats to integers, it does not round. `cast(3.9, i64)` gives `3`, not `4`.

### 3.5 Type Aliases

The `alias` keyword creates an interchangeable name for an existing type:

```gray
alias Meters = f64
alias Vec2 = Point
alias Names = [string]
alias Lookup = map[string:i64]
```

**Rules:**

- **File-scope only** — aliases cannot be declared inside functions.
- **Public by default** — prefix with `private` to restrict to the declaring file.
- **Erased at compile time** — aliases produce no runtime overhead. `type_of()` returns the underlying type name.
- **Transitive** — aliases can chain: `alias A = i64` then `alias B = A` resolves `B` to `i64`.
- **Can alias:** primitives, structs, enums, arrays (`[T]`), maps (`map[K:V]`), and pointers (`^T`).
- **Cannot alias:** module-qualified types (`mod.Type`) or `generic`.
- **The alias name may not be a reserved type name or a builtin function name** — `alias i64 = f64` and `alias println = i64` are both rejected, the same way a struct or enum by those names is.

Aliases are fully interchangeable with the underlying type:

```gray
alias Meters = f64

do main() {
    mut d Meters = 10.5
    println(type_of(d))   // "f64"
    println(d + 1.0)      // 11.5
}
```

Struct and enum aliases work with constructors and member access:

```gray
const Point struct {
    x i64
    y i64
}
alias Vec2 = Point

const Color enum {
    RED
    GREEN
    BLUE
}
alias Hue = Color

do main() {
    mut p Vec2 = Point{x: 1, y: 2}
    mut c Hue = Hue.RED
}
```

Private aliases restrict access to the declaring file:

```gray
private alias InternalID = i64
```

#### 3.5.1 Distinct Aliases

A plain alias is another name for the same type. Prefixing it with `distinct` declares a type with the same representation as its target that the compiler treats as a different type:

```gray
distinct alias UserId = i64
distinct alias OrderId = i64

do delete_user(id UserId) { }

do main() {
    mut user UserId = 5
    mut order OrderId = 7
    delete_user(user)                  // ok
    delete_user(order)                 // error: expected UserId, got OrderId
    delete_user(cast(order, UserId))   // explicit conversion, ok
}
```

**Rules:**

- **Primitive targets only** — `i8`..`i256`, `u8`..`u256`, `f32`, `f64`, `bool`, `char`, and `string`, or a plain alias of one. A `distinct alias` of a struct, enum, array, map, pointer, or other type is a compile-time error; so is `generic`, as for any alias.
- **Prefix order** — `private distinct alias InternalId = i64`. `distinct` comes directly before `alias`.
- **No implicit conversion** — a distinct type is not assignable to or from its target, or any other distinct type, including another `distinct alias` of the same target. Assigning, passing, returning, or storing the wrong type is the ordinary type mismatch error.
- **Literals** — a literal of a compatible kind is accepted: `mut user UserId = 5`, `mut label Name = "ada"`. The literal is range-checked against the underlying type.
- **`cast`** — `cast` is the only conversion, in both directions: `cast(user, i64)`, `cast(n, UserId)`, `cast(user, OrderId)`.
- **Operators** — arithmetic, bitwise, and comparison operators between two values of the same distinct type are allowed, and arithmetic yields that distinct type (a comparison yields `bool`). Mixing a distinct type with its target or another distinct type is a type error; a literal on the other side takes the distinct type.
- **No runtime cost** — a distinct type is erased to its target's C type, with the same overflow and range checking as the target.
- **`type_of()`** returns the distinct type's name: `type_of(user)` is `"UserId"` and `type_of(order)` is `"OrderId"`. A plain alias is erased, so `type_of()` returns its target's name.
- **Indexing** — a distinct integer may index an array or string: `items[user_index]` needs no `cast`. Indexing reads the value without converting it to another type.
- **Generics** — a distinct type is a valid type argument, and a generic function over it sees the distinct type.

---

## 4. Variables and Constants

### 4.1 Variable Declarations

Variables are mutable by default. The `mut` keyword is accepted but optional:

```gray
x i64 = 42              // mutable (default)
mut x i64 = 42          // also mutable (explicit, accepted)
name = "hello"          // mutable, type inferred
result, err = func()    // mutable, multi-return inferred
```

Variables declared this way:
- Can be reassigned after declaration
- Are scoped to their containing block

Several names can be declared on one line. A type written after the last name applies to every name:

```gray
x, y, z i64 = 1, 2, 3      // one value per name
mut a, b = "hi", 4         // types inferred separately
x, y, z i64                // zero-initialized (warns for each name)
ok, done, ready = false    // one value for every name
lo, hi i64 = pair()        // a call returning two values
```

N names take N values, no value (a type is required), one value for every name, or one call returning N values. A different number of values is an error, and per-name types (`x i64, y f64 = 1, 2.0`) are not allowed with a list of values.

A declaration with a type annotation but no value is allowed and zero-initializes the variable (`0`, `0.0`, `""`, `false`, and so on). Because a dropped `= value` is easy to miss, the compiler emits a warning in that case:

```gray
count i64          // warning: 'count' declared with no value — defaults to 0
count i64 = 0      // no warning; the zero value is explicit
```

Like all warnings, it can be suppressed with `-q W1004` or `-q all`. `const` declarations always have a value.

### 4.2 Constant Declarations

Constants are declared using the `const` keyword:

```gray
const PI f64 = 3.14159
const MAX_SIZE i64 = 100
const origin = Point{x: 0, y: 0}
const LOW, HIGH i64 = 1, 99     // several constants on one line
```

> ⚠️ At file scope, `const` declarations of primitive types (integer and float types, `string`, `bool`, `char`) and arrays require explicit type annotations. Struct literals and enum values can still be inferred. Inside function bodies, type inference works for all `const` declarations. A `const` initializer must be a compile-time value and may not contain a function call (a compile-time error, at file scope or inside a function body). A file-scope `mut` may not contain a function call either; to initialize from a function's return value, declare a `mut` inside a function body.

### 4.3 Mutability

The `mut` keyword allows modification and **ensures the value itself is mutable**:

```gray
mut arr [i64] = {1, 2, 3}
arr[0] = 10  // OK
arr = {4, 5, 6}  // OK
```

When assigning from a function return or other source, `mut` automatically makes the value mutable. There is no need to use `copy()` to obtain a mutable version:

```gray
do get_data() -> [i64] {
    return {1, 2, 3}
}

mut arr = get_data()  // arr is mutable
arrays.append(arr, 4)  // OK - can modify directly

const fixed [i64, 3] = {1, 2, 3}  // fixed is immutable
arrays.append(fixed, 4)           // ERROR - cannot modify const
```

### 4.4 Scope

Variables and constants are block-scoped. A block is delimited by braces `{}`.

Inner scopes may declare variables that shadow outer scope variables:

```gray
mut x i64 = 10
if true {
    mut x i64 = 20  // Shadows outer x
    // x is 20 here
}
// x is 10 here
```

### 4.5 Return Value Handling

**All return values must be handled.** If a function returns a value, you must either assign it to a variable or explicitly discard it with the blank identifier `_`. Silently ignoring a return value is not permitted.

#### Fallible Functions

Some functions return a `(T, Error)` tuple; these are **fallible functions**. They require destructuring. Destructuring makes the choice — inspect the error or explicitly discard it — visible in the code:

```gray
// Correct: handle the error
mut content, err = io.read_file("data.txt")
if err != nil {
    panic(err)
}

// Correct: explicitly discard the error when you know it won't fail
mut content, _ = io.read_file("data.txt")

// Wrong: single-var assignment from a fallible function
mut content = io.read_file("data.txt")  // error: use destructuring for fallible functions
```

#### Blank Identifier

The blank identifier `_` discards a return value you don't need:

```gray
// Discard the second return value
mut value, _ = get_pair()

// Discard multiple values
const _, middle, _ = get_triple()

// Discard error intentionally
mut data, _ = json.decode(raw)
```

The blank identifier:
- Cannot be read from (it discards the value)
- Can be used multiple times in the same assignment
- Works with both `mut` and `const` declarations

> 💡 **Tip:** Use `_` to make it clear you are intentionally ignoring a value. It documents your intent right in the code.

---

## 5. Expressions

### 5.1 Primary Expressions

#### 5.1.1 Array Literals

```gray
{1, 2, 3}
{"a", "b", "c"}
{}   // Empty array (not to be confused with {:} which is an empty map)
```

All elements in an array literal must be the same type. Mixed-type literals are rejected at compile time:

```gray
{1, "two", 3}   // error: mixed types in array literal
```

#### 5.1.2 Map Literals

See [Section 3.2.2](#322-maps) for map literal syntax, including the `{:}` empty map literal.

#### 5.1.3 Struct Literals

```gray
Point{x: 10, y: 20}
Person{name: "Alice", age: 30, active: true}
Point{}  // Zero-initialized
```

### 5.2 Operators

#### 5.2.1 Arithmetic Operators

| Operator | Description | Operand Types | Result Type |
|----------|-------------|---------------|-------------|
| `+` | Addition | `i64`, `i64` | `i64` |
| `+` | Addition | `f64`, `f64` | `f64` |
| `+` | Concatenation | `string`, `string` | `string` |
| `-` | Subtraction | `i64`, `i64` | `i64` |
| `-` | Subtraction | `f64`, `f64` | `f64` |
| `*` | Multiplication | `i64`, `i64` | `i64` |
| `*` | Multiplication | `f64`, `f64` | `f64` |
| `/` | Division | `i64`, `i64` | `i64` (truncated) |
| `/` | Division | `f64`, `f64` | `f64` |
| `%` | Modulo | `i64`, `i64` | `i64` |

Division by zero produces a runtime error.

`+` also concatenates two `string` operands, producing a new `string`. Both
operands must be strings; mixing a string with any other type is an error
(use string interpolation or `fmt.format()` to build strings from other types).
`+=` appends to a mutable string.

#### 5.2.2 Comparison Operators

| Operator | Description |
|----------|-------------|
| `==` | Equal |
| `!=` | Not equal |
| `<` | Less than |
| `>` | Greater than |
| `<=` | Less than or equal |
| `>=` | Greater than or equal |

Comparison operators return `bool`.

Comparison operators only work on primitive types (numeric kinds, `bool`, `char`, `string` for equality, enums) and pointer equality (`==` / `!=` against `nil` or another pointer of the same pointee type). They are not defined on aggregate types:

- Arrays — use `arrays.is_equal(a, b)` for equality.
- Maps — use `maps.is_equal(a, b)` for equality; ordering is not defined on maps.
- Structs — compare individual fields (`a.x == b.x`).
- Pointer arithmetic and ordering are not supported; equality (`==` / `!=`) on pointers is allowed.

#### 5.2.3 Logical Operators

| Operator | Description |
|----------|-------------|
| `&&` | Logical AND (short-circuit) |
| `\|\|` | Logical OR (short-circuit) |
| `!` | Logical NOT |

Logical AND and OR use short-circuit evaluation: the right operand is not evaluated if the result can be determined from the left operand alone.

All three operators require `bool` operands. There is no truthiness: integers, floats, chars, pointers, strings, arrays and structs are rejected as operands of `&&`, `||` and `!`. Write the comparison explicitly, such as `count != 0` or `ptr != nil`.

#### 5.2.4 Membership Operators

| Operator | Description |
|----------|-------------|
| `in` | Membership test |
| `not_in` | Non-membership test |
| `!in` | Non-membership test (shorthand for `not_in`) |

```gray
if 3 in numbers { ... }
if "key" not_in map { ... }
if x in range(0, 10) { ... }
if 10 !in range(0, 10) { ... }  // Shorthand for not_in
```

#### 5.2.5 Assignment Operators

| Operator | Description |
|----------|-------------|
| `=` | Assignment |
| `+=` | Addition assignment (string append when the target is a `string`) |
| `-=` | Subtraction assignment |
| `*=` | Multiplication assignment |
| `/=` | Division assignment |
| `%=` | Modulo assignment |

#### 5.2.6 Increment and Decrement

| Operator | Description |
|----------|-------------|
| `++` | Post-increment |
| `--` | Post-decrement |

```gray
mut x i64 = 5
x++  // x is now 6
x--  // x is now 5
```

#### 5.2.7 Bitwise Operators

Grayscale uses keyword operators for bitwise operations. Symbol alternatives (`&`, `^`, `|`) are unavailable because `^` is the pointer type and dereference sigil and `&` is used for mutable parameters in function signatures.

| Operator | Syntax | Description | Operand Types |
|----------|--------|-------------|---------------|
| `bit_and` | `a bit_and b` | Bitwise AND | integer types and `char` |
| `bit_or` | `a bit_or b` | Bitwise OR | integer types and `char` |
| `bit_xor` | `a bit_xor b` | Bitwise XOR | integer types and `char` |
| `bit_not` | `bit_not a` | Bitwise NOT (complement) | integer types and `char` |
| `bit_shift_left` | `a bit_shift_left n` | Left shift by `n` bits | integer types and `char` |
| `bit_shift_right` | `a bit_shift_right n` | Right shift by `n` bits | integer types and `char` |

`bit_not` is a prefix operator. All others are infix operators. Results have the same type as the operands.

```gray
// Basic operations
mut a i64 = 0b1010
mut b i64 = 0b1100

println(a bit_and b)          // 8  (0b1000)
println(a bit_or  b)          // 14 (0b1110)
println(a bit_xor b)          // 6  (0b0110)
println(bit_not a)            // -11 (bitwise complement)
println(1 bit_shift_left  3)  // 8
println(16 bit_shift_right 1) // 8
```

A common use is flag manipulation with named constants:

```gray
const READ  i64 = 0b001
const WRITE i64 = 0b010
const EXEC  i64 = 0b100

mut perms i64 = READ bit_or WRITE   // set READ and WRITE flags

if perms bit_and READ == READ {
    println("readable")
}
if perms bit_and EXEC == 0 {
    println("not executable")
}

perms = perms bit_xor WRITE         // clear WRITE flag
```

### 5.3 Operator Precedence

From highest to lowest precedence:

1. Parentheses: `()`
2. Prefix/Unary: `!`, `-` (negation), `bit_not`
3. Multiplicative: `*`, `/`, `%`
4. Additive: `+`, `-`
5. Shift: `bit_shift_left`, `bit_shift_right`
6. Membership: `in`, `not_in`
7. Comparison: `<`, `>`, `<=`, `>=`
8. Bitwise: `bit_and`, `bit_or`, `bit_xor`
9. Equality: `==`, `!=`
10. Logical AND: `&&`
11. Logical OR: `||`

### 5.4 Index Expressions

```gray
mut arr [i64] = {10, 20, 30}
mut val i64 = arr[1]  // 20
arr[0] = 100  // Modification

mut str string = "hello"
mut c char = str[0]  // 'h'

mut m map[string:i64] = {"a": 1}
mut v i64 = m["a"]  // 1
```

### 5.5 Member Expressions

```gray
mut p Point = Point{x: 10, y: 20}
mut x i64 = p.x  // 10
p.y = 30  // Modification

mut status Direction = Direction.NORTH  // Enum access
```

### 5.6 Call Expressions

```gray
mut sum i64 = add(1, 2)
mut greeting string = greet("World")
println("Hello!")
```

### 5.7 Range Expressions

```gray
for i in range(0, 10) { }       // 0, 1, 2, ..., 9  (increment)
for i in range(0, 10, 2) { }    // 0, 2, 4, 6, 8    (increment)
for i in range(10, 0, -1) { }   // 10, 9, 8, ..., 1 (decrement)
for i in range(10, 0, -2) { }   // 10, 8, 6, 4, 2   (decrement)
```

Ranges are inclusive of the start value and exclusive of the end value.

A `for` loop over a range gives its variable the type `i64`. When any bound is a `u64`
or a wide integer (`i128`, `u128`, `i256`, `u256`), the range runs in the widest of
them, every bound and the step are checked as that type (see
[Sized Types](#318-sized-types)), and the loop variable has that type. Mixing signedness
(an `i64` bound in a `u64` range, or a `u128` bound of an `i128` range) needs a `cast`.

**Step validation rules:**
- Positive step (or omitted) expects start ≤ end; negative step expects start ≥ end.
  A range that violates this (its step points away from end, e.g. `range(0, 10, -1)`)
  yields no elements.
- When such a range is written entirely with integer **literals** and drives a `for`
  loop (`for _ in range(0, 10, -1)`), the compiler rejects it up front.
  If any operand is a variable, there is no diagnostic — the loop body just never runs.
- `start == end` is always a valid empty range.
- The step is never zero: a literal zero step is rejected, and a zero step that comes from a variable panics at
  runtime where the range is used.

**Storing a range.** `range()` produces a value of type `Range<i64>` (`Range<i128>`,
`Range<u128>`, `Range<i256>` or `Range<u256>` for a wide range) that a local variable
can hold. The variable can be iterated with `for`, checked with `in` / `not_in`, matched
with `is`, copied to another variable and reassigned a range of the same type:

```gray
mut r = range(0, 10)

for i in r { ... }
if x in r { ... }
if x not_in r { ... }
when x {
    is r { ... }
    default { ... }
}

r = range(5, 20, 2)
type_of(r)    // "Range<i64>"
```

A range is three integers kept on the stack; iterating one does not allocate. A `for`
loop copies the range once, so assigning the variable inside the body does not change the
loop. The value of `x` checked against a stored range is an `i64`-compatible integer for
a `Range<i64>`, and the same wide type for a wide range.

`Range<T>` cannot be written as a type. A range cannot be passed to or returned from a
function, stored in a struct field, array or map, indexed, printed, interpolated, compared
or used in arithmetic. `for x in` takes only a range.

---

## 6. Statements

### 6.1 Expression Statements

Any expression can be used as a statement:

```gray
println("Hello")
counter++
do_something()
```

### 6.2 Conditional Statements

#### 6.2.1 If Statements

```gray
if x < 0 {
    println("negative")
} or x == 0 {
    println("zero")
} otherwise {
    println("positive")
}
```

The `or` keyword introduces additional conditions.

The `otherwise` keyword introduces the default case.

`elif` is an alias for `or`, and `else` is an alias for `otherwise`. Both dialects are valid, user's
choice — but the two branch keywords move together, so an `elif` chain must close with `else` and an
`or` chain must close with `otherwise`. See [Section 2.5](#25-keywords).

```gray
if x < 0 {
    println("negative")
} elif x == 0 {
    println("zero")
} else {
    println("positive")
}
```

> 💡 **Tip:** `or`/`otherwise` and `elif`/`else` are identical. Pick whichever reads more naturally to you and stick with it.

### 6.3 Loop Statements

#### 6.3.1 For Loops

```gray
for i in range(0, 10) {
    println("${i}")
}

for (i in range(0, 10)) {
    // Parentheses optional
}
```

Use the blank identifier `_` to iterate by count without needing the loop variable:

```gray
for _ in range(0, 5) {
    // body runs 5 times; loop counter is discarded
}
```

`_` cannot be read inside the loop body. If you need the counter value, use a named variable instead.

#### 6.3.2 For-Each Loops

```gray
mut items [string] = {"a", "b", "c"}
for_each item in items {
    println(item)
}
```

An optional index variable can precede the value variable, separated by a comma:

```gray
for_each i, item in items {
    println("${i}: ${item}")
}
// Output: 0: a, 1: b, 2: c
```

The index variable is always of type `i64` and is zero-based. It works with both arrays and strings. Iterating a string yields one `char` per Unicode codepoint (the same count as `char_count`), and the index is the codepoint position:

```gray
for_each i, ch in "hello" {
    println("${i}: ${ch}")
}
```

The blank identifier `_` can be used in either position:

```gray
for_each _, item in items { ... }   // discard index (same as no index)
for_each i, _ in items { ... }     // index only, discard value
```

**Map iteration** is also supported. With two variables, the first is the key and the second is the value:

```gray
mut ages map[string:i64] = {"alice": 30, "bob": 25}
for_each k, v in ages {
    println("${k}: ${v}")
}

// Single variable iterates keys only
for_each key in ages {
    println(key)
}
```

Maps iterate in insertion order: `for_each` visits entries in the order their keys were first added. Overwriting an existing key keeps its position. A removed key that is added again goes to the end.

**Mutation during iteration:**

- **Arrays:** The loop length is captured when `for_each` begins. Appending to the array during iteration is safe; new elements are added to the array but are not visited by the current loop. The full array (including appended elements) is available after the loop ends. Operations that shift or drop existing elements — `remove_at`, `insert_at`, `clear`, `sort`, and element assignment — are not allowed during iteration and will panic at runtime.
- **Maps:** Modifying a map during `for_each` (inserting or deleting keys) is not allowed and will panic at runtime. Read the map freely, but do not mutate it until the loop completes.

> 💡 **Tip:** You can iterate over an inline array literal directly — no variable needed:
> ```gray
> for_each item in {"a", "b", "c"} {
>     println(item)
> }
> ```
> This works with any element type and supports the index form (`for_each i, item in {...}`) as well.

#### 6.3.3 While Loops

`while` is an alias for `as_long_as`. Both are valid, user's choice.

> 💡 **Tip:** `while` and `as_long_as` are identical. Pick whichever reads more naturally to you and stick with it.

```gray
mut count i64 = 0
as_long_as count < 10 {
    count++
}

// Equivalent:
while count < 10 {
    count++
}
```

#### 6.3.4 Infinite Loops

The `loop` statement creates an infinite loop that runs until explicitly terminated with `break` or `return`:

```gray
loop {
    mut input string = input()
    if input == "quit" {
        break
    }
    println("You said: ${input}")
}
```

### 6.4 Control Flow Statements

#### 6.4.1 Break

The `break` statement terminates the innermost enclosing loop:

```gray
for i in range(0, 100) {
    if i == 5 {
        break
    }
}
```

A loop can take a label written before it, and `break` followed by that label terminates the labeled loop from inside any loop nested in it:

```gray
mut found bool = false
outer: for y in range(0, height) {
    for x in range(0, width) {
        if grid[y][x] == target {
            found = true
            break outer
        }
    }
}
```

A label can go on `for`, `for_each`, `as_long_as` (or `while`) and `loop`; it is a compile error on any other statement. The label must be written on the same line as the `break`. It must name a loop that encloses the statement, in the same function, and it can't repeat the label of an enclosing loop. Labels are not values and live in their own namespace, so a label can share a name with a variable. A `when` is never a target: `break outer` inside a `when` inside the labeled loop leaves the labeled loop.

#### 6.4.2 Continue

The `continue` statement skips to the next iteration of the innermost enclosing loop:

```gray
for i in range(0, 10) {
    if i % 2 == 0 {
        continue
    }
    println("${i}")  // Prints odd numbers only
}
```

`continue` followed by a loop's label skips to the next iteration of that loop, leaving every loop nested inside it:

```gray
outer: for y in range(0, height) {
    for x in range(0, width) {
        if grid[y][x] == 0 {
            continue outer
        }
    }
}
```

#### 6.4.3 Return

The `return` statement exits the current function, optionally returning a value:

```gray
do add(a i64, b i64) -> i64 {
    return a + b
}

do greet() {
    println("Hello")
    return  // Void return
}
```

### 6.5 When Statements (Pattern Matching)

```gray
when x {
    is 1 { println("one") }
    is 2, 3 { println("two or three") }
    is range(4, 10) { println("four to nine") }
    default { println("other") }
}
```

`switch` is an alias for `when` and `case` is an alias for `is`. The two words move together: a
`switch` must use `case` branches and a `when` must use `is` branches. `default` is spelled the same
either way. See [Section 2.5](#25-keywords).

```gray
switch x {
    case 1 { println("one") }
    case 2, 3 { println("two or three") }
    default { println("other") }
}
```

**Allowed condition types:** integer and float types, `string`, `char`, `bool`, and enum types. Float conditions emit a warning about imprecision. Collection types (arrays, maps) are not allowed.

A value matched by more than one branch, including through overlapping `range(...)` patterns, is a compile-time error.

**Strict mode** requires all possible values to be handled:

```gray
#strict
when direction {
    is Direction.NORTH { ... }
    is Direction.EAST { ... }
    is Direction.SOUTH { ... }
    is Direction.WEST { ... }
}
```

When a `when` statement matches on enum values (i.e. one or more `is` branches use `EnumName.VARIANT` patterns) and has no `default` branch, the compiler warns if `#strict` is not present. This warns that exhaustiveness is not being checked. The fix is to either add `#strict` to enforce exhaustive coverage or add a `default` branch. This applies at any nesting depth.

An empty `default {}` branch emits a warning. Unmatched values are silently ignored, which is almost never intentional. Handle the case or drop the `default` branch and use `#strict`.

### 6.6 Ensure Statement

The `ensure` statement specifies a function to call when the enclosing function exits (whether normally or via early return):

```gray
do process_file() {
    ensure cleanup()
    // ... do work ...
    if error_condition {
        return  // cleanup() will be called
    }
    // cleanup() will be called when function ends
}
```

A runtime panic, including a failed `assert`, does not run pending `defer`/`ensure` calls. A panic ends the program, except in a `server` request handler or middleware, where it ends only that request (see [Section 9.17](#917-server-module-server)).

`defer` is an alias for `ensure`. Both are valid, user's choice.

> 💡 **Tip:** `defer` and `ensure` are identical. Pick whichever reads more naturally to you and stick with it.

### 6.7 Or-Return Statement

The `or_return` keyword provides error propagation shorthand for a call whose return tuple ends in `Error` — `(T, Error)` or `(T, U, ..., Error)`:

```gray
do load() -> (string, Error) {
    // Bare or_return: propagates the error with zero values
    mut content = read_file("data.txt") or_return
    mut parsed = json.decode(content) or_return
    return parsed, nil
}

// With custom fallback values:
mut content = read_file("data.txt") or_return "", error(.Unknown, "failed to load")

// Destructuring a call that returns more than one non-error value:
do consume() -> (i64, Error) {
    mut a, b = two() or_return   // two() -> (i64, i64, Error); a, b bound, error propagated
    return a + b, nil
}

// No binding — run the call only for its error:
do run() -> Error {
    do_work() or_return         // propagate on error, otherwise discard the values
    return nil
}
```

When the call returns a non-nil error, `or_return` immediately returns from the enclosing function. Without explicit fallback values it returns zero values for the enclosing function's non-error slots plus the original error. A destructuring `or_return` binds every non-error slot the call returns; a statement with no binding discards them. Both the call and the enclosing function must have `Error` as their last return type.

The `or_panic` keyword aborts instead of propagating. It follows a single-variable declaration whose call returns `(T, Error)`:

```gray
mut port = lookup("port") or_panic
mut n = strconv.to_i64(text) or_panic "config must hold a port number"
```

When the call returns a non-nil error, the program panics with the error's message, or with the string written after `or_panic`. Otherwise the value is bound. Unlike `or_return`, it is legal in `main()` and in functions that return no `Error`. Both `mut` and `const` declarations are accepted.

The `or_default` keyword substitutes fallback values when the call fails:

```gray
mut port = strconv.to_i64(text) or_default 8080
mut low, high = bounds(text) or_default 0, 100
```

On success the call's values are used and the fallbacks are not evaluated. On failure the error is discarded and the fallbacks are used, one per non-error value the call returns, in return order and each of that slot's type. It is legal in `main()` and in functions that return no `Error`, needs a binding (a bare `call() or_default x` is an error), and is rejected on a call that is not fallible. To inspect the error, destructure it instead (`mut x, err = f()`).

---

## 7. Functions

### 7.1 Function Declarations

```gray
do add(a i64, b i64) -> i64 {
    return a + b
}

do greet(name string = "World") -> string {
    return "Hello, ${name}!"
}

do process() {
    // Void function (no return type)
}
```

`fn` is an alias for `do`. Both are valid, user's choice.

```gray
fn add(a i64, b i64) -> i64 {
    return a + b
}
```

> 💡 **Tip:** `fn` and `do` are identical. Pick whichever reads more naturally to you and stick with it.

### 7.2 Parameters

#### 7.2.1 Immutable Parameters

By default, parameters are passed by value and cannot modify the caller's variables:

```gray
do double(x i64) -> i64 {
    return x * 2
}
```

#### 7.2.2 Mutable Parameters

The `&` prefix on a parameter name declares it as mutable (pass-by-reference). The function can modify the caller's variable through the parameter:

```gray
do increment(&x i64) {
    x = x + 1
}

do main() {
    mut val i64 = 5
    increment(val)    // no & at the call site
    println(val)      // 6
}
```

**Rules:**
- `&` goes before the parameter name in the function signature: `do f(&x i64)`.
- At the call site, pass the variable directly — no `&` prefix: `f(val)`.
- Only `mut` variables can be passed to `&` parameters. A `const` variable cannot be passed.
- `&` parameters also accept struct fields (`increment(point.x)`), array elements (`increment(arr[0])`), and map values (`increment(map["key"])`).
- Passing the same location to two `&` parameters of one call (for example `f(x, x)` or `f(arr[0], arr[0])`) is not diagnosed. A variable or struct field passed twice aliases one storage location, so both parameters see each other's writes. For an array element or map value passed twice, each argument is a separate copy written back after the call, so the second write-back overwrites the first and the first parameter's update is lost.
- When the locations are only equal at runtime (for example `addto(arr[i], arr[j])` with `i == j`), the same loss of an update occurs. Do not rely on either outcome.

#### 7.2.3 Grouped Parameters

Multiple parameters of the same type can be grouped:

```gray
do add(a, b i64) -> i64 {
    return a + b
}

do swap(&a, &b i64) {
    mut t i64 = a
    a = b
    b = t
}
```

#### 7.2.4 Default Parameters

Parameters can have default values. A default may be any value assignable to the parameter's type: a primitive (integer and float types, `string`, `bool`, `char`), a struct literal, an array literal, or an enum member. A default whose type is not assignable to the parameter's type is a compile-time error:

```gray
do greet(name string = "World") -> string {
    return "Hello, ${name}!"
}

greet()         // "Hello, World!"
greet("Alice")  // "Hello, Alice!"
```

Multiple parameters may have defaults. When calling, arguments fill left-to-right and any remaining parameters use their defaults:

```gray
do connect(host string, port i64 = 8080, verbose bool = false) {
    if verbose {
        println("Connecting to ${host}:${port}")
    }
}

connect("localhost")              // port=8080, verbose=false
connect("localhost", 3000)        // port=3000, verbose=false
connect("localhost", 3000, true)  // port=3000, verbose=true
```

Default parameters must appear after non-default parameters. A required parameter cannot follow a parameter with a default value:

```gray
do foo(a i64 = 10, b i64) {}   // error: required parameter cannot follow a default parameter
do bar(a i64, b i64 = 10) {}   // OK: required first, then default
```

#### 7.2.5 Named Arguments

When calling a function, arguments can be passed by name using `name: value` syntax. This lets callers provide arguments in any order and skip over defaulted parameters to target specific ones:

```gray
do connect(host string, port i64 = 8080, verbose bool = false) {
    if verbose {
        println("Connecting to ${host}:${port}")
    }
}

connect(host: "localhost", verbose: true)  // port uses default 8080
connect(verbose: true, host: "localhost")  // same — order doesn't matter
connect("localhost", verbose: true)        // positional + named mix
```

**Rules:**

- Positional arguments must come before named arguments. Once a named argument appears, all remaining arguments must also be named:

```gray
add(1, b: 2)     // OK: positional first, then named
add(a: 1, 2)     // error: positional argument after named argument
```

- Named arguments must match a parameter name in the function signature exactly. Unknown names are rejected:

```gray
do add(a i64, b i64) -> i64 { return a + b }

add(a: 1, c: 2)  // error: unknown parameter name 'c' in call to 'add'
```

- A parameter cannot be provided both positionally and by name:

```gray
add(1, a: 2)      // error: parameter 'a' is already provided positionally
```

- Named arguments work with struct functions. For instance dispatch, the self parameter is implicit — only name the non-self parameters:

```gray
const Vec struct {
    x i64
    y i64

    do scale(self Vec, factor i64) -> Vec {
        return Vec{x: self.x * factor, y: self.y * factor}
    }
}

mut v = Vec{x: 2, y: 3}
mut scaled = v.scale(factor: 5)        // instance dispatch: name non-self params
mut also = Vec.scale(self: v, factor: 5)  // static dispatch: name all params
```

- Named arguments are **not supported** for built-in functions (`println`, `len`, `cast`, etc.) or standard library module functions (`strings.to_upper`, `math.sqrt`, etc.):

```gray
println(value: "hello")           // error: named arguments not supported
strings.to_upper(s: "hello")      // error: named arguments not supported
```

### 7.3 Return Types

#### 7.3.1 Single Return Value

```gray
do square(x i64) -> i64 {
    return x * x
}
```

> 💡 **Tip:** If a function returns `^Type`, you can dereference at the call site with `^` to get the value directly without storing the pointer:
> ```gray
> do something() -> ^Foo {
>     mut f = new(Foo)
>     return f
> }
>
> do main() {
>     mut f = something()^   // dereference at call site, f is Foo, not ^Foo
>     println(f)
> }
> ```

#### 7.3.2 Multiple Return Values

```gray
do divide(a, b i64) -> (i64, i64) {
    return a / b, a % b
}

mut quotient, remainder = divide(17, 5)
```

#### 7.3.3 Error Returns

```gray
do parse(s string) -> (i64, Error) {
    if s == "" {
        return 0, error(.Unknown, "empty string")
    }
    return 42, nil
}

mut value, err = parse("test")
if err != nil {
    // Handle error
}
```

#### 7.3.4 Named Return Values

Return values can be given names to document what each position in the return tuple represents. Naming a return value does not implicitly declare a variable — the programmer must still explicitly declare a variable with that exact name in the function body:

```gray
do divide(a, b i64) -> (quotient i64, remainder i64) {
    mut quotient i64 = a / b
    mut remainder i64 = a % b
    return quotient, remainder
}

mut q, r = divide(17, 5)  // q=3, r=2
```

Named returns support grouped types (multiple names sharing one type):

```gray
do get_info() -> (name, city string, age i64) {
    mut name string = "Alice"
    mut city string = "NYC"
    mut age i64 = 30
    return name, city, age
}
```

Named return values must be enclosed in parentheses.

**The `return` statement must reference the named variable itself, not merely an equal or same-typed expression.** Once a return position is named, `return` in that position accepts only the variable declared under that exact name — assigning an equivalent value to a differently-named variable and returning that instead is a compile-time error:

```gray
do square(x i64) -> (result i64) {
    mut result i64 = x * x
    mut other i64 = result
    return other        // error: function must return named variable 'result', not a different expression
}
```

So the names are not purely cosmetic documentation: they constrain what a `return` in that position may name, in addition to documenting the position for callers and tooling (e.g., `gray doc`).

A return position can be named whatever its type is, including a `generic` parameter's name (section 7.9). The named variable is declared in the body with that type:

```gray
do first(T generic, arr [T]) -> (result T) {
    mut result T = arr[0]
    return result
}
```

#### 7.3.5 Void Functions

Functions without a return type return no value:

```gray
do print_greeting() {
    println("Hello!")
}
```

### 7.4 Visibility

By default, every top-level declaration is public. The `private` keyword restricts access to the declaring file, and applies to functions, constants, structs, enums, type aliases, and struct functions:

```gray
// mathlib/mathlib.gray — module name comes from directory

private const MAX_ITERATIONS i64 = 1000

private const Counter struct {
    n i64
}

private const Mode enum {
    FAST
    SLOW
}

private do validate(n i64) -> bool {
    return n > 0
}

do factorial(n i64) -> i64 {
    // Can call private members within the same module
    if !validate(n) { return 1 }
    // ...
}
```

Private members cannot be accessed from other modules:

```gray
import "./mathlib"
mathlib.factorial(5)          // OK - public
// mathlib.validate(5)        // error: private function
// mathlib.MAX_ITERATIONS     // error: private constant
// mathlib.Counter{n: 1}      // error: private struct
// mathlib.Mode.FAST          // error: private enum
```

`import and use` does not change this: a private declaration is not published under its bare name either.

### 7.5 Attributes

Attributes are annotations prefixed with `#` that modify declaration behavior. Attributes are placed on the line(s) immediately before a declaration, either stacked one per line or grouped into a single-line `#[...]` list:

```gray
#doc("A person with a name and age")
#json
const Person struct {
    name string
    age i64
}

// Equivalent, using the single-line container form:
#[doc("A person with a name and age"), json]
const Person struct {
    name string
    age i64
}
```

**Rules:**

- Attributes may be stacked one per line, or written as a single-line `#[a, b, c]` list (see 7.5.6). The stacked and container forms are equivalent and may be mixed on the same declaration. Same-line stacking without the container (`#doc("x") #json`) is not supported.
- Order is irrelevant. `#doc` then `#json` and `#json` then `#doc` produce identical results.
- A given attribute may appear at most once per declaration; do not repeat one.
- Blank lines between attributes and the declaration are allowed.
- Each attribute applies to the immediately following declaration only. It does not skip ahead to find a compatible declaration further down the file.
- Misapplied attributes are rejected. For example, `#json` on a function produces an error; `#json` can only be applied to struct declarations.

#### Available Attributes

| Attribute | Applies To | Description |
|-----------|------------|-------------|
| `#doc("...")` | functions, structs, enums, file-scope variables | Documentation metadata, used by `gray doc` |
| `#json` | structs | Enables JSON serialization for the struct |
| `#flags` | enums | Marks enum as a bitflag set (values are powers of 2) |
| `#error_code` | enums | Contributes the enum's variants to the open `ErrorCode` set (see 10.5) |
| `#strict` | `when` blocks | Requires all enum variants to be handled |
| `#discard` | functions | Allows callers to ignore the return value without a "return value not used" error |
| `#deprecated` / `#deprecated("...")` | functions, structs, enums | Warns at every reference to the item, with an optional replacement message |
| `#test` | functions | Marks a test function, run by `gray test` and stripped from normal builds |
| `#define` | top-level `const` declarations of a primitive type | Lets `-define:NAME=VALUE` override the constant's value at build time |

#### 7.5.1 `#doc` Attribute

The `#doc` attribute adds documentation metadata to functions, structs, enums, and file-scope variables. Used by the `gray doc` command to generate documentation.

```gray
#doc("Adds two integers and returns the sum")
do add(a i64, b i64) -> i64 {
    return a + b
}

#doc("Represents a 2D point")
const Point struct {
    x i64
    y i64
}

#doc("Maximum number of retries before giving up")
const MAX_RETRIES i64 = 5
```

#### 7.5.2 `#json` Attribute

The `#json` attribute marks a struct for JSON serialization and deserialization. The compiler generates all marshaling and unmarshaling code automatically, with no manual encoding/decoding calls and no error juggling at every step. Just annotate the struct and use `json.parse()` / `json.encode()`.

```gray
import @json

#json
const User struct {
    name string
    age i64
    active bool
}

do main() {
    // Parse a JSON string directly into a typed struct
    mut u User = json.parse("{\"name\": \"Alice\", \"age\": 25, \"active\": true}")
    println(u.name)            // Alice

    // Serialize back to JSON, fields are mapped automatically
    println(json.encode(u)) // {"name": "Alice", "age": 25, "active": true}
}
```

`json.parse()` returns a fully typed struct (or array of structs), and `json.encode()` accepts any `#json` struct and returns a string. The compiler knows the struct layout at compile time, so it generates field-by-field serialization code directly with no reflection, no runtime schema lookup, and no intermediate map step.

By default, a field's JSON key is its Grayscale name. A field can serialize under a different key with a trailing tag, the same backtick-string spelling Go and Odin use:

```gray
#json
const User struct {
    name string `json:"Name"`
    age  i64    `json:"Age"`
}
```

`json.encode()`/`json.parse()` then use `"Name"`/`"Age"` as the JSON keys instead of `name`/`age`.

A field of any sized number type (`i8` through `i256`, `u8` through `u256`, `f32`, `f64`) is encoded and decoded at that type. `json.parse()` panics on a number field whose JSON value is not a number of that type or does not fit it.

`json.parse()` also panics when the text is not one valid JSON document (a single-quoted key, a trailing comma, a leading-zero number, an invalid escape, a raw control character in a string, or text after the document), when the top-level value is not an object (an array for an array target), or when an object repeats a key.

An enum field is serialized by the enum's backing type. An integer-backed enum (the default) becomes a JSON number — the variant's underlying value; a string-backed enum becomes a JSON string — the variant's string value. `json.parse()` reverses the mapping:

```gray
import @json

const Priority enum {
    LOW      // 0
    HIGH     // 1
}

const Role enum {
    ADMIN = "admin"
    USER  = "user"
}

#json
const Task struct {
    name     string
    priority Priority
    owner    Role
}

do main() {
    mut t Task = Task{name: "deploy", priority: Priority.HIGH, owner: Role.ADMIN}
    println(json.encode(t)) // {"name": "deploy", "priority": 1, "owner": "admin"}

    mut back Task = json.parse(json.encode(t))
    println(back.priority == Priority.HIGH) // true
}
```

A JSON value that names no variant of the field's enum is a `json.parse()` failure the same as any other malformed field value. A tagged enum (variants with payloads) has no flat JSON representation and is not allowed on a `#json` struct.

A `#json` struct field may be a number type, `string`, `bool`, an enum, another `#json` struct, or an array of a number type, `string`, `bool`, or `#json` struct. Any other field type (a non-`#json` struct, an array of arrays, a map) is not allowed.

**Rules:**

- Without a tag, a field's JSON key must match the struct field name exactly.
- A tag is written `` `json:"Name"` `` immediately after the field's type, before any default value. The key can be any non-empty text but cannot contain a `"` or a backslash.
- A tag cannot be shared across a comma-grouped field list (`x, y i64 \`json:"V"\`` is not allowed); give each field its own line and its own tag.
- A `#json` struct's fields are either all tagged or all untagged — mixing the two within one struct is not allowed. This is scoped per struct, not per file: a file that aggregates many structs is free to tag some and leave others untagged, as long as each struct is internally consistent.
- Two fields of the same `#json` struct serialize under distinct keys.
- A `#json` struct requires `import @json` in the same file; the generated serializer helpers depend on the json module.
- Without `#json`, the struct has no serialization machinery and `json.parse()` / `json.encode()` will fail.
- Supported field types: `i64`, `u64`, `f64`, `string`, `bool`, and non-tagged enums (serialized by backing type).
- `json.parse()` into an array of a `#json` struct (`[Task]`) parses each element independently, so an enum field works there with no extra handling.

#### 7.5.3 `#discard` Attribute

The `#discard` attribute marks a function whose return value may safely be ignored by callers. Without `#discard`, calling a non-void function as a bare statement produces a "return value not used" error. With `#discard`, callers may call the function without capturing the return value.

```gray
#discard
do tryInsert(value i64) -> bool {
    // ... returns true on success, but caller may not care
    return true
}

do main() {
    tryInsert(42)               // OK
    mut ok bool = tryInsert(7)  // also OK — capturing is still allowed
}
```

`#discard` can also be applied to struct functions:

```gray
const List struct {
    items [i64]

    #discard
    do push(self List, value i64) -> i64 {
        return len(self.items) + 1
    }
}
```

**Rules:**

- `#discard` can only be applied to function declarations. Applying it to structs, enums, or variables is a parse error.
- `#discard` cannot be applied to void functions — there is no return value to discard.

#### 7.5.4 `#deprecated` Attribute

The `#deprecated` attribute marks a function, struct, or enum as deprecated. The compiler emits a warning at every reference to the marked item — every call, every struct-literal construction, every `EnumName.VARIANT` access, and every place its name appears as a declared type (variable, parameter, return type, or struct field). A replacement message is optional:

```gray
do new_format(s string) -> string {
    return "[${s}]"
}

#deprecated("use new_format() instead")
do old_format(s string) -> string {
    return new_format(s)
}

#deprecated
do untouched() {
    // no message — warning falls back to a generic "is deprecated" text
}

do main() {
    println(old_format("hello")) // warning: old_format is deprecated: use new_format() instead
    untouched()          // warning: untouched is deprecated
}
```

It applies the same way to struct and enum declarations, and to individual struct functions:

```gray
#deprecated("Point is old, use Point3D")
const Point struct {
    x i64
    y i64
}

const Container struct {
    id i64

    #deprecated("use current() instead")
    do legacy(self Container) -> i64 {
        return 1
    }

    do current(self Container) -> i64 {
        return 2
    }
}
```

**Rules:**

- `#deprecated` can be applied to function, struct, and enum declarations only (module-level or struct-scoped functions). Applying it elsewhere is a parse error.
- The message argument, when present, must be a string literal: `#deprecated("...")`.
- A deprecated function's own recursive calls to itself do not trigger the warning, and code inside a deprecated struct's own struct-functions can reference that struct's type without warning. A struct-function calling a *different* deprecated struct-function or referencing a *different* deprecated type still warns normally.
- Deprecating a struct does not cascade to its struct-functions, and deprecating a struct-function does not affect the struct itself — the two are independent. Calling a non-deprecated struct-function on an instance of a deprecated struct does not warn.
- `#deprecated` can be stacked with other attributes (including `#discard`) on the same declaration, in any order.
- Like all warnings, it can be suppressed with `-q W3007` or `-q all`.

#### 7.5.5 `#test` Attribute

The `#test` attribute marks a function as a test. Test functions are run by the
`gray test` command and are stripped entirely from `gray build` / `gray run`
output — they add no code and no overhead to a normal binary.

```gray
do add(a i64, b i64) -> i64 {
    return a + b
}

#test
do test_add() {
    assert(add(2, 3) == 5)
    assert(add(-1, 1) == 0)
}

#doc("Verifies the zero case")
#test
do test_add_zero() {
    assert(add(0, 0) == 0)
}
```

Running tests:

```
gray test                        Run every #test function in .gray/.grayscale files under the current directory (recursive)
gray test file.gray/.grayscale   Run the #test functions in one file
gray test ./src                  Run the #test functions in the .gray/.grayscale files directly inside a directory
gray test ./src/...              Run the #test functions in every .gray/.grayscale file under a directory (recursive)
```

A failed `assert`, any runtime panic, or a call to `exit` inside a `#test`
function is reported as a test failure; the runner records it and continues with
the remaining tests rather than aborting. A failed `assert` or panic on a
spawned thread fails the running test and ends that thread; the test function
keeps running. `exit` called from a spawned thread ends the test binary. `gray test` exits non-zero if any test fails or any file
fails to compile. A test that fails by `assert`, panic, or `exit` is abandoned
at that point; its pending `defer`/`ensure` calls do not run.

**Rules:**

- `#test` can only be applied to top-level function declarations. Applying it to
  a struct function, enum, variable, or anything else is a parse error.
- A `#test` function must take no parameters and declare no return type.
- A `#test` function cannot be called or referenced from other code —
  it is invoked only by the test runner. Factor shared logic into a normal
  helper function.
- `#test` can be stacked with `#doc` in either order.
- `#test` functions are type-checked in every build (so mistakes surface during
  `gray build`), but only compiled and executed by `gray test`.

#### 7.5.6 `#[...]` Attribute Lists

Several attributes on one declaration can be grouped into a single-line
container instead of stacking them:

```gray
#doc("This is a really long explanation of what this function does")
#test
#discard
do something() { }
```

becomes:

```gray
#[doc("This is a really long explanation of what this function does"), test, discard]
do something() { }
```

**Rules:**

- Entries are bare attribute names separated by commas — no per-item `#`.
  Parentheses appear only on attributes that take arguments (`doc("...")`,
  `deprecated("...")`).
- A one-element list (`#[test]`) is legal and equivalent to the bare `#test`
  line.
- The list sits on a single physical line. It is not empty, carries
  no trailing comma, and contains no inner `#`. Every name is a recognized attribute.
- Every entry is validated against the following declaration exactly as if it
  had been stacked: order is irrelevant, and a
  misapplied attribute produces the same error the stacked form would (e.g.
  `#[json]` on a function).
- The container and the stacked form may be mixed on the same declaration.
- Not supported on struct functions yet — stack the attributes there.

#### 7.5.7 `#define` Attribute

The `#define` attribute marks a top-level `const` so its value can be overridden at build time with the `-define:NAME=VALUE` flag. The override is baked into the binary; it is not a runtime flag, and the program never sees it as an argument.

```gray
#define
const ROSTER_PATH string = "./roster.txt"

do main() {
    println(ROSTER_PATH)
}
```

```bash
gray build main.gray                                   # ROSTER_PATH is "./roster.txt"
gray build main.gray -define:ROSTER_PATH=./my/path     # ROSTER_PATH is "./my/path"
```

**Rules:**

- `#define` applies only to a top-level `const` of type `i8`..`i256`, `u8`..`u256`, `f32`, `f64`, `bool`, `char`, or `string`. On a local `const`, a `mut` declaration, or any other type it is a compile-time error.
- The declaration still requires a value. It is the default, used when no flag names the constant.
- The flag value replaces the constant's initializer before anything else is evaluated, so a constant initialized from an overridden constant sees the new value. If `BAR` is initialized from `FOO` and both are `#define`, `-define:FOO=...` changes both, and `-define:BAR=...` replaces `BAR` alone.
- The flag value is the bare value text, with no quotes of its own (the shell strips them): an integer is base-10 with an optional sign, a float is decimal or exponent notation, a `bool` is `true` or `false`, a `char` is one Unicode codepoint, and a `string` is taken verbatim.
- `-define:NAME=VALUE` overrides every `#define` constant named `NAME` in the program, whether it is declared in the entry file or in an imported module. When several modules declare a `#define` constant with the same name, all of them take the value. There is no module-qualified form.
- `-define:` naming a constant that no module of the program declares is a compile-time error. So is naming a constant that has no `#define`. A value that does not parse as the constant's type, or is out of range for it, is also a compile-time error.
- A `-define:` argument without `=`, or the same name given twice, is a usage error from the `gray` command.
- Accepted by `gray <file>`, `build`, `check`, `test`, `watch`, and `cross build`. Every other command compiles nothing, and `-define:` on it is a usage error. Arguments after a bare `--` belong to the program and are not read as flags.

### 7.6 Function References

A function reference is a value that holds a pointer to a named function. Function references are created with `()` prefix syntax or `ref()` and must always be bound to a `const`:

```gray
do double(n i64) -> i64 { return n * 2 }

// ()func_name: implicit syntax (type is inferred)
const f = ()double

// ref(func_name): explicit syntax (identical result)
const g = ref(double)

// Optional explicit type annotation
const h func(i64) -> i64 = ()double
```

`mut` is rejected for func reference variables; func references are compile-time aliases, not mutable state.

#### 7.6.1 Calling Through a Reference

Call a func reference variable the same way you call a function:

```gray
const f = ()double
f(5)          // 10, call through variable
()double(5)   // 10, inline: create reference and call immediately
```

`()f` and `()f(5)` are always rejected. The `()` prefix means "create a reference to the named function declaration", not "dispatch through a variable `f`". Since `f` is a variable (not a function declaration), both forms are compile errors. `f(5)` is the only valid dispatch syntax for a func reference variable.

#### 7.6.2 Func as a Parameter Type

When a function accepts another function as an argument, declare the parameter with a full typed `func` signature. This enables the compiler to check argument and return types at call sites:

```gray
// Single param
do apply(x i64, f func(i64) -> i64) -> i64 {
    return f(x)
}

// Multiple params
do combine(a i64, b string, f func(i64, string) -> bool) -> bool {
    return f(a, b)
}

// No params
do run(f func() -> i64) -> i64 {
    return f()
}

// No return value
do each(arr [i64], f func(i64)) {
    for_each v in arr { f(v) }
}

do double(n i64) -> i64 { return n * 2 }
do main() {
    println(apply(5, ()double))    // 10
    println(apply(5, ref(double))) // 10, ref() is equivalent
    const f = ()double
    println(apply(5, f))           // 10, pass a variable
}
```

Inside the function body, call through the parameter the same way: `f(x)`.

#### 7.6.3 Func References in Composite Types

Bare `func` is a valid type in arrays and maps. Elements are untyped function pointers that can hold a reference of any signature. They can be stored, replaced, counted and compared, but not called: a bare `func` carries no signature to check a call against, so calling a `[func]` or `[func, N]` element, a `map[string:func]` value, or a `for_each` variable over one is an error. Pass the reference to a function with a typed `func(...) -> T` parameter to call it:

```gray
import @arrays

do double(n i64) -> i64 { return n * 2 }
do triple(n i64) -> i64 { return n * 3 }

// Dynamic array of func refs
mut arr [func] = {}
arrays.append(arr, ()double)
println(len(arr))   // 1

// Fixed-size array of func refs
const fns [func, 2] = {()double, ()triple}

// Map with func values
mut m map[string:func] = {:}
m["dbl"]  = ()double
m["trpl"] = ()triple

arr[0](5)         // ❌ a bare func element cannot be called
m["dbl"](5)       // ❌
```

Typed func signatures as an array element type (e.g. `[func(i64)->i64]`) are not allowed. Use `[func]` or `[func, N]` instead.

#### 7.6.4 Func Fields in Structs

Struct fields can hold func references. A typed `func` signature is required for struct field types — bare `func` is not allowed. This ensures compile-time argument checking:

```gray
const Wrapper struct {
    f func(i64) -> i64
}

do double(n i64) -> i64 { return n * 2 }
do main() {
    // Struct literal
    const w = Wrapper{f: ()double}
    println(w.f(5))   // 10

    // Pointer instance (new())
    mut w2 = new(Wrapper)
    w2.f = ()double
    println(w2.f(5))  // 10
}
```

#### 7.6.5 Comparing Func References

Func references compare by pointer equality. Two references to the same function are equal; references to different functions are not:

```gray
const f = ()double
const g = ()double
const h = ()triple
if f == g { println("same") }       // same, both point to double
if f != h { println("different") }  // different
```

#### 7.6.6 Restrictions

> 💡 **Tip:** `()` and `ref()` only work with functions you declared with `do`. Built-in functions (`println`, `panic`, `copy`, etc.) and stdlib functions (`arrays.append`, `strings.contains`, etc.) cannot be turned into func references. Wrap them in your own function if you need to pass them as a callback.

| Operation | Result |
|-----------|--------|
| `mut f = ()double` | ❌ must use `const` |
| `print(f)`, `println(f)`, `eprint(f)`, `eprintln(f)`, `"${f}"` | ❌ func refs are not printable |
| `copy(f)` | ❌ func refs cannot be copied |
| `do get_fn() -> func(i64) -> i64` | ❌ a function cannot declare a func return type; the result is unusable |
| `const f = get_fn()` | ❌ cannot assign func-type return value; use `()func_name` |
| `get_fn()(5)` | ❌ cannot call a function's return value directly |
| `[func(i64)->i64]` | ❌ typed func signature as array type; use `[func]` or `[func, N]` |
| `arr[0](5)` (arr is `[func]`) | ❌ a bare func element cannot be called |
| `()println` / `ref(println)` | ❌ builtin and stdlib functions cannot be referenced |
| `()f` (f is a variable) | ❌ `()` only works with named function declarations, not variables |
| `()f(5)` (f is a variable) | ❌ same restriction; `f(5)` is the only valid call syntax |

Rules:
- No anonymous functions or lambdas; every reference points to a named function declaration
- `const` only — func references cannot be declared `mut`
- The typed signature (e.g. `func(i64) -> i64`) must match exactly; param types and return type must all agree
- Each parameter in a `func` signature is listed as its own type: `func(i64, string) -> bool`. Grouped-type shorthand is not supported inside `func` signatures
- Default parameter values inside `func` signatures are not supported
- References work with top-level and struct-namespaced functions

### 7.7 Struct-Namespaced Functions

Functions can be declared inside struct blocks as namespaced free functions:

```gray
const Point struct {
    x i64
    y i64

    do create(x i64, y i64) -> Point {
        return Point{x: x, y: y}
    }

    do distance(a Point, b Point) -> f64 {
        return math.sqrt(math.pow(cast(a.x - b.x, f64), 2) + math.pow(cast(a.y - b.y, f64), 2))
    }

    private do validate(p Point) -> bool {
        return p.x >= 0 && p.y >= 0
    }
}

// Called as Type.func()
mut p = Point.create(3, 4)
mut d = Point.distance(p1, p2)
```

Rules:
- No implicit `self` or `this` — every parameter is explicit
- `private` restricts access to other functions in the same struct
- Called as `StructName.func_name(args...)`
- Cross-module: `module.StructName.func_name(args...)`
- Module-qualified types can be used in variable declarations, parameters, and return types: `mut p module.Point`
- A struct cannot declare two functions with the same name. Only the name is compared, so functions with different parameters or return types still collide; Grayscale has no overloading
- A struct function cannot share a name with a field of the same struct

#### Calling a Sibling Function

Inside a struct function body, a sibling function in the same struct can be called by its bare name, without the type prefix. `private` siblings are reachable this way too, since the caller is inside the struct:

```gray
const Calculator struct {
    value i64

    private do internal_add(a i64, b i64) -> i64 {
        return a + b
    }

    do add(a i64, b i64) -> i64 {
        return internal_add(a, b)        // bare sibling call
    }
}
```

A bare call inside a struct function body resolves in this order:

1. A top-level function of that name, if one exists.
2. Otherwise, the enclosing struct's namespace.
3. Otherwise, the call is an undefined-function error.

A struct function may not share a name with a top-level function — that is a compile-time error, because the bare name would silently resolve to the top-level function and leave the struct's own function reachable only as `StructName.func_name(...)`. With that rejected, the order above is never ambiguous in a program that compiles.

#### Instance Dispatch

When a struct function takes the struct (or a pointer to it) as its first parameter, callers can use the instance form `instance.func(...)` instead of writing the type name. The compiler rewrites the call as `Type.func(instance, ...)`:

```gray
const Vec struct {
    x i64
    y i64

    do len_sq(v Vec) -> i64 {
        return v.x * v.x + v.y * v.y
    }

    do bump(&v Vec) {
        v.x = v.x + 1
        v.y = v.y + 1
    }
}

mut a Vec = Vec{x: 3, y: 4}
a.len_sq()         // sugar for Vec.len_sq(a)
Vec.len_sq(a)      // still valid

a.bump()           // sugar for Vec.bump(a); '&v' makes it a mutable alias
```

Both `do f(v Vec)` and `do f(&v Vec)` (mutable receiver) and `do f(v ^Vec)` (pointer receiver) participate in instance dispatch. The mutable-receiver form (`&v`) takes the instance by reference and may modify the caller's variable.

A function whose first parameter isn't the struct (e.g. `do make(x i64) -> Vec`) binds no instance. Called on a variable, `a.make(3)` is the same call as `Vec.make(3)` and `a` is not passed.

Chained struct function calls (`a.f().g()`) are not supported. Assign each intermediate result to a variable.

### 7.8 Function Scope

All functions in Grayscale are declared at the top level or inside struct blocks. Nested function declarations inside other functions are not permitted. Anonymous functions (lambdas/closures) are not supported.

Storing a reference to an existing function in a local variable is not the same as declaring a function and is perfectly valid:

```gray
do double(n i64) -> i64 { return n * 2 }

do main() {
    const f func(i64) -> i64 = ()double  // valid: f is a variable, not a function declaration
    println(f(5))                         // 10
}
```

### 7.9 Generics (`generic`)

A `generic` parameter is an ordinary function parameter whose argument is a type. Its name is a real name: it can be used as a type in the parameters that follow it, in the return types, and in the body.

```gray
do identity(T generic, x T) -> T {
    return x
}

do make(T generic) -> ^T {
    return new(T)
}

do first(T generic, arr [T]) -> (result T) {
    mut result T = arr[0]
    return result
}

do pair(a_kind generic, b_kind generic, a a_kind, b b_kind) -> (a_kind, b_kind) {
    return a, b
}

mut n = identity(i64, 42)        // T is i64, returns i64
mut s = identity(string, "hi")   // T is string, returns string
mut p = make(Point)              // allocates a Point, returns ^Point
mut q = make(T: Point)        // named arguments work as for any parameter
```

Type and value parameters mix freely in one signature. The type is always passed explicitly at the call site; it is never inferred from the value arguments.

#### Where `generic` is allowed

`generic` is valid **only** as the type of a function parameter, including the parameters of struct functions. It is rejected everywhere else:

| Usage | Result |
|-------|--------|
| Function parameter type | Allowed |
| Variable declaration (`mut x generic`) | Rejected |
| Global variable | Rejected |
| Struct field type | Rejected |
| Enum variant payload | Rejected |
| Return type, including named and tuple returns | Rejected |
| Array or map element type (`[generic]`) | Rejected |
| Alias target (`alias X = generic`) | Rejected |

A name declared by a `generic` parameter is valid anywhere a type is: in later parameter types, the return type (including named and tuple returns), and the body (variable annotations, `new(T)`, `size_of(T)`, `T{...}`).

#### Rules

- **Declared before use.** A `generic` parameter must be declared before any parameter type that uses its name Return types follow the parameter list, so they can use every one.
- **No default value.** A `generic` parameter's argument is the type the caller passes.
- A type parameter cannot be marked mutable (`&T generic`). The `&` marker applies to runtime values, including parameters such as `&v T` and callback parameters in `func(&T)`.
- **The argument is a type name.** A struct, enum, primitive, alias of any of those, or module-qualified type name. A name that names no type, or anything else, is an error:

```gray
mut a = make(Point)       // OK — struct
mut b = make(Color)       // OK — enum
mut c = make(i64)         // OK — primitive
mut d = make(1 + 2)       // Error — not a type name
mut e = make(Nonexistent) // Error — names no type
```

- **Arguments are checked against the bound types.** An argument whose parameter is typed by a `generic` name must have the type that name is bound to, and an argument for a container of it must have the matching shape:

```gray
mut x = identity(i64, "hello")   // Error — T is i64, argument 2 is string
mut y = first(i64, 5)            // Error — argument 2 is not an [i64]
```

- **A `T{...}` body constrains the function to structs.** A struct literal written against the generic name is meaningless for a non-struct, so the function accepts only struct arguments. The error is reported at the literal and names the call site that bound it:

```gray
do make_stack(T generic) -> T {
    return T{}          // Error when T is bound to a non-struct
}

mut s = make_stack(Point)  // OK
mut n = make_stack(i64)    // Error — T is used as a struct literal
```

- **`return nil` is rejected** from a function whose return type contains a `generic` name; `nil` is not a value every type argument can hold.
- **No function references.** A function with a `generic` parameter cannot be referenced with `()name`; call it directly with its type arguments.

#### Monomorphization

The compiler generates one specialized function per distinct set of type arguments. A generic function that is never called generates nothing. A type argument forwarded from one generic function to another resolves to what the caller was instantiated with:

```gray
do wrap(T generic) -> ^T {
    return make(T)      // make is specialized for whatever wrap was
}
```

Each instantiation's body is checked with its type arguments bound. An error found there is reported at the call that asked for the instantiation.

#### Across module boundaries

Generic functions work through a module prefix, and the qualified spelling behaves exactly like the bare one:

```gray
import "./utils.gray"

const Point struct {
    x i64
    y i64
}

do main() {
    mut p = utils.make(Point)     // same as 'using utils' + make(Point)
}
```

The type argument may be written bare or module-qualified. A module-qualified name (`utils.make(types.Point)`) parses as a member expression, but as long as it names a real type it is accepted exactly as the bare spelling is. A qualified name that resolves to no type is still rejected.

---

## 8. Modules

### 8.1 Module Identity

Module identity is determined by the filesystem; there are no `module` declarations. A file's module name is its filename minus the `.gray/.grayscale` extension. A directory's module name is its directory name.

```
project/
  main.gray              ← entry point
  helpers.gray           ← module "helpers"
  utils.gray             ← module "utils"
  models/
    user.gray            ← ┐
    task.gray            ← ┘ merge into module "models"
    internal/
      cache.gray         ← separate module "internal"
```

Grayscale source files end in `.gray` or `.grayscale`; the two are treated identically everywhere, and a project may mix them.

Directory imports merge all top-level source files in that directory into a single namespace under the directory's name. Subdirectories are **not** included; they are separate modules that must be imported independently. Hidden files (names starting with `.`) are excluded from directory scans.

All relative import paths are resolved relative to the **importing file's directory**, not the entry point file's directory. A file inside `models/` that uses `import "./shared.gray"` resolves to `models/shared.gray`; to reach a file in the project root it writes `import "../shared.gray"`.

### 8.2 Imports

**Standard library imports** are prefixed with `@`:

```gray
import @arrays, @maps, @strings
```

**Local imports** use relative string paths. The compiler resolves them in order:

1. If the path ends in `.gray` or `.grayscale`, import that file directly.
2. If the path has no extension, try appending `.gray` and `.grayscale`. If exactly one file exists, import it. If both exist, the import is rejected; import one by its full file name.
3. If the path (without extension) is a directory, scan it for all `.gray` and `.grayscale` files and merge them into one module.
4. If none of the above match, the import is rejected as unresolvable.

```gray
import "./helpers.gray"      // explicit file import
import "./helpers"          // resolves to helpers.gray (file) or helpers/ (directory)
import "./models"           // models/ directory, all .gray/.grayscale files merge
```

When both `helpers.gray` and a `helpers/` directory exist, the file takes priority.

If a directory contains no source files, it is an error.

**Import aliasing:** Only local imports may be aliased. A local module's name comes from the filesystem, where it can collide with another module or fail to be a valid identifier; a standard library module's name is fixed and unique, so aliasing one is an error.

```gray
import mymod "./server"     // use mymod.handle() instead of server.handle()
import m @math              // Error: '@math' cannot be aliased
```

**Multiple imports** can be comma-separated:

```gray
import @math, "./helpers", "./models"
```

**Module name validity:** A module name derived from the import path must be a valid Grayscale identifier and must not be a keyword. A file whose name is neither must be imported with an alias:

```gray
import "./my-utils"       // Error: 'my-utils' is not a valid identifier
import u "./my-utils"     // OK
```

**Collision detection:** The name an import binds is scoped to the file that writes it, so two files may use the same name for different modules, or different names for one module. If two different imports in the same file resolve to the same module name, it is an error. The user must alias one to disambiguate. A standard library import binds a module name the same way a local import does, so the two can collide:

```gray
// Error: both resolve to module name "utils"
import "./utils", "./lib/utils"

// Fix: alias one
import "./utils", lib_utils "./lib/utils"

// Error: both resolve to module name "strings"
import @strings, "./strings"
```

A local module may share a stdlib module's name as long as the stdlib module is not also imported; the local module is then the only `strings` in scope.

**Directory import semantics:**

When a directory is imported, all `.gray/.grayscale` files within it are merged into a single module namespace (the directory name). The following rules apply:

- Files within the directory may import each other via relative paths (e.g., `import "./types.gray"`). These sibling cross-references are resolved internally and do not create separate namespaces; all symbols remain under the directory's namespace.
- Transitive imports inside directory files follow the same rule as everywhere else: they resolve relative to the importing file's location.
- If a file inside a directory imports its own parent directory (self-referential import), it is rejected.
- If a directory import is followed by a direct import of a file already in that directory, the compiler warns that the import is redundant: `import of '<path>' is redundant; already included by directory import`. A file inside a directory that imports a sibling gets no warning.
- If two files in a directory declare the same symbol name, it is a collision error.

**Deduplication:** If the same file is imported multiple times (e.g., directly by main and transitively through another import), it is only processed once. No error is emitted.

### 8.3 Combined Import and Use

The `import and use` syntax combines importing and using in a single statement:

```gray
import and use @arrays
```

This is equivalent to:

```gray
import @arrays
using arrays
```

Multiple modules can be combined:

```gray
import and use @arrays, @strings
```

### 8.4 Using Declaration

The `using` declaration brings module members into scope for unqualified access. It can be placed at file scope or function scope:

**File scope:** all functions in the file can use unqualified access:

```gray
import @strings
using strings

do main() {
    println(to_upper("hello"))  // OK, strings is in file scope
}

do shout(s string) -> string {
    return to_upper(s)          // OK, same file scope
}
```

**Function scope:** only that function can use unqualified access:

```gray
import @strings

do main() {
    using strings
    println(to_upper("hello"))  // OK, strings is in scope here
}

do shout(s string) -> string {
    return strings.to_upper(s)  // must qualify; using is not in scope here
}
```

Multiple modules can be listed:

```gray
using arrays, strings
```

If two modules in scope both provide a name (for example `arrays.contains` and
`strings.contains`), calling it unqualified is an error — write the
call with its module prefix.

### 8.5 Module Member Access

Without `using`, module members are accessed with dot notation:

```gray
import @math
math.sqrt(16.0)
```

With `using`:

```gray
import @math
using math
sqrt(16.0)
```

### 8.6 C Interop

Grayscale can import C headers and call C functions directly using the `extern` prefix:

#### Importing C Headers

```gray
extern import "stdio.h"           // system header → #include <stdio.h>
extern import "./mylib.h"         // local header  → #include "./mylib.h"
```

System headers (no `./` or `../` prefix) emit angle-bracket includes. Local headers emit quoted includes. Multiple C imports can be comma-separated:

```gray
extern import "stdio.h", "stdlib.h", "string.h"
```

C imports can be mixed with Grayscale imports on separate lines:

```gray
import @math
extern import "stdio.h"
```

#### Calling C Functions

All C functions are accessed via the `extern.` prefix:

```gray
extern import "stdio.h"

do main() {
    unsafe {
        extern.puts("hello from C")
        extern.printf("value: %d\n", 42)
    }
}
```

The `extern.` prefix is required at every C call site. `using` and `import ... and use` are not allowed with `extern import`; C symbols must always stay qualified.

#### Accessing C Constants and Macros

C constants and macros are accessed with the same `extern.` prefix. Their
value has no Grayscale type of its own, exactly like a C call result, so the
same rule applies — assign it to a type-annotated variable before using it
(see **Return types** below):

```gray
extern import "stdio.h", "stdlib.h"

do main() {
    mut eof i64 = extern.EOF        // -1
    mut ok i64 = extern.EXIT_SUCCESS // 0
    println(eof)
    println(ok)
}
```

#### Type Mapping

| Grayscale type | C type | Notes |
|---|---|---|
| `i8`, `i16`, `i32`, `i64` | `int8_t`, `int16_t`, `int32_t`, `int64_t` | Use `i32` for C `int` |
| `u8`, `u16`, `u32`, `u64` | `uint8_t`, `uint16_t`, `uint32_t`, `uint64_t` | Use `u32` for C `unsigned int` |
| `f32` | `float` | Exact match |
| `f64` | `double` | Exact match |
| `bool` | `bool` | Exact match |
| `char` | `int32_t` | Grayscale uses 32-bit for Unicode |
| `string` | `char*` | Auto-converted when passed to C functions |
| `^T` | `T*` | Direct pointer mapping |

**Argument width:** an `extern.` call passes each argument at its Grayscale width and relies on C's implicit conversion to adjust it to the parameter type. Integer and float literals are `i64` and `f64`, so when the C parameter is narrower — C `int`, `unsigned int`, `short`, `float`, or `size_t` on a 32-bit target — the value is **silently truncated or narrowed** with no check and no panic. Pass `i32` / `u32` / `f32` (or the matching sized type) explicitly to match the C parameter. See **Safety** below.

**String conversion:** Grayscale strings are automatically converted to `char*` when passed to C functions. To convert a C `char*` return value back to a Grayscale string, use the `from_c_string()` builtin:

```gray
extern import "stdlib.h"

do main() {
    unsafe {
        mut home string = from_c_string(extern.getenv("HOME"))
        println(home)
    }
}
```

To obtain a Grayscale string's `char*` explicitly, for example to store it in an extern struct field or a `^u8` variable, use `to_c_string()`:

```gray
extern import "string.h"

do main() {
    mut name ^u8 = to_c_string("grayscale")
    unsafe {
        mut length i64 = extern.strlen(name)
        println(length)   // 9
    }
}
```

The pointer addresses a NUL-terminated copy that lives for the rest of the program, so it stays valid after the string, loop iteration, or function that created it is gone; writing through it does not change the string.

**Pointer arguments:** an argument for a C pointer parameter is checked against what the parameter points at. A `string` fits a `char *` or a `const void *`; a `^T` fits a pointer to the same kind of value (integer, floating-point, pointer, or struct). `nil`, `^void`, and `^u8` — the way an opaque handle such as a `FILE *` is held — fit any pointer. A number is never a pointer.

**Callbacks:** a Grayscale function can be passed to a C function as a callback with a func-ref (`()cmp`). Its parameters and return type must have a C layout: numbers, `bool`, `char`, `u8`, and pointers (`^T` is `T*`, so `^void` or `^i64` fits a `void *` parameter). A `string`, array, map, or struct parameter or return type is rejected. The callback must also match the function pointer type the header declares: the same number of parameters, and a parameter and return of the same kind and width — an integer of the same bit width, a floating-point of the same width, or a pointer — with no return value when the C type returns `void`. A `qsort` comparator is `do cmp(a ^T, b ^T) -> i32`. A callback can run on a thread the C library created (a `pthread_create` start routine, a timer or thread-pool callback): it gets its own arenas for the life of that thread, so it may allocate. Strings, arrays, and maps are released when that thread exits; `new()` memory lives for the rest of the program.

**Return types:** a C function's return type is known only to the C compiler. Grayscale gives the result of an `extern.` call — and the value of an `extern.` constant or macro — no type of its own, so it may only be used where the type is supplied or where the raw C value is handled directly:

- as the initializer of a **type-annotated declaration** whose type C can return directly — a number, `bool`, `char`, `u8`, or a pointer
- as an argument to **another `extern.` call**
- through **`from_c_string()`**, which converts a C `char*` to a Grayscale `string`
- as the value of a **`cast()`** to one of the annotation-eligible types above

```gray
extern import "math.h"
extern import "stdlib.h"

do main() {
    unsafe {
        mut x f64 = extern.sqrt(2.0)             // annotated declaration
        println(x)                                 // prints 1.4142135623730951

        mut home string = from_c_string(extern.getenv("HOME"))   // text: via from_c_string()
        println(home)
    }
}
```

Using an `extern.` call result or constant anywhere else — interpolating it, returning it, passing it to a Grayscale function, combining it in arithmetic, or placing it in an array or struct literal — is a compile error. Assign it to a typed variable first.

#### Safety

`extern import` is an opt-in to unsafe operations outside Grayscale's memory safety. ASBAM, the pointer escape checks (11.7), and bounds checking reason only about Grayscale code — they cannot analyze a C function, so their guarantees stop at the `extern.` call. Once a program calls into C, "memory safe by default" no longer holds for anything that crosses the boundary.

- **Pointers returned from C are unmanaged.** ASBAM does not track them, their lifetime is whatever the C library defines, and dereferencing one carries no nil-check unless you first route it through normal `^T` handling.
- **The address of a local cannot be passed to C.** A C function may retain the pointer past the enclosing Grayscale scope, leaving it dangling once the pointee is freed. The compiler rejects `addr(local)`, `raw(local)`, and `ref(local)` as an `extern.` argument, as well as a pointer to a local that was copied to another variable, stored in a struct field or array element, or passed through a helper function or struct function on its way to an `extern.` call. Allocate with `new()` or take the address of a file-scope variable instead; both are accepted. This includes out-parameters such as `modf`, `frexp`, and the end-pointer of `strtol`. The check does not cover pointers that C itself returns, or strings that C retains (see below).
- **A string passed to a C function that keeps the pointer dangles.** A string's storage is reclaimed with its scope. `putenv`, `setbuf`, `setvbuf` (buffer argument), and `strtok` (first argument) keep the pointer, so passing them a string other than a literal or a file-scope string is a compile error; pass `to_c_string(...)` instead. A C function outside this list that keeps a `char*` is the programmer's responsibility.
- **A C header cannot weaken Grayscale's own checks.** The generated code saves every runtime name (`gray_*`, `GRAY_*`, `Gray*`) before the `extern import` headers and restores it after them, so a header that `#undef`s or redefines a runtime macro, or turns a runtime function into a macro, has no effect on the bounds, nil, overflow, and arena checks. C library functions the generated code calls are not protected this way.
- **Lifetime, bounds, and freeing across the boundary are the programmer's responsibility.** A C function can free memory Grayscale still references, or write past the end of a buffer passed from Grayscale; neither is checked.
- **Numeric arguments narrow silently.** Integer and float literals are `i64` and `f64`. When a C function's parameter is narrower, the argument is passed unchanged and C's implicit conversion truncates the integer or narrows the float — no diagnostic, no overflow panic, and for most functions no C warning either. The overflow panics and range-checked casts that guard a type-annotated extern *return* value do not apply to an extern *argument*. `extern.srand(4294967299)` seeds with `3`; `extern.abs(3000000001)` returns `1294967295`. Pass `i32` / `u32` / `f32` (or the matching sized type) explicitly when the C parameter is narrower than 64-bit.

#### Restrictions

The following Grayscale types cannot be passed to C functions:

- `i128`, `i256`, `u128`, `u256` — C has no 128/256-bit integer types
- Arrays and maps — Grayscale-specific types with no C equivalent
- Grayscale structs — pass individual fields instead
- Tagged (payload) enums — destructure with `when`/`is` and pass the payload
- `Error` — a Grayscale runtime type with no C representation; pass `err.code` or `err.msg`

C structs returned from C functions can be passed back to other C functions via `__auto_type` inference.

#### Reserved Name

The module name `extern` is reserved for C interop. Files named `extern.gray/.grayscale` must use an explicit alias:

```gray
import mymod "./extern.gray"    // OK, aliased
import "./extern.gray"          // Error: 'extern' is reserved
```

---

## 9. Standard Library

The Grayscale standard library consists of 26 modules plus built-in functions that require no import.

### 9.1 Built-in Functions

Built-in functions are always available without importing any module.

#### Output Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `println` | `(value T = "")` | Print value with newline. Accepts any type. |
| `print` | `(value T)` | Print value without newline. Accepts any type. |
| `eprintln` | `(value T = "")` | Print to stderr with newline. Accepts any type. |
| `eprint` | `(value T)` | Print to stderr without newline. Accepts any type. |
| `flush` | `()` | Flush buffered stdout so partial-line output appears immediately. |

`print`, `println`, `eprint`, `eprintln` and string interpolation give the same text for a value. Function references, tagged enum values and ranges cannot be printed or interpolated.

`stdout` is buffered. `print` output may not appear until a newline is written (on a
terminal) or the buffer fills (on a pipe or file); call `flush()` to force it out for
prompts, progress indicators, and spinners. `system` flushes stdout and stderr before
running the child so output is not reordered.

#### Printing Provided Types

A type provided by the compiler or a standard library module prints as `Name{member: value, ...}`, alone or inside a struct, array or map. String members are quoted and their contents are not escaped. A `nil` `Error` prints as `nil`.

The members of each type are described in its own section: [`Error`](#101-error-type), [`SourceLocation`](#319-source-location-type-sourcelocation), [`Builder`](#93-strings-module-strings), [`FileInfo`](#99-io-module-io), [`ExecResult`](#910-os-module-os), [`HttpResponse`](#911-http-module-http), [`UUID`](#914-uuid-module-uuid), [`Database`](#916-sqlite-module-sqlite), [`Router` and `HttpRequest`](#917-server-module-server), [`Socket` and `Listener`](#920-net-module-net), [`Thread`](#921-threads-module-threads), [`Mutex`](#922-sync-module-sync), [`Channel`](#923-channels-module-channels), [`Arena`](#924-memory-module-mem) and [`SpinLock`](#925-atomic-module-atomic).

The members of `Arena`, `Channel`, `Database`, `ExecResult`, `FileInfo`, `Listener`, `Router`, `SourceLocation`, `Socket`, `Thread` and `UUID` can be read but not assigned. `Mutex` and `SpinLock` have no members and print as `Name{0x...}` or `Name{nil}`.

#### Input Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `input` | `() -> string` | Read line from stdin. Flushes stdout first so a preceding `print` prompt is visible. A trailing `\n` or `\r\n` is dropped and embedded NUL bytes are kept. At end of input it returns `""`; use `io.stdin_at_eof()` to tell that from a blank line. |

#### Wide Integer Conversions

| Function | Description |
|----------|-------------|
| `i128`, `i256` | Convert to wide signed integers (struct-based, 128/256-bit) |
| `u128`, `u256` | Convert to wide unsigned integers (struct-based, 128/256-bit) |

#### Utility Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `len` | `(collection T) -> i64` | Length of a string (byte length, not character count), array, map, Channel (values buffered), Builder (bytes written), or range (iteration count); panics if a range has more than `i64.MAX` elements, e.g. `len(range(i64.MIN, i64.MAX))`, including a `u64` or wide-integer range whose count does not fit an `i64` |
| `type_of` | `(value T) -> string` | Returns the Grayscale type name as a string (e.g. `"i64"`, `"u64"`, `"f64"`, `"string"`, `"i128"`, `"u256"`). Accepts any type. |
| `size_of` | `(Type or value) -> i64` | Returns the static type’s size in bytes without evaluating the argument. Excludes dynamically allocated backing storage. |
| `fields` | `(instance T) -> [string]` | Returns the field names of a struct as an array of strings in declaration order. Accepts struct instances and pointers to structs. |
| `copy` | `(value T) -> T` | Create deep copy. Accepts any type. |
| `new` | `(Type) -> ^Type` | Allocate zero-initialized value of any type on the heap arena |
| `ref` | `(variable T) -> T` | Create a transparent reference (alias) to a variable. The return type is inferred and cannot be explicitly annotated. Reads and writes through the reference affect the original. Mutability is determined by the declaration (`mut` or `const`). |
| `addr` | `(variable T) -> ^T` | Get memory address of a variable |
| `raw` | `(variable T) -> ^T` | Get unchecked pointer — skips nil-check panics and const-source write protection |
| `wrap_add` | `(a T, b T) -> T` | Wrapping addition on any integer type: the true sum modulo 2^N, in two's complement for signed types. Never panics. Operands type as for a binary operator. Unsafe: requires an `unsafe` block or an unsafe function (see 11.7) |
| `wrap_sub` | `(a T, b T) -> T` | Wrapping subtraction on any integer type. Wrapping negation is `wrap_sub(0, x)`. Unsafe, like `wrap_add` |
| `wrap_mult` | `(a T, b T) -> T` | Wrapping multiplication on any integer type. Unsafe, like `wrap_add` |
| `wrap_div` | `(a T, b T) -> T` | Division on any integer type that returns `MIN` for `MIN / -1` instead of panicking. Division by zero still panics. Unsafe, like `wrap_add` |
| `error` | `(code ErrorCode, message string = "") -> Error` | Create an error with a [builtin or custom error code](#105-errorcode). |
| `assert` | `(condition bool, message string = "")` | Terminate if condition is false. Message is optional. |
| `panic` | `(message string)` | Terminate with error message |
| `exit` | `(code i64)` | Exit program with code |
| `range` | `(start i64, end i64, step i64 = 1)` | Create integer range; `step` defaults to 1. Only valid as the source of a `for` loop; `Range` cannot be written as a type. The loop variable is `i64`, or the widest wide integer type among the bounds |
| `cast` | `(value T, Type) -> Type` | Explicit type conversion |
| `to_char` | `(s string, index i64) -> char` | Return the `char` at character position `index` (not byte position). The `char` is a 32-bit Unicode codepoint; use `cast(c, i64)` on the result for its numeric value. Panics if index is out of bounds. |
| `char_count` | `(s string) -> i64` | Return the number of Unicode characters (codepoints) in a string. Unlike `len()`, which returns byte count, `char_count()` counts decoded UTF-8 characters. |
| `from_c_string` | `(ptr ^u8) -> string` | Convert a C `char*` return value to a Grayscale string (for C interop) |
| `to_c_string` | `(s string) -> ^u8` | Return a NUL-terminated copy of a string as a raw C pointer that lives for the rest of the program, for storing in an extern struct field or a `^u8` variable (for C interop) |
| `embed` | `(path string) -> string` | Read a file at compile time and return its contents as a string literal baked into the binary |
| `here` | `() -> SourceLocation` | Return the file, line, and column of the call site, filled in at compile time (see [Section 3.1.9](#319-source-location-type-sourcelocation)) |
| `system` | `(command string) -> i64` | Run a shell command and return its exit code. Returns -1 if killed by signal. |

**Reference behavior with `ref()`:**

The `ref()` function creates a reference to an existing value. The mutability of the reference depends on the variable declaration:

```gray
mut arr [i64] = {1, 2, 3}

// mut ref is mutable - can modify through the reference
mut r1 = ref(arr)
arrays.append(r1, 4)  // OK - modifies arr

// const ref is read-only - can read but not modify
const r2 = ref(arr)
mut val = r2[0]      // OK - can read
arrays.append(r2, 5)  // ERROR - cannot modify through const ref

// const ref sees changes made to the original
arrays.append(arr, 6)
println(r2[4])        // Prints 6 - r2 sees the change
```

**Mutability rules:**

| Reference declaration | Source | Allowed? |
|-----------------------|--------|----------|
| `mut r = ref(x)`      | `mut`   | yes |
| `const r = ref(x)`    | `mut`   | yes, read-only view of a mutable source |
| `const r = ref(x)`    | `const` | yes |
| `mut r = ref(x)`      | `const` | **no**; you cannot get a mutable reference to a const source. Use `copy(x)` to obtain an independent mutable instance. |

**Argument requirement:** `ref()` requires a variable, struct field, array index, or pointer dereference; anything with a stable address. Literals, call results, and arithmetic expressions are rejected. The same rule applies to `addr()` and `raw()`, and the check recurses through member/index chains, so `ref(some_call().field)` is validated end-to-end. Indexing a dynamic `[T]` array is also rejected for all three (`addr(arr[i])`, `raw(arr[i])`, `ref(arr[i])`) — the backing store relocates when the array grows, leaving the pointer dangling. A fixed-size `[T,N]` array element is allowed, since its storage never moves.

**`assert()` — runtime assertion**

`assert()` checks a condition at runtime. If the condition is `false`, the program terminates immediately and prints an assertion-failed panic to stderr. An optional second argument provides a message appended to the output.

```gray
assert(x > 0, "x must be positive")
assert(len(items) > 0, "list cannot be empty")
assert(connected)  // message is optional
```

`assert()` is a global builtin — no import required.

**Rules:**
- The condition must be a `bool`. Passing a non-bool is a compile-time error.
- The optional message must be a `string`. Passing any other type is a compile-time error.
- Both arguments are evaluated before `assert` runs, so the message expression is evaluated whether or not the condition holds.
- If the condition is `true`, the program continues normally. `assert()` has no return value.

#### Sleep Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `sleep_s` | `(seconds i64)` | Sleep for seconds |
| `sleep_ms` | `(ms i64)` | Sleep for milliseconds |
| `sleep_ns` | `(ns i64)` | Sleep for nanoseconds |

#### Compile-time Functions

**`embed(path string) -> string`**

`embed()` reads a file from disk at **compile time** and bakes its entire contents into the binary as a string literal. The resulting value is available as a `string` at runtime with no file I/O overhead.

The path is resolved relative to the directory of the source file containing the `embed()` call. Absolute paths are also accepted. The argument must be a string literal; variables and expressions are rejected at compile time. If the file does not exist or cannot be read when the compiler runs, it is a compile-time error.

`embed()` is valid at file scope (as a `const` initializer) or inside a function body.

```gray
// Embed a file at file scope, baked into the binary at compile time
const LICENSE string = embed("../../LICENSE")
const DEFAULT_CONFIG string = embed("config/defaults.json")

do main() {
    // Also valid inside a function
    const shader string = embed("shaders/vertex.glsl")
    println(LICENSE)
}
```

> 💡 **Tip:** The embedded file is read once during compilation. Changes to the file after compilation have no effect on the binary. The compiler resolves the path relative to the `.gray/.grayscale` source file, not the current working directory when running `grayc`.

### 9.2 Arrays Module (`@arrays`)

#### Query Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `is_empty` | `(arr [T]) -> bool` | Check if array is empty |
| `contains` | `(arr [T], value T) -> bool` | Check if value exists |
| `index_of` | `(arr [T], value T) -> i64` | First index of value (-1 if not found) |
| `count` | `(arr [T], value T) -> i64` | Count occurrences of value |
| `is_equal` | `(a [T], b [T]) -> bool` | Structural equality. Compares length first, then elements. `T` must be a primitive (an integer or float type, `bool`, `char`) or `string`; arrays of nested composites are rejected at compile time. |
| `is_sorted` | `(arr [T]) -> bool` | True if elements are in ascending order (each `<=` the next). Empty and single-element arrays are sorted. `T` must be comparable, as for `sort_asc`. |
| `binary_search` | `(arr [T], val T) -> i64` | Search a sorted array for val (index, or -1 if absent). `arr` must already be sorted ascending, as by `sort_asc`; behavior on an unsorted array is undefined. `T` must be comparable, as for `sort_asc`. |

The `==` and `!=` operators on arrays are not allowed; use `arrays.is_equal(a, b)` for equality.

#### Access Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `get_first` | `(arr [T]) -> T` | Return first element (panic if empty) |
| `get_last` | `(arr [T]) -> T` | Return last element (panic if empty) |

#### Modification Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `append` | `(&arr [T], value T)` | Append element |
| `prepend` | `(&arr [T], value T)` | Insert value at front |
| `insert_at` | `(&arr [T], index i64, value T)` | Insert at index |
| `remove` | `(&arr [T], value T)` | Remove first occurrence of value |
| `remove_at` | `(&arr [T], index i64)` | Remove element at index |
| `remove_first` | `(&arr [T]) -> T` | Remove and return first element (panic if empty) |
| `remove_last` | `(&arr [T]) -> T` | Remove and return last element (panic if empty) |
| `clear` | `(&arr [T])` | Remove all elements |
| `fill` | `(&arr [T], value T, count i64)` | Fill array with N copies of value |
| `sort_asc` | `(&arr [T])` | Sort ascending in-place |
| `sort_desc` | `(&arr [T])` | Sort descending in-place |
| `sort_by` | `(&arr [T], less func(T, T) -> bool)` | Sort in-place with a caller-supplied `less`; stable, works on any element type including structs |
| `swap` | `(&arr [T], i i64, j i64)` | Swap the elements at `i` and `j` in place; panics if either index is out of bounds |

#### Transformation Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `reverse` | `(arr [T]) -> [T]` | Return reversed copy |
| `rotate` | `(arr [T], n i64) -> [T]` | Return a copy rotated left by n (negative n rotates right) |
| `slice` | `(arr [T], start i64, end i64) -> [T]` | Return slice |
| `concat` | `(a [T], b [T]) -> [T]` | Concatenate two arrays |
| `deduplicate` | `(arr [T]) -> [T]` | Remove duplicate values |
| `counts` | `(arr [T]) -> map[T:i64]` | Frequency table of each distinct element, keys in order of first occurrence; `T` must be a primitive, `string`, or enum |
| `flatten` | `(arr [[T]]) -> [T]` | Flatten one level of nesting |
| `split_every` | `(arr [T], size i64) -> [[T]]` | Split into sub-arrays of given size |
| `pair` | `(a [T], b [T]) -> [[T]]` | Pair elements from two arrays |

#### Computation Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `get_sum` | `(arr [T]) -> T` | Sum all elements. Accepts any integer or float type. |
| `get_min` | `(arr [T]) -> T` | Minimum element |
| `get_max` | `(arr [T]) -> T` | Maximum element |
| `min_index` | `(arr [T]) -> i64` | Index of the minimum element, or -1 if arr is empty |
| `max_index` | `(arr [T]) -> i64` | Index of the maximum element, or -1 if arr is empty |
| `average` | `(arr [T]) -> f64` | Arithmetic mean as an `f64`. `T` must be numeric; panics on an empty array. |

#### Higher-Order Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `map` | `(arr [T], transform func(T) -> T) -> [T]` | Returns a new array with `transform` applied to each element. |
| `filter` | `(arr [T], predicate func(T) -> bool) -> [T]` | Returns a new array containing only elements for which `predicate` returns true. |
| `reduce` | `(arr [T], initial T, accumulator func(T, T) -> T) -> T` | Reduces the array to a single value by applying `accumulator(acc, element)` for each element, starting with `initial`. |
| `any` | `(arr [T], predicate func(T) -> bool) -> bool` | Returns true if at least one element satisfies `predicate`. Returns false on an empty array. |
| `all` | `(arr [T], predicate func(T) -> bool) -> bool` | Returns true if every element satisfies `predicate`. Returns true on an empty array. |
| `find` | `(arr [T], predicate func(T) -> bool) -> (T, bool)` | Returns the first matching element and `true`, or the zero value and `false`. Must be destructured. |
| `find_index` | `(arr [T], predicate func(T) -> bool) -> i64` | Returns the index of the first matching element, or `-1`. |

### 9.3 Strings Module (`@strings`)

Positions and lengths count bytes. Characters are codepoints. Case and character classes are ASCII. Display columns exist only in `chars.width`.

#### Case Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `to_upper` | `(s string) -> string` | Convert to uppercase (ASCII only: `to_upper("héllo")` is `"HéLLO"`) |
| `to_lower` | `(s string) -> string` | Convert to lowercase (ASCII only) |
| `to_title` | `(s string) -> string` | Capitalize the first letter of each whitespace-separated word, lowercase the rest (ASCII only) |
| `to_snake_case` | `(s string) -> string` | Convert camelCase, PascalCase, spaces, and hyphens to snake_case; acronym runs stay together (`HTTPServer` → `http_server`) |
| `to_camel_case` | `(s string) -> string` | Convert snake_case, spaces, and hyphens to camelCase |
| `to_kebab_case` | `(s string) -> string` | Convert camelCase, PascalCase, spaces, and underscores to kebab-case (same word boundaries as `to_snake_case`) |
| `to_pascal_case` | `(s string) -> string` | Convert snake_case, spaces, and hyphens to PascalCase (like `to_camel_case`, but the first word is capitalized too) |
| `to_screaming_snake_case` | `(s string) -> string` | `to_snake_case` followed by `to_upper` (`SCREAMING_SNAKE_CASE`) |
| `capitalize` | `(s string) -> string` | Uppercase the first character, leave the rest untouched; `""` returns `""` (ASCII only) |

#### Access Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `char_at` | `(s string, index i64) -> char` | Character at byte index; panics if out of bounds. A byte of 128 or more is returned as a raw byte, not decoded: `char_at("héllo", 1)` is `Ã` (U+00C3), not `é`. Use `to_char` for the codepoint at a codepoint index |

#### Editing Functions

Each returns a **new** string (`string` is an immutable value type). `index` is a byte
offset, matching `char_at`. A `char` argument is a codepoint and is UTF-8 encoded into the
result.

| Function | Signature | Description |
|----------|-----------|-------------|
| `append_char` | `(s string, c char) -> string` | New string with `c` added at the end |
| `prepend_char` | `(s string, c char) -> string` | New string with `c` added at the front |
| `insert_char_at` | `(s string, index i64, c char) -> string` | New string with `c` inserted at byte `index` (an index inside a character snaps back to its start); `index == len` appends; panics if `index < 0` or `index > len` |
| `remove_at` | `(s string, index i64) -> string` | New string with the character at `index` removed (an index inside a character snaps back to its start); panics if out of bounds |
| `set_char_at` | `(s string, index i64, c char) -> string` | New string with the character at `index` replaced by `c` (an index inside a character snaps back to its start); panics if out of bounds |

#### Query Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `is_empty` | `(s string) -> bool` | Check if string is empty (length zero; does not trim) |
| `contains` | `(s string, sub string) -> bool` | Check if contains substring |
| `starts_with` | `(s string, prefix string) -> bool` | Check prefix |
| `ends_with` | `(s string, suffix string) -> bool` | Check suffix |
| `index_of` | `(s string, sub string) -> i64` | First byte index of substring (`index_of("日本語", "語")` is `6`) |
| `last_index_of` | `(s string, sub string) -> i64` | Last byte index of substring (-1 if not found) |
| `count` | `(s string, sub string) -> i64` | Count occurrences |
| `contains_any` | `(s string, chars string) -> bool` | True if any single codepoint from `chars` appears in `s` (compared by codepoint); false when `chars` is empty |
| `equal_fold` | `(a string, b string) -> bool` | Case-insensitive equality (ASCII only) |
| `compare` | `(a string, b string) -> i64` | Bytewise comparison; -1 if `a` sorts first, 1 if `b` does, 0 if equal |

#### Transformation Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `trim` | `(s string) -> string` | Trim whitespace |
| `trim_left` | `(s string) -> string` | Trim left whitespace |
| `trim_right` | `(s string) -> string` | Trim right whitespace |
| `remove_prefix` | `(s string, prefix string) -> string` | Remove prefix if present, otherwise return unchanged |
| `remove_suffix` | `(s string, suffix string) -> string` | Remove suffix if present, otherwise return unchanged |
| `replace` | `(s string, old string, new string) -> string` | Replace all occurrences |
| `repeat` | `(s string, count i64) -> string` | Repeat string |
| `reverse` | `(s string) -> string` | Reverse string by codepoint |
| `truncate` | `(s string, max i64, ellipsis string) -> string` | Return `s` unchanged if `len(s) <= max`, else the first `max - len(ellipsis)` bytes (cut back to a character boundary) plus `ellipsis` (total byte length at most `max`; the cut snaps back to a character boundary); panics if `max < len(ellipsis)` |

#### Conversion Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `split` | `(s string, sep string) -> [string]` | Split into array |
| `split_whitespace` | `(s string) -> [string]` | Split on runs of whitespace, discarding empty pieces |
| `split_n` | `(s string, sep string, n i64) -> [string]` | Split into at most `n` pieces; the last holds the unsplit remainder. Empty array when `n <= 0` |
| `join` | `(arr [string], sep string) -> string` | Join array |
| `slice` | `(s string, start i64, end i64) -> string` | Extract substring; `start` and `end` are byte offsets |
| `to_chars` | `(s string) -> [char]` | Convert string to char array, one `char` per codepoint |
| `from_chars` | `(chars [char]) -> string` | Convert char array to string, UTF-8 encoding each codepoint |

#### Builder

`string` is an immutable value type, so building one with repeated `+=` reallocates
and copies the whole accumulated content each time — assembling N pieces is O(N²).
`Builder` is a growable byte accumulator that appends in place and is finalized to a
`string` once, making the same work amortized O(M) in the total byte count M.

`Builder` is arena-managed like any struct: it goes out of scope with its enclosing
arena, with no manual free. The buffer grows by doubling. `strings.builder_clear`
keeps the allocated capacity, so a builder can be reused across frames of a loop
without reallocating.

Every operation on a `Builder` mutates it, so it must be declared `mut` — a `const`
builder is a compile error. The `builder_append*` calls take the builder by
reference with no `&` at the call site, but — like an array — a function that appends
to a builder passed in by the caller must take it as `&b Builder`; appending through a
plain (immutable) parameter is a compile error.

| Function | Signature | Description |
|----------|-----------|-------------|
| `builder` | `() -> Builder` | Create an empty builder |
| `builder_reserve` | `(&b Builder, n i64) -> void` | Grow the buffer to hold at least `n` bytes; a negative `n` is ignored |
| `builder_append` | `(&b Builder, s string) -> void` | Append the bytes of `s` |
| `builder_append_char` | `(&b Builder, c char) -> void` | Append the codepoint `c`, UTF-8 encoded (1–4 bytes) |
| `builder_append_bytes` | `(&b Builder, data [u8]) -> void` | Append every byte of `data` |
| `builder_append_i64` | `(&b Builder, n i64) -> void` | Append the decimal text of `n` |
| `builder_append_line` | `(&b Builder, s string) -> void` | Append `s` followed by a newline |
| `builder_clear` | `(&b Builder) -> void` | Reset length to zero, keeping capacity |
| `build` | `(b Builder) -> string` | Copy the accumulated bytes into a new string; the builder stays usable |

```grayscale
import @strings

do append_row(&b Builder, row [string]) {
    strings.builder_append_line(b, strings.join(row, ","))
}

do rows_to_csv(rows [[string]]) -> string {
    mut b Builder = strings.builder()
    for_each row in rows {
        append_row(b, row)
    }
    return strings.build(b)
}
```

#### Builder Members

| Member | Type | Meaning |
|---|---|---|
| `value` | `string` | the text appended so far |

`value` can be assigned: `=` replaces the text and `+=` appends to it. Either one is a compile-time warning, and `strings.builder_clear` and `strings.builder_append` do the same without it. The address of `value` can't be taken. A zero-value `Builder` reads `""`, and assigning its `value` is a runtime panic.

```gray
import @strings

do main() {
    mut b Builder = strings.builder()
    strings.builder_append(b, "hi")
    println(b.value)  // hi
    println(b)        // Builder{value: "hi"}
}
```

### 9.4 Maps Module (`@maps`)

| Function | Signature | Description |
|----------|-----------|-------------|
| `is_empty` | `(m map[K:V]) -> bool` | Check if map is empty |
| `contains_key` | `(m map[K:V], key K) -> bool` | Check if key exists |
| `contains_value` | `(m map[K:V], value V) -> bool` | Check if any entry has the given value |
| `get_keys` | `(m map[K:V]) -> [K]` | Get all keys as an array |
| `get_values` | `(m map[K:V]) -> [V]` | Get all values as an array |
| `get_or_default` | `(m map[K:V], key K, default V) -> V` | Get value or return default if key missing |
| `get_or_insert` | `(&m map[K:V], key K, default V) -> V` | Get the value, or store `default` under `key` and return it if the key is missing |
| `sorted_keys` | `(m map[K:V]) -> [K]` | New array of the keys in ascending order; `K` must be `string`, an integer type, or `char`; strings order byte-wise, matching `strings.compare` |
| `get_and_remove` | `(&m map[K:V], key K) -> (V, bool)` | Remove `key` and return `(value, true)`; if absent the map is unchanged and the result is the zero value of `V` with `false` |
| `find_key` | `(m map[K:V], value V) -> (K, bool)` | Key of the first entry in insertion order whose value equals `value`, with `true`; otherwise the zero value of `K` with `false`; `V` must be a primitive or `string` |
| `remove_key` | `(&m map[K:V], key K)` | Remove key-value pair; does nothing if key absent |
| `clear` | `(&m map[K:V])` | Remove all entries |
| `merge` | `(m1 map[K:V], m2 map[K:V]) -> map[K:V]` | Combine two maps (m2 overwrites on conflict) |
| `is_equal` | `(a map[K:V], b map[K:V]) -> bool` | Structural equality. Compares counts, then iterates the first map's entries in insertion order looking each key up in the second. `K` and `V` must each be a primitive (`i64`, `u64`, `f64`, `bool`, `char`, `u8`, sized variants) or `string`; maps with nested-composite values are rejected at compile time. |

The `==` and `!=` operators on maps are not allowed; use `maps.is_equal(a, b)` for equality. Maps have no defined ordering, so `<` / `<=` / `>` / `>=` on maps is also rejected.

Use `len(m)` to get the number of entries (builtin, no import needed).

### 9.5 Math Module (`@math`)

Unless noted otherwise, all math functions accept any integer or float type (`i8`–`i64`, `u8`–`u64`, `f32`, `f64`). Functions that return the same type as their input are marked with `-> T` below; others specify their return type explicitly.

#### Basic Arithmetic

| Function | Signature | Description |
|----------|-----------|-------------|
| `abs` | `(n T) -> T` | Absolute value |
| `neg` | `(n T) -> T` | Negation |
| `sign` | `(n T) -> i64` | Sign (-1, 0, or 1) |
| `mod` | `(x f64, y f64) -> f64` | Floating-point remainder, carrying the sign of `x` |
| `copysign` | `(x f64, y f64) -> f64` | Magnitude of `x` with the sign of `y` |
| `fma` | `(x f64, y f64, z f64) -> f64` | Fused multiply-add: `x * y + z` with a single rounding step |
| `modf` | `(x f64) -> (f64, f64)` | Integer and fractional parts of `x`, both carrying its sign. Both values must be captured: `mut whole, frac = math.modf(x)` |

#### Min/Max/Clamp

| Function | Signature | Description |
|----------|-----------|-------------|
| `min` | `(a T, b T) -> T` | Minimum of two values. `T` is the arguments' common type, as a binary operator would type them (see [Sized Types](#318-sized-types)) |
| `max` | `(a T, b T) -> T` | Maximum of two values; `T` as for `min` |
| `clamp` | `(value T, min T, max T) -> T` | Clamp value to range [min, max]; `T` as for `min` |

#### Rounding

| Function | Signature | Description |
|----------|-----------|-------------|
| `floor` | `(n T) -> f64` | Round down to nearest integer (returns f64) |
| `ceil` | `(n T) -> f64` | Round up to nearest integer (returns f64) |
| `round` | `(n T) -> f64` | Round to nearest integer (returns f64) |
| `trunc` | `(n T) -> f64` | Truncate toward zero (returns f64) |

#### Powers and Roots

| Function | Signature | Description |
|----------|-----------|-------------|
| `pow` | `(base T, exp T) -> f64` | Raise base to exponent |
| `sqrt` | `(n T) -> f64` | Square root |
| `cbrt` | `(n T) -> f64` | Cube root |
| `hypot` | `(x T, y T) -> f64` | Hypotenuse (sqrt(x^2 + y^2)) |
| `exp` | `(n T) -> f64` | e raised to the power n |
| `exp2` | `(n T) -> f64` | 2 raised to the power n |

#### Logarithms

| Function | Signature | Description |
|----------|-----------|-------------|
| `log` | `(n T) -> f64` | Natural logarithm |
| `log2` | `(n T) -> f64` | Base 2 logarithm |
| `log10` | `(n T) -> f64` | Base 10 logarithm |
| `log_base` | `(value T, base T) -> f64` | Logarithm with custom base |

#### Trigonometry

| Function | Signature | Description |
|----------|-----------|-------------|
| `sin` | `(rad T) -> f64` | Sine |
| `cos` | `(rad T) -> f64` | Cosine |
| `tan` | `(rad T) -> f64` | Tangent |
| `asin` | `(n T) -> f64` | Arc sine |
| `acos` | `(n T) -> f64` | Arc cosine |
| `atan` | `(n T) -> f64` | Arc tangent |
| `atan2` | `(y T, x T) -> f64` | Arc tangent of y/x |
| `sinh` | `(n T) -> f64` | Hyperbolic sine |
| `cosh` | `(n T) -> f64` | Hyperbolic cosine |
| `tanh` | `(n T) -> f64` | Hyperbolic tangent |
| `deg_to_rad` | `(deg T) -> f64` | Degrees to radians |
| `rad_to_deg` | `(rad T) -> f64` | Radians to degrees |

#### Statistical

| Function | Signature | Description |
|----------|-----------|-------------|
| `factorial` | `(n i64) -> i64` | Factorial (n must be non-negative) |
| `gcd` | `(a i64, b i64) -> i64` | Greatest common divisor |
| `lcm` | `(a i64, b i64) -> i64` | Least common multiple |

#### Number Properties

| Function | Signature | Description |
|----------|-----------|-------------|
| `is_prime` | `(n i64) -> bool` | Check if prime |
| `is_even` | `(n i64) -> bool` | Check if even |
| `is_odd` | `(n i64) -> bool` | Check if odd |
| `is_infinite` | `(n f64) -> bool` | Check if infinite |
| `is_nan` | `(n f64) -> bool` | Check if NaN |
| `is_finite` | `(n f64) -> bool` | Check if finite (not infinite or NaN) |
| `is_power_of_two` | `(n i64) -> bool` | Check if a positive power of two; zero and negatives are not |
| `next_power_of_two` | `(n i64) -> i64` | Smallest power of two >= `n`, or 1 when `n <= 0`. Panics above 2^62, where the result would exceed `MAX_I64` |

#### Utility

| Function | Signature | Description |
|----------|-----------|-------------|
| `lerp` | `(a T, b T, t T) -> f64` | Linear interpolation between a and b by factor t |
| `remap` | `(v f64, in_lo f64, in_hi f64, out_lo f64, out_hi f64) -> f64` | Linearly map `v` from `[in_lo, in_hi]` onto `[out_lo, out_hi]` without clamping; panics if `in_lo == in_hi` |
| `approx_equal` | `(a f64, b f64, epsilon f64) -> bool` | True if `abs(a - b) <= epsilon` |
| `distance` | `(x1 T, y1 T, x2 T, y2 T) -> f64` | Euclidean distance between two 2D points |

#### Constants

- `PI` - Pi (3.14159...)
- `E` - Euler's number (2.71828...)
- `PHI` - Golden ratio (1.61803...)
- `SQRT2` - Square root of 2
- `LN2` - Natural log of 2
- `LN10` - Natural log of 10
- `TAU` - Tau (2*Pi)
- `INF` - Positive infinity
- `NEG_INF` - Negative infinity
- `EPSILON` - Smallest representable f64 difference
- `MAX_I64` - Largest value an `i64` can hold (9223372036854775807)
- `MIN_I64` - Smallest value an `i64` can hold (-9223372036854775808)
- `MAX_F64` - Largest finite value an `f64` can hold (1.7976931348623157e308)
- `MIN_F64` - Smallest, i.e. most negative, finite value an `f64` can hold (-1.7976931348623157e308)

### 9.6 Time Module (`@time`)

#### Current Time

| Function | Signature | Description |
|----------|-----------|-------------|
| `now` | `() -> i64` | Current Unix timestamp (seconds) |
| `now_ms` | `() -> i64` | Current Unix timestamp (milliseconds) |
| `now_ns` | `() -> i64` | Current Unix timestamp (nanoseconds) |

#### Time Components

| Function | Signature | Description |
|----------|-----------|-------------|
| `year` | `(timestamp i64) -> i64` | Get year |
| `month` | `(timestamp i64) -> i64` | Get month (1-12) |
| `day` | `(timestamp i64) -> i64` | Get day of month |
| `hour` | `(timestamp i64) -> i64` | Get hour |
| `minute` | `(timestamp i64) -> i64` | Get minute |
| `second` | `(timestamp i64) -> i64` | Get second |
| `weekday` | `(timestamp i64) -> i64` | Get day of week (0=Sunday) |
| `weekday_name` | `(timestamp i64) -> string` | English weekday name (`"Sunday"`..`"Saturday"`), matching `weekday()` numbering |
| `month_name` | `(timestamp i64) -> string` | English month name (`"January"`..`"December"`) |
| `day_of_year` | `(timestamp i64) -> i64` | Day of the year, 1–366 |
| `days_in_month` | `(year i64, month i64) -> i64` | Days in `month` (1–12) of `year`, leap-year aware; panics if `month` is outside 1–12 |
| `is_leap_year` | `(year i64) -> bool` | Check if year is a leap year |

#### Formatting

| Function | Signature | Description |
|----------|-----------|-------------|
| `format` | `(format string, timestamp i64) -> string` | Format time |
| `to_iso` | `(timestamp i64) -> string` | ISO 8601 string |
| `date` | `(timestamp i64) -> string` | Date (YYYY-MM-DD) |
| `to_clock` | `(timestamp i64) -> string` | Time (HH:MM:SS) |
| `humanize` | `(seconds i64) -> string` | Relative phrase for a signed delta: positive is past (`"2 days ago"`), negative is future (`"in 1 hour"`), `0` is `"just now"`; largest whole unit only |
| `format_duration` | `(seconds i64) -> string` | `"1h 30m 15s"`; capped at hours (no days), zero components omitted unless the whole value is zero (`"0s"`), negative gets a leading `-` |

#### Parsing

| Function | Signature | Description |
|----------|-----------|-------------|
| `parse` | `(s string, layout string) -> (i64, Error)` | Parse a time string into a Unix timestamp using strftime-style layout directives |
| `from_parts` | `(year i64, month i64, day i64, hour i64, minute i64, second i64) -> (i64, Error)` | Build a UTC Unix timestamp from calendar parts, the inverse of `year`..`second`; an impossible date or time yields a non-nil error and `0` |
| `parse_duration` | `(s string) -> (i64, Error)` | Parse `"1h30m"`, `"90s"`, `"2d"`, `"1h30m15s"` (units `s m h d`) into total seconds; bad input yields a non-nil error and `0` |

**Behavior:**
- `parse`, `parse_duration` and `from_parts` are fallible functions. Destructure the result (`mut ts, err = time.parse(...)`).
- `mut ts, err = time.parse(...)` — inspect `err` (non-nil on invalid input).
- `mut ts, _ = time.parse(...)` — discard the error; on invalid input `ts` is `0`.

#### Arithmetic

| Function | Signature | Description |
|----------|-----------|-------------|
| `diff` | `(t1 i64, t2 i64) -> i64` | Difference in seconds (t2 - t1); negative if t1 is after t2 |
| `since` | `(t i64) -> i64` | Seconds elapsed from t to now; equivalent to `diff(t, now())` |
| `add_days` | `(timestamp i64, n i64) -> i64` | `timestamp` shifted by `n` days (`n` may be negative); pure Unix arithmetic, no calendar/DST logic |
| `add_hours` | `(timestamp i64, n i64) -> i64` | `timestamp` shifted by `n` hours |
| `add_minutes` | `(timestamp i64, n i64) -> i64` | `timestamp` shifted by `n` minutes |
| `add_months` | `(timestamp i64, n i64) -> i64` | `timestamp` shifted by `n` calendar months (UTC); day and time of day are kept, and the day clamps to the target month's last day (Jan 31 + 1 month is Feb 28, or Feb 29 in a leap year); panics on overflow |
| `add_seconds` | `(timestamp i64, n i64) -> i64` | `timestamp` shifted by `n` seconds |
| `start_of_day` | `(timestamp i64) -> i64` | Unix timestamp of `00:00:00` UTC on the same day |
| `end_of_day` | `(timestamp i64) -> i64` | Unix timestamp of `23:59:59` UTC on the same day (`start_of_day + 86399`) |
| `start_of_month` | `(timestamp i64) -> i64` | Unix timestamp of `00:00:00` UTC on the first day of the same month |
| `end_of_month` | `(timestamp i64) -> i64` | Unix timestamp of `23:59:59` UTC on the last day of the same month; leap-year aware |

These functions panic when an intermediate or final result leaves the `i64` range: `diff`, `since`, `add_days`, `add_hours`, `add_minutes`, `add_months`, `add_seconds`, `start_of_day` and `end_of_day`. `add_months`, `start_of_month` and `end_of_month` panic instead when the timestamp is outside the range of dates that can be broken into parts.

#### Performance Timing

| Function | Signature | Description |
|----------|-----------|-------------|
| `tick` | `() -> i64` | High-resolution timestamp in nanoseconds |
| `elapsed_ms` | `(start_tick i64) -> i64` | Milliseconds elapsed since a tick |

### 9.7 Random Module (`@random`)

| Function | Signature | Description |
|----------|-----------|-------------|
| `rand_f64` | `() -> f64` | Random f64 [0.0, 1.0) |
| `rand_f64` | `(min f64, max f64) -> f64` | Random f64 [min, max); panics if `min` is not less than `max` |
| `rand_i64` | `(min i64, max i64) -> i64` | Random i64 [min, max); panics if `min` is not less than `max` |
| `rand_bool` | `() -> bool` | Random boolean |
| `rand_u8` | `() -> u8` | Random u8 [0, 255] |
| `rand_char` | `() -> char` | Random printable char |
| `rand_char` | `(min char, max char) -> char` | Random char [min, max), never a surrogate (U+D800–U+DFFF); panics if `min` is not less than `max` or the range holds only surrogates |
| `rand_string` | `(length i64, alphabet string) -> string` | String of `length` characters drawn uniformly from `alphabet`; `length` 0 returns `""`; panics if `alphabet` is empty and `length > 0` |
| `rand_bytes` | `(n i64) -> [u8]` | `n` random bytes from the module's RNG (reproducible with `seed`, not cryptographically secure); `n` 0 returns an empty array; panics if `n` is negative |
| `roll_dice` | `(count i64, sides i64) -> i64` | Sum of `count` rolls of a `sides`-sided die, each uniform in `1..sides`; panics if `count` or `sides` is less than 1, or if the sum of the rolls exceeds `i64.MAX` |
| `choice` | `(arr [T]) -> T` | Random element from array |
| `shuffle` | `(arr [T]) -> [T]` | Return shuffled copy |
| `sample` | `(arr [T], n i64) -> [T]` | Return n unique random elements |
| `seed` | `(value i64)` | Seed the random number generator |

### 9.8 JSON Module (`@json`)

| Function | Signature | Description |
|----------|-----------|-------------|
| `decode` | `(text string) -> (map[string:string], Error)` | Decode JSON string to map — always use destructuring; text that is not valid UTF-8 is an error |
| `parse` | `(text string) -> T` | Parse JSON into a `#json` struct (context-dependent) |
| `encode` | `(value T) -> string` | Encode to JSON string. Accepts any primitive (integers, `f32`/`f64`, `char`, `bool`, `string`), a flat array of primitives, a string-keyed map of primitives, or a `#json` struct or array of `#json` structs. `char` encodes as its codepoint number. Each invalid UTF-8 byte in a string is written as U+FFFD. |
| `pretty_print` | `(m map[K:V], indent i64) -> string` | Pretty-print a map as indented JSON |
| `is_valid` | `(text string) -> bool` | Check if valid JSON; text that is not valid UTF-8 is not valid |

`decode` is fallible: destructure the result (`mut m, err = ...` or `mut m, _ = ...`).

### 9.9 IO Module (`@io`)

#### File Reading

| Function | Signature | Description |
|----------|-----------|-------------|
| `read_file` | `(path string) -> string` | Read entire file as a string |
| `read_bytes` | `(path string) -> [u8]` | Read entire file as a byte array |
| `read_lines` | `(path string, limit i64 = 0) -> [string]` | Read the file line by line (strips `\r\n`). `limit` caps how many lines are returned — a count, like `range(0, N)`; `0` reads to EOF. A negative literal `limit` is a compile error. |

#### Standard Input

| Function | Signature | Description |
|----------|-----------|-------------|
| `read_stdin_all` | `() -> string` | Read all of standard input to EOF as one string |
| `stdin_at_eof` | `() -> bool` | `true` when standard input has no more data; waits for input on an interactive stdin |
| `read_stdin_bytes` | `() -> [u8]` | Read all of standard input to EOF as a packed byte array |

#### File Writing

| Function | Signature | Description |
|----------|-----------|-------------|
| `write_file` | `(path string, content string) -> bool` | Write file |
| `append_file` | `(path string, content string) -> bool` | Append to file |
| `write_bytes` | `(path string, data [u8]) -> bool` | Write byte array to file |
| `append_bytes` | `(path string, data [u8]) -> bool` | Append byte array to file |

#### File Operations

| Function | Signature | Description |
|----------|-----------|-------------|
| `file_exists` | `(path string) -> bool` | Check if file exists |
| `is_file` | `(path string) -> bool` | Check if path is a regular file |
| `is_directory` | `(path string) -> bool` | Check if path is a directory |
| `file_size` | `(path string) -> i64` | Get file size in bytes (fallible; see below) |
| `chmod` | `(path string, mode i64) -> bool` | Set permission bits; on Windows only the read-only bit (fallible; see below) |
| `stat` | `(path string) -> FileInfo` | Get file metadata without following a final symlink (fallible; see below) |
| `delete_file` | `(path string) -> bool` | Delete file |
| `copy_file` | `(src string, dst string) -> bool` | Copy file |
| `move_file` | `(src string, dst string) -> bool` | Move file |

#### Directory Operations

| Function | Signature | Description |
|----------|-----------|-------------|
| `list_dir` | `(path string) -> [string]` | List directory entries, sorted by name (byte order) |
| `make_dir` | `(path string) -> bool` | Create directory |
| `make_dir_all` | `(path string) -> bool` | Create directory and all parents |
| `remove_dir` | `(path string) -> bool` | Remove empty directory |
| `remove_dir_all` | `(path string) -> bool` | Remove directory and all contents |
| `walk` | `(path string) -> [string]` | Recursively list all files, each directory sorted by name (byte order) |
| `glob` | `(pattern string) -> [string]` | Match files by glob pattern; `?` and a bracket expression match one character (a codepoint), not one byte; returns empty array on no match |

#### Temporary Files

| Function | Signature | Description |
|----------|-----------|-------------|
| `temp_file` | `() -> string` | Create a temporary file; returns its path. Automatically deleted on exit |
| `temp_dir` | `() -> string` | Create a temporary directory; returns its path. Automatically deleted on exit |

#### Fallible Functions

The functions below are fallible: they return `(T, Error)`, and the tables above show only the success type `T`. Always use destructuring (`mut v, err = ...` or `mut v, _ = ...`) See [Section 4.5](#45-return-value-handling).

| Function | Full signature returns |
|----------|------------------------|
| `read_file` | `(string, Error)` |
| `read_bytes` | `([u8], Error)` |
| `read_lines` | `([string], Error)` |
| `file_size` | `(i64, Error)` |
| `chmod` | `(bool, Error)` |
| `stat` | `(FileInfo, Error)` |
| `write_file` | `(bool, Error)` |
| `append_file` | `(bool, Error)` |
| `delete_file` | `(bool, Error)` |
| `copy_file` | `(bool, Error)` |
| `move_file` | `(bool, Error)` |
| `list_dir` | `([string], Error)` |
| `make_dir` | `(bool, Error)` |
| `make_dir_all` | `(bool, Error)` |
| `remove_dir` | `(bool, Error)` |
| `remove_dir_all` | `(bool, Error)` |
| `walk` | `([string], Error)` |
| `glob` | `([string], Error)` |
| `write_bytes` | `(bool, Error)` |
| `append_bytes` | `(bool, Error)` |
| `temp_file` | `(string, Error)` |
| `temp_dir` | `(string, Error)` |

```gray
// Always use destructuring; single-variable assignment is a compile error
mut content, err = io.read_file("data.txt")
if err != nil {
    println("read failed: ${err.message}")
}

// Discard the error with _
mut content, _ = io.read_file("data.txt")

mut lines, err = io.read_lines("data.txt")
for_each line in lines {
    println(line)
}

mut sz, err = io.file_size("data.txt")
```

#### `FileInfo` Struct

`stat` returns a `FileInfo`. It does not follow a final symlink, so `is_symlink` is accurate. A missing path returns an `Error`. `FileInfo` is reserved as a type name only while `@io` is imported.

| Member | Type | Meaning |
|---|---|---|
| `size` | `i64` | size in bytes |
| `mode` | `i64` | permission bits, also on Windows |
| `mod_time` | `i64` | modification time in seconds since the Unix epoch |
| `is_dir` | `bool` | the path is a directory |
| `is_file` | `bool` | the path is a regular file |
| `is_symlink` | `bool` | the path is a symlink |

```gray
import @io

mut info, err = io.stat("data.txt")
if err == nil {
    println("${info.size} bytes, symlink: ${info.is_symlink}")
}
```

#### `OpenFlag` Enum

`io` provides the `OpenFlag` enum for the mutually-exclusive open modes.
Reachable as `io.O_RDONLY` or `OpenFlag.O_RDONLY` (both denote the same value).
Underlying values: `O_RDONLY` 0, `O_WRONLY` 1, `O_RDWR` 2. `OpenFlag` is
reserved as a type name only while `@io` is imported.

```gray
import @io

mut mode OpenFlag = io.O_RDWR
when mode {
    is .O_RDONLY { }
    is .O_WRONLY { }
    is .O_RDWR   { }
    default      { }
}
```

#### Path Resolution

All relative paths passed to `@io` functions (and any other stdlib function that accepts a file path, including `sqlite.open`) are resolved relative to the **current working directory** of the process, the directory from which the program was launched. They are not resolved relative to the source file that contains the call.

```gray
// Given project layout:
//   project/
//     main.gray
//     src/cli.gray
//     data/config.json

// Running from project/:  gray main.gray
// All of these resolve from project/, regardless of which .gray/.grayscale file calls them:
io.read_file("data/config.json")      // project/data/config.json
io.read_file("./data/config.json")    // same thing
io.read_file("/etc/hosts")            // absolute path, unaffected by cwd
```

### 9.10 OS Module (`@os`)

#### Environment Variables

| Function | Signature | Description |
|----------|-----------|-------------|
| `get_env` | `(name string) -> string` | Get environment variable. Returns `""` for both an unset variable and one explicitly set to `""` |
| `lookup_env` | `(name string) -> (string, bool)` | Get environment variable and whether it is actually set, distinguishing an unset variable from one set to `""` |
| `set_env` | `(name string, value string)` | Set environment variable; panics if `name` is empty or contains `=` |
| `unset_env` | `(name string)` | Remove environment variable; panics if `name` is empty or contains `=` |
| `environ` | `() -> [string]` | Every environment variable of the current process, as `"KEY=VALUE"` strings |

#### System Information

| Function | Signature | Description |
|----------|-----------|-------------|
| `args` | `() -> [string]` | Get command-line arguments |
| `current_dir` | `() -> string` | Get current working directory |
| `home_dir` | `() -> string` | Get the current user's home directory (`$HOME` on Unix, `%USERPROFILE%` on Windows) |
| `find_executable` | `(name string) -> (string, bool)` | Full path of the first executable regular file called `name` on `PATH`, and whether one was found. A `name` containing a path separator is checked directly instead of searched. On Windows the `PATHEXT` extensions are tried and `PATH` is split on `;` |
| `hostname` | `() -> string` | Get machine hostname |
| `pid` | `() -> i64` | Get process ID |
| `current_os` | `() -> Platform` | Get the current OS as a `Platform` enum value |
| `arch` | `() -> string` | Get CPU architecture |
| `cpu_count` | `() -> i64` | Number of logical CPUs available to the process; falls back to 1 |
| `is_tty` | `() -> bool` | True if standard output is a terminal (not a file or pipe) |
| `executable_path` | `() -> (string, Error)` | Absolute path of the running binary; `Error` is `IoFailure` if it cannot be determined, `Unsupported` on a platform without a way to ask |
| `cpu_usage` | `(interval_ms i64) -> (f64, Error)` | Busy percentage (0.0–100.0) of all logical CPUs over a window of `interval_ms`; blocks for the window; panics if `interval_ms` is less than 1 |
| `memory_usage` | `() -> (i64, i64, Error)` | `(used, total)` bytes of physical memory; `used` excludes memory available to new allocations |
| `disk_usage` | `(path string) -> (i64, i64, Error)` | `(used, total)` bytes of the filesystem containing `path`; a missing path returns `(0, 0)` and a `NotFound` Error |
| `load_average` | `() -> ([f64], Error)` | 1, 5 and 15 minute load averages |

The four live metrics are fallible. macOS and Linux are supported; on any other platform (Windows) each returns an Error with code `Unsupported`.

#### Process Execution

| Function | Signature | Description |
|----------|-----------|-------------|
| `exec` | `(cmd string, args [string]) -> (ExecResult, Error)` | Run a subprocess and capture its output. `err` is non-nil only when the process could not be launched; a non-zero exit code is not an error. |

`ExecResult` is reserved as a type name only while `@os` is imported.

| Member | Type | Meaning |
|---|---|---|
| `exit_code` | `i64` | the process's exit code |
| `stdout` | `string` | captured standard output |
| `stderr` | `string` | captured standard error |
| `signal` | `i64` | number of the signal that terminated the process, or `0` when it exited normally; always `0` on Windows |

```gray
mut result, err = os.exec("ls", {"-l", "/tmp"})
if err != nil {
    println("failed to launch: ${err.message}")
    return
}
if result.exit_code != 0 {
    println("exited with error: ${result.stderr}")
}
```

#### `Platform` Enum

`os` provides the `Platform` enum for the mutually-exclusive host-OS values.
Reachable as `os.MAC_OS` or `Platform.MAC_OS` (both denote the same value);
returned by `current_os()`. Underlying values: `MAC_OS` 0, `LINUX` 1,
`WINDOWS` 2, `OTHER` 3. `Platform` is reserved as a type name only while `@os`
is imported.

```gray
import @os

when os.current_os() {
    is .LINUX { println("linux") }
    is .MAC_OS { println("macos") }
    default   { println("other") }
}
```

### 9.11 HTTP Module (`@http`)

HTTP client for making requests. Currently supports HTTP only. Enclose IPv6 literals in brackets, as in `http://[::1]:8080/health`. The `Host` header retains the brackets and includes the port when it differs from 80. Malformed or unbracketed IPv6 literals return `InvalidInput`.

The client uses the same address fallback as `net.connect`. The URL and `Host` header retain the original hostname. Fallback ends when the connection opens. A dropped reply or HTTP error status does not cause the client to replay the request on another address.

#### Request Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `get` | `(url string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)` | GET request — always use destructuring |
| `post` | `(url string, body string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)` | POST request — always use destructuring |
| `put` | `(url string, body string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)` | PUT request — always use destructuring |
| `patch` | `(url string, body string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)` | PATCH request — always use destructuring |
| `delete` | `(url string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)` | DELETE request — always use destructuring |
| `head` | `(url string, headers map[string:[string]] = {:}, max_response_bytes i64 = 1048576) -> (HttpResponse, Error)` | HEAD request — always use destructuring |

`get`, `post`, `put`, `patch`, `delete`, and `head` are fallible: destructure the result (`mut resp, err = ...` or `mut resp, _ = ...`).

`max_response_bytes` counts the entire response as received, including the status line, headers, body and chunk framing. The default is 1,048,576 bytes. A positive value sets the limit in bytes. A response exactly at the limit succeeds. A larger response returns `OutOfRange` without a partial body. Zero removes the explicit limit. Runtime memory and string size limits still apply. A negative value returns `InvalidInput`.

A `Transfer-Encoding: chunked` body is decoded: `resp.body` is the concatenated chunk data, and a malformed chunk returns an Error with code `ParseFailure`. So does a response that ends before the blank line after its headers, or whose body is shorter than its `Content-Length`; replies to `head` and statuses 204 and 304 carry no body and are exempt. Interim `1xx` responses are skipped, and the status, headers and body come from the final response that follows; `101 Switching Protocols` is final. A connection that closes before the final response returns an Error with code `ParseFailure`. A response with neither `Content-Length` nor chunked encoding is read until the connection closes.

A request with a body sends `Content-Type: application/x-www-form-urlencoded` only when the caller's headers name no `Content-Type` (names are compared case-insensitively). `Host`, `Content-Length`, and `Connection` are always set by the client; a caller entry for any of them is not sent.

A failed request returns an Error with a fixed message and a specific code: `Unsupported` for an `https://` URL or an unavailable address family, `InvalidInput` for a malformed URL, the system's code for a failed connection (for example `ConnectionRefused`), `ParseFailure` for a response that is not HTTP, and `Timeout` when the 10 second read timeout elapses.

#### Header values

HTTP headers use `map[string:[string]]`. Parsed names use canonical capitalization. Each value occupies one array element in arrival order, even for a single field. Direct map access uses the exact stored spelling. The helpers match names case-insensitively and write canonical keys.

| Function | Signature | Behavior |
|---|---|---|
| `header_get` | `(headers map[string:[string]], name string) -> string` | Return the first value or `""` if absent. |
| `header_values` | `(headers map[string:[string]], name string) -> [string]` | Return a copy of the values or an empty array if absent. |
| `header_add` | `(&headers map[string:[string]], name string, value string)` | Append one value. |
| `header_set` | `(&headers map[string:[string]], name string, value string)` | Replace all values with one. |

```gray
import @http

fn main() {
    mut headers map[string:[string]] = {:}
    http.header_add(headers, "Set-Cookie", "theme=dark")
    http.header_add(headers, "set-cookie", "lang=en")
    println(http.header_values(headers, "SET-COOKIE"))
}
```

The client rejects duplicate single-value fields such as `Content-Type` in custom headers with `InvalidInput`. Repeated `Content-Length` fields or conflicting length and transfer encoding in a response produce `ParseFailure`.

#### Reusable HTTP clients

`http.request(client HttpClient, method string, url string, body string = "") -> (HttpResponse, Error)` sends a buffered request with the supplied settings. The method must be a nonempty HTTP token. Custom methods such as `PROPFIND` are allowed. A malformed method or invalid configuration returns `InvalidInput`.

`HttpClient{}` uses the following defaults. A literal can override any subset of the fields.

| Field | Type | Default | Behavior |
|-------|------|---------|----------|
| `timeout_ms` | `i64` | `10000` | One positive time budget in milliseconds covers name resolution, connecting, sending, redirects and reading the response. Expiry returns `Timeout`. |
| `max_response_bytes` | `i64` | `1048576` | The same byte limit as `http.get`, including headers and framing. Zero removes the explicit limit. Negative values are invalid. |
| `follow_redirects` | `bool` | `false` | Return the redirect response unless enabled. |
| `max_redirects` | `i64` | `10` | Maximum number of redirects to follow. Negative values are invalid. Exceeding the limit returns `OutOfRange`. |
| `headers` | `map[string:[string]]` | `{:}` | Headers for requests made with this client. |

When enabled, redirects follow relative or absolute `Location` values. Statuses 301, 302 and 303 drop the body and use GET unless the method is HEAD. Statuses 307 and 308 preserve the method and body. A change of host or effective port drops all client headers for the rest of the redirect chain, including custom authentication headers. HTTPS remains unsupported.

```gray
import @http

fn main() {
    client = HttpClient{timeout_ms: 5000, headers: {"Accept": {"application/json"}}}
    resp, err = http.request(client, "GET", "http://127.0.0.1:8080/users")
    if err == nil { println(resp.body) }
}
```

#### Streaming HTTP responses

| Function | Signature |
|----------|-----------|
| `get_stream` | `(url string, headers map[string:[string]] = {:}) -> (HttpStream, Error)` |
| `read` | `(stream HttpStream, max_bytes i64) -> (string, Error)` |
| `close` | `(stream HttpStream)` |

`http.get_stream` sends a GET request and returns as soon as the final response headers arrive. The status lines and headers, including interim responses, may total up to 1,048,576 bytes. The buffered response limit does not apply to the streamed body.

An `HttpStream` has three read-only members. `status` is the HTTP status code (`i64`), `headers` is a `map[string:[string]]` with the same name capitalization as `HttpResponse.headers`, and `is_open` is a `bool`. Copies share the same read position and connection.

`http.read` returns up to `max_bytes` available body bytes, including embedded NUL bytes. A read can return fewer bytes than requested. Only an empty string with a nil error means the body is complete. Chunked responses are decoded as they arrive. A premature end to a declared length or an incomplete or malformed chunked body returns `ParseFailure`. For a connection-delimited body, a clean connection close ends the body. A nonpositive read size returns `InvalidInput`. Reading a closed stream returns `Closed`.

Call `http.close` even after reaching the end of the body. Closing any copy releases the connection and buffers for all copies. Repeated closes are safe.

```gray
import @http

fn download(url string) {
    stream, err = http.get_stream(url)
    if err != nil { return }
    defer http.close(stream)
    mut total i64 = 0
    loop {
        chunk, read_err = http.read(stream, 65536)
        if read_err != nil {
            println(read_err)
            return
        }
        if len(chunk) == 0 { break }
        total += len(chunk)
    }
    println(total)
}
```

#### HttpResponse Type

`HttpResponse` is one type shared by `@http` and `@server`: it is available when either is imported, and `HttpResponse`, `http.HttpResponse` and `server.HttpResponse` all name it. A server handler can return a response from `http.get` unchanged.

| Field | Type | Description |
|-------|------|-------------|
| `status` | `i64` | HTTP status code |
| `body` | `string` | Response body |
| `headers` | `map[string:[string]]` | Response headers; names are canonicalized (the first letter of each hyphen-separated word is uppercase, the rest lowercase), so the content type is `headers["Content-Type"][0]` whatever case the server sent |

```gray
import @server

do main() {
    mut response = server.text(200, "hi")
    println(response.status)                   // 200
    println(response.headers["Content-Type"][0])  // text/plain
    println(response)                          // HttpResponse{status: 200, body: "hi", headers: {"Content-Type": {"text/plain"}}}
}
```

### 9.12 Crypto Module (`@crypto`)

| Function | Signature | Description |
|----------|-----------|-------------|
| `sha256` | `(data string) -> string` | SHA-256 hash (hex) |
| `sha1` | `(data string) -> string` | SHA-1 hash (hex). Broken for collision resistance; ships for HMAC-SHA1 / TOTP |
| `sha512` | `(data string) -> string` | SHA-512 hash (hex) |
| `md5` | `(data string) -> string` | MD5 hash (hex) |
| `hmac_sha256` | `(key string, data string) -> string` | RFC 2104 HMAC-SHA-256 (hex) |
| `hmac_sha1` | `(key string, data string) -> string` | RFC 2104 HMAC-SHA-1 (hex) |
| `constant_time_equal` | `(a string, b string) -> bool` | Compare without an early return on mismatch; a length difference is folded into the result |
| `crc32` | `(data string) -> u64` | IEEE CRC-32 checksum (polynomial `0xEDB88320`). A checksum, not a cryptographic hash |
| `entropy` | `(data string) -> f64` | Shannon entropy of `data` in bits per byte (0.0–8.0); `""` returns `0.0` |
| `totp` | `(secret string, timestamp i64, digits i64) -> string` | RFC 6238 TOTP over the raw secret bytes (SHA-1, 30 s step), zero-padded to `digits`; panics if `digits` is outside 1–9 |
| `random_hex` | `(length i64) -> string` | Cryptographically secure random hex string |

### 9.13 Encoding Module (`@encoding`)

#### String Encoding

| Function | Signature | Description |
|----------|-----------|-------------|
| `base64_encode` | `(s string) -> string` | Encode to base64 |
| `base64_decode` | `(s string) -> (string, Error)` | Decode from base64; returns an error on malformed input |
| `base64_url_encode` | `(s string) -> string` | Encode to unpadded URL-safe base64 (`-_`, no `=`) |
| `base64_url_decode` | `(s string) -> (string, Error)` | Decode URL-safe base64, with or without padding; returns an error on malformed input |
| `hex_encode` | `(s string) -> string` | Encode to hex |
| `hex_decode` | `(s string) -> (string, Error)` | Decode from hex; returns an error on malformed input |
| `url_encode` | `(s string) -> string` | URL percent-encode |
| `url_decode` | `(s string) -> (string, Error)` | URL percent-decode; returns an error on a malformed escape |
| `html_escape` | `(s string) -> string` | Escape `& < > " '` as HTML entities |
| `html_unescape` | `(s string) -> string` | Resolve named and numeric HTML entities |
| `shell_escape` | `(s string) -> string` | Quote a string as one argument for the platform shell (POSIX or cmd.exe) |

#### Byte Conversion

| Function | Signature | Description |
|----------|-----------|-------------|
| `from_string` | `(s string) -> [u8]` | Create from UTF-8 string |
| `from_hex` | `(hex string) -> ([u8], Error)` | Decode hex string; returns an error on malformed input |
| `from_base64` | `(b64 string) -> ([u8], Error)` | Decode base64 string; returns an error on malformed input |
| `to_string` | `(bytes [u8]) -> string` | Convert to UTF-8 string |
| `to_hex` | `(bytes [u8]) -> string` | Encode to hex string |
| `to_base64` | `(bytes [u8]) -> string` | Encode to base64 string |

### 9.14 UUID Module (`@uuid`)

`UUID` is a struct type (see [Section 2.5](#25-keywords)) with one read-only member, `value`, the canonical 36-character hyphenated string. Printing a `UUID` gives `UUID{value: "..."}`; `to_string()` returns the string alone. All generator and parse functions return `UUID`.

| Member | Type | Meaning |
|---|---|---|
| `value` | `string` | canonical 36-character hyphenated form |

```gray
import @uuid

do main() {
    mut id = uuid.parse("550e8400-e29b-41d4-a716-446655440000")
    println(id.value)  // 550e8400-e29b-41d4-a716-446655440000
    println(id)        // UUID{value: "550e8400-e29b-41d4-a716-446655440000"}
}
```

| Function | Signature | Description |
|----------|-----------|-------------|
| `generate` | `() -> UUID` | Generate UUID v4 (hyphenated, 36 chars) |
| `generate_time_ordered` | `() -> UUID` | RFC 9562 v7 (time-ordered), hyphenated, lowercase. Sorts by creation time |
| `generate_v5` | `(namespace UUID, name string) -> UUID` | Deterministic RFC 4122 v5 (name-based, SHA-1) |
| `generate_compact` | `(id UUID) -> string` | Strip hyphens from a UUID, returning a 32-char hex string |
| `parse` | `(s string) -> UUID` | Validate and normalize a 36-char hyphenated UUID to lowercase. Panics on invalid input — gate with `is_valid()` for a non-panicking check |
| `to_string` | `(id UUID) -> string` | Convert UUID to its 36-char hyphenated string representation |
| `to_bytes` | `(id UUID) -> [u8]` | The 16 raw bytes, big-endian order |
| `from_bytes` | `(bytes [u8]) -> UUID` | Build a UUID from 16 raw bytes, verbatim. Panics if fewer than 16 |
| `version` | `(id UUID) -> i64` | The version nibble (1–8); 0 for the nil UUID |
| `timestamp` | `(id UUID) -> (i64, bool)` | Embedded creation time as Unix ms; the bool is true only for v1/v7 — always destructure |
| `is_valid` | `(s string) -> bool` | Validate UUID format |

| Constant | Type | Value |
|----------|------|-------|
| `NIL_UUID` | `UUID` | All-zero UUID (`00000000-0000-0000-0000-000000000000`) |

UUID randomness comes from `getentropy()` (macOS, BSDs, glibc 2.25+) with a fallback to `/dev/urandom`, suitable for security-sensitive identifiers.

### 9.15 Binary Module (`@binary`)

Binary encoding/decoding for integers and floats in little-endian (le) and big-endian (be) formats. Each `encode_<T>` function takes a value of type `T` and returns its bytes as `[u8]`; each `decode_<T>` function takes `[u8]` and returns a `T`.

#### 8-bit

| Function | Description |
|----------|-------------|
| `encode_i8`, `decode_i8` | Signed 8-bit |
| `encode_u8`, `decode_u8` | Unsigned 8-bit |

#### 16-bit

| Function | Description |
|----------|-------------|
| `encode_i16_le`, `encode_i16_be`, `decode_i16_le`, `decode_i16_be` | Signed 16-bit |
| `encode_u16_le`, `encode_u16_be`, `decode_u16_le`, `decode_u16_be` | Unsigned 16-bit |

#### 32-bit

| Function | Description |
|----------|-------------|
| `encode_i32_le`, `encode_i32_be`, `decode_i32_le`, `decode_i32_be` | Signed 32-bit |
| `encode_u32_le`, `encode_u32_be`, `decode_u32_le`, `decode_u32_be` | Unsigned 32-bit |

#### 64-bit

| Function | Description |
|----------|-------------|
| `encode_i64_le`, `encode_i64_be`, `decode_i64_le`, `decode_i64_be` | Signed 64-bit |
| `encode_u64_le`, `encode_u64_be`, `decode_u64_le`, `decode_u64_be` | Unsigned 64-bit |

#### 128-bit

| Function | Description |
|----------|-------------|
| `encode_i128_le`, `encode_i128_be`, `decode_i128_le`, `decode_i128_be` | Signed 128-bit |
| `encode_u128_le`, `encode_u128_be`, `decode_u128_le`, `decode_u128_be` | Unsigned 128-bit |

#### 256-bit

| Function | Description |
|----------|-------------|
| `encode_i256_le`, `encode_i256_be`, `decode_i256_le`, `decode_i256_be` | Signed 256-bit |
| `encode_u256_le`, `encode_u256_be`, `decode_u256_le`, `decode_u256_be` | Unsigned 256-bit |

#### Floats

| Function | Description |
|----------|-------------|
| `encode_f32_le`, `encode_f32_be`, `decode_f32_le`, `decode_f32_be` | 32-bit float |
| `encode_f64_le`, `encode_f64_be`, `decode_f64_le`, `decode_f64_be` | 64-bit float |

### 9.16 SQLite Module (`@sqlite`)

SQLite database access for persistent storage.

| Function | Signature | Description |
|----------|-----------|-------------|
| `open` | `(path string) -> (Database, Error)` | Open or create a SQLite database |
| `close` | `(db Database)` | Close database connection |
| `exec` | `(db Database, sql string) -> (bool, Error)` | Execute a SQL statement (no rows returned) |
| `exec_params` | `(db Database, sql string, params [string]) -> (bool, Error)` | Execute a parameterized SQL statement; bind values for `?` placeholders |
| `query` | `(db Database, sql string) -> ([map[string:string]], Error)` | Execute a SELECT query, returns array of row maps |
| `query_params` | `(db Database, sql string, params [string]) -> ([map[string:string]], Error)` | Execute a parameterized SELECT query; bind values for `?` placeholders |

`open`, `exec`, `exec_params`, `query`, and `query_params` are fallible: destructure the result (`mut v, err = ...` or `mut v, _ = ...`).

`exec_params`, `query`, and `query_params` accept a single SQL statement. Anything but whitespace, comments or semicolons after it returns an `Error` with code `InvalidInput`, and no statement runs.

For `exec_params` and `query_params`, the number of values in `params` must equal the number of placeholders. A different count returns an `Error` with code `InvalidInput`, and no statement runs.

> 💡 **Tip:** For any user-supplied value, use `exec_params` / `query_params` with `?` placeholders rather than interpolating into the SQL string — parameter binding prevents SQL injection.

```gray
import @sqlite

mut db, err = sqlite.open("myapp.db")
if err != nil { println("open failed: ${err}") }

mut ok, _ = sqlite.exec(db, "CREATE TABLE IF NOT EXISTS users (id INTEGER PRIMARY KEY, name TEXT)")
mut ok, _ = sqlite.exec(db, "INSERT INTO users (name) VALUES ('Alice')")

mut rows, err = sqlite.query(db, "SELECT * FROM users")
if err != nil { println("query failed: ${err}") }
for_each row in rows {
    println(row["name"])
}

sqlite.close(db)
```

#### Database Members

| Member | Type | Meaning |
|---|---|---|
| `path` | `string` | the path given to `open` |
| `is_open` | `bool` | the database has not been closed |

Members are read-only. A closed `Database` keeps its `path`; a zero-value one reads `""` and `false`.

```gray
import @sqlite

do main() {
    mut db, err = sqlite.open(":memory:")
    assert(err == nil, "open failed")
    println(db)          // Database{path: ":memory:", is_open: true}
    sqlite.close(db)
    println(db.is_open)  // false
}
```

### 9.17 Server Module (`@server`)

An HTTP server module with dynamic handlers and path parameters.

#### Routing

| Function | Signature | Description |
|----------|-----------|-------------|
| `add_router` | `() -> Router` | Create a new router |
| `add_route` | `(router Router, method string, path string, handler func(HttpRequest) -> HttpResponse)` | Add a route with handler function |
| `listen` | `(router Router, port i64, host string = "0.0.0.0")` | Start HTTP server on port, bound to host (default `"0.0.0.0"`), which takes the same forms as in `net.listen`; blocks until killed. If it cannot listen (the port is in use or outside 0 to 65535, permission is denied, or the host does not resolve) it panics, naming the system's reason |
| `serve` | `(app HttpServer, router Router) -> Error` | Start a server with the supplied settings and router. Blocks on success and returns an error if startup fails |
| `cors` | `(router Router, origin string)` | Enable CORS with the given origin |
| `add_middleware` | `(router Router, middleware func(^HttpRequest, ^HttpResponse))` | Register a middleware function |

A request runs the first route registered for its method and path. `HEAD` on a path with no `HEAD` route runs the matching `GET` route. No response to `HEAD` carries a body, and its `Content-Length` is the length the body would have had. For any other method with no route on a path that has routes, the server answers `405 Method Not Allowed` with an `Allow` header listing the accepted methods, except that with CORS enabled `OPTIONS` is answered `204 No Content`. A route registered for `HEAD` or `OPTIONS` takes precedence over these. A path with no routes is answered `404 Not Found`. Middleware runs on these generated responses too. A `204` response is sent without a body or `Content-Length`.

#### HttpServer configuration

Import `@server` to use `HttpServer`. A literal such as `HttpServer{host: "127.0.0.1", max_connections: 500}` uses the defaults for every omitted field. The router supplies the routes, middleware and CORS settings independently.

| Field | Type | Default | Meaning |
|---|---|---|---|
| `host` | `string` | `"0.0.0.0"` | Listening address |
| `port` | `i64` | `8080` | Listening port |
| `read_timeout_ms` | `i64` | `30000` | Milliseconds from acceptance to receipt of the complete request |
| `write_timeout_ms` | `i64` | `30000` | Milliseconds to send the entire response, starting with the first write attempt |
| `max_connections` | `i64` | `1024` | Simultaneous connections per server |
| `max_request_bytes` | `i64` | `1048576` | Maximum combined size of the request line, headers, separators and body in bytes |
| `dual_stack` | `bool` | `false` | With host `"::"`, accept IPv4 and IPv6 on one listener. Other hosts with this option enabled return `InvalidInput`. An unavailable mode returns `Unsupported`. |

`server.serve` returns `InvalidInput` before listening if the host is empty, contains a NUL byte or exceeds 255 bytes, the port is outside 1 through 65535, or any timeout or limit is zero or negative. If the host cannot be resolved or the socket cannot listen, it returns the corresponding error, such as `AddressInUse`.

Each deadline applies to the whole operation. Progress does not restart the timer. A timeout closes only that connection. Excess connections receive `503 Service Unavailable`. Requests exceeding the configured size or the runtime ceiling of 2147483647 bytes receive `413 Payload Too Large`. The server grows the request buffer as data arrives.

#### Router Members

| Member | Type | Meaning |
|---|---|---|
| `route_count` | `i64` | routes added |
| `middleware_count` | `i64` | middleware functions added |
| `cors_origin` | `string` | the CORS origin, or `""` when CORS is off |

Members are read-only. A zero-value `Router` reads `0`, `0` and `""`.

```gray
import @server

do home(req HttpRequest) -> HttpResponse {
    return server.text(200, "Welcome!")
}

do main() {
    mut router = server.add_router()
    server.add_route(router, "GET", "/", ()home)
    server.cors(router, "*")
    println(router.route_count)  // 1
    println(router)              // Router{route_count: 1, middleware_count: 0, cors_origin: "*"}
}
```

#### Response Builders

| Function | Signature | Description |
|----------|-----------|-------------|
| `text` | `(status i64, body string) -> HttpResponse` | Response with `headers["Content-Type"][0]` set to `text/plain` |
| `json` | `(status i64, body string) -> HttpResponse` | Response with `headers["Content-Type"][0]` set to `application/json` |
| `html` | `(status i64, body string) -> HttpResponse` | Response with `headers["Content-Type"][0]` set to `text/html` |
| `redirect` | `(status i64, url string) -> HttpResponse` | Response with an empty body and `headers["Location"][0]` set to `url` |

A handler can forward an `HttpResponse` from the client. The server writes each value on a separate line, including each `Set-Cookie`. It supplies its own framing and omits upstream `Content-Length`, `Transfer-Encoding` and `Connection` fields. Invalid duplicate response fields produce `500 Internal Server Error`.

With `server.listen`, a request has 30 seconds in total to arrive, counted from the connection being accepted. A connection that has not sent a complete request by then is closed without a response, however slowly it is still sending, and so is one whose headers are cut short by the peer closing the connection. With either server function, a request whose body ends before its declared `Content-Length` because the peer closed the connection is answered `400 Bad Request`, and one whose headers, or headers and declared body, do not fit within the request limit (a 64 KiB buffer including the terminating byte for `server.listen`) is answered `413 Payload Too Large`. No handler or middleware runs for any of these.

A client that disconnects while its response is being sent ends only that connection; the server keeps serving others.

A panic while a handler or middleware runs, including a call to `panic()` and a failed `assert`, ends only that request. The panic message is printed to standard error, the client receives `500 Internal Server Error`, and the server keeps serving others. The same applies to a response that panics as it is sent, such as one with CR or LF in a header. Pending `defer`/`ensure` calls of the request do not run, so a mutex or spinlock it holds stays locked, an arena it made with `mem.arena()` is not freed, and a map it was iterating with `for_each` cannot be modified again. A panic on a thread the handler spawned ends the program.

#### Request Type

The `HttpRequest` type is only available when `@server` is imported. Importing `@http` alone does not provide this type.

Every handler receives an `HttpRequest` struct:

| Field | Type | Description |
|-------|------|-------------|
| `method` | `string` | HTTP method (GET, POST, etc.) |
| `path` | `string` | Request path, percent-decoded |
| `query` | `map[string:string]` | Query parameters, percent-decoded |
| `headers` | `map[string:[string]]` | Request headers |
| `params` | `map[string:string]` | Path parameters (from `:param` segments), percent-decoded |
| `body` | `string` | Raw request body |

The path and path parameters are percent-decoded, and a `+` in them stays a `+`. Routes are matched segment by segment on the encoded path, so `%2F` is part of a segment and never separates two. A path with a malformed escape or `%00` is answered `400 Bad Request`, and no handler or middleware runs. `req.params` holds only the parameters of the route whose handler runs, and is empty when no route runs.

The query is split on `&`, then each parameter at its first `=`. Keys and values are percent-decoded, with `+` read as a space. A parameter without `=` has an empty value, the first value of a repeated key is kept, and a parameter with a malformed escape is left out.

```gray
import @server

do home(req HttpRequest) -> HttpResponse {
    return server.text(200, "Welcome!")
}

do get_user(req HttpRequest) -> HttpResponse {
    mut id = req.params["id"]
    return server.json(200, "{\"id\": \"${id}\"}")
}

do main() {
    mut r = server.add_router()
    server.cors(r, "*")
    server.add_route(r, "GET", "/", ()home)
    server.add_route(r, "GET", "/users/:id", ()get_user)
    server.listen(r, 8080)
}
```

A handler reads the request through its members. For a `GET /items/7` request on the route `/items/:id`:

```gray
import @server

do show(req HttpRequest) -> HttpResponse {
    println("${req.method} ${req.path}")  // GET /items/7
    println(req.params["id"])             // 7
    return server.text(200, "ok")
}
```

### 9.18 Regex Module (`@regex`)

Regular expression operations using POSIX extended regex syntax.

| Function | Signature | Description |
|----------|-----------|-------------|
| `is_valid` | `(pattern string) -> bool` | Check if pattern is valid regex |
| `is_match` | `(pattern string, text string) -> bool` | Check if pattern matches text |
| `find` | `(pattern string, text string) -> (string, Error)` | First match — always use destructuring |
| `find_all` | `(pattern string, text string) -> ([string], Error)` | All matches — always use destructuring |
| `find_groups` | `(pattern string, text string) -> ([string], Error)` | Capture groups of the first match (index 0 is the whole match) — always use destructuring |
| `find_all_groups` | `(pattern string, text string) -> ([[string]], Error)` | Capture groups for every match — always use destructuring |
| `replace` | `(pattern string, text string, replacement string) -> (string, Error)` | Replace matches — always use destructuring |
| `split` | `(pattern string, text string) -> ([string], Error)` | Split by pattern — always use destructuring |
| `count` | `(pattern string, text string) -> (i64, Error)` | Number of non-overlapping matches — always use destructuring |
| `escape` | `(s string) -> string` | Backslash-escape regex metacharacters so `s` matches literally |

`find`, `find_all`, `find_groups`, `find_all_groups`, `replace`, `split`, and `count` are fallible: destructure the result (`mut v, err = ...` or `mut v, _ = ...`).


On every platform, `.` and a bracket expression match one character (a codepoint), not one byte: `^.$` matches `é`, `^..$` does not, and `[é]` matches `é` and nothing else. An invalid UTF-8 byte in the text is one U+FFFD character: it matches `.` and a negated bracket expression, and it never makes the match fail.POSIX ERE has no Perl-style shorthand classes. `\d`, `\w`, `\s`, `\b` (and `\D`, `\W`, `\S`, `\B`) are rejected as invalid patterns — use the POSIX bracket classes instead: `[[:digit:]]`, `[[:alnum:]_]`, `[[:space:]]`. The classes match ASCII characters only, as in the `chars` module; `[[:alpha:]]` does not match `é`.

### 9.19 CSV Module (`@csv`)

Reading and writing CSV (Comma-Separated Values) data.

| Function | Signature | Description |
|----------|-----------|-------------|
| `parse` | `(csv_string string) -> [[string]]` | Parse CSV string to 2D array; panics on malformed quoting: an unterminated quote, text after a closing quote, or a quote inside an unquoted field |
| `parse_delimited` | `(csv_string string, delimiter char) -> [[string]]` | Like `parse`, but fields split on `delimiter` (e.g. `'\t'`, `';'`; a multi-byte delimiter splits on the whole codepoint); RFC 4180 quoting still applies |
| `detect_delimiter` | `(sample string) -> char` | Most frequent of `,` `;` `\t` `\|` on the first line of `sample`, defaulting to `,` |
| `encode` | `(data [[string]]) -> string` | Encode 2D array to CSV string; a field containing `,`, `"`, CR, or LF is quoted per RFC 4180 with embedded `"` doubled |
| `headers` | `(data [[string]]) -> [string]` | Extract header row from parsed CSV data |
| `to_maps` | `(data [[string]]) -> [map[string:string]]` | Rows 1..N as maps keyed by header name (short row omits keys, long row drops extras); `<= 1` row gives an empty array |
| `from_maps` | `(rows [map[string:string]]) -> [[string]]` | Inverse of `to_maps`; header is the union of keys in first-seen order, a missing key becomes `""` |
| `column` | `(data [[string]], name string) -> [string]` | Values under header `name`, excluding the header cell; panics if `name` is not a header |
| `select` | `(data [[string]], names [string]) -> [[string]]` | Project the named columns in order, keeping the header row; panics on an unknown name |
| `filter_rows` | `(data [[string]], predicate func([string]) -> bool) -> [[string]]` | Keep row 0 unconditionally and each later row where `predicate` is true; the header is never passed to `predicate` |
| `sort_by_column` | `(data [[string]], name string) -> [[string]]` | New array with data rows stably sorted ascending lexicographically by column `name`; header stays first; panics on an unknown name |

### 9.20 Net Module (`@net`)

TCP sockets and DNS resolution.

| Function | Signature | Description |
|----------|-----------|-------------|
| `connect` | `(host string, port i64, config SocketConfig = SocketConfig{}) -> (Socket, Error)` | Connect to a remote host on a port from 1 to 65535. Any other port is `InvalidInput`. |
| `listen` | `(port i64, host string = "0.0.0.0") -> (Listener, Error)` | Bind an IPv4 address, an unbracketed IPv6 address or the first supported address of a hostname. The default listens on all IPv4 interfaces. An unresolved or empty host returns `NotFound`. Port 0 requests an available port. Ports outside 0 through 65535 return `InvalidInput`. |
| `listen_config` | `(config ListenerConfig) -> (Listener, Error)` | Open a TCP listener with configurable queue capacity and address reuse. |
| `accept` | `(listener Listener, config SocketConfig = SocketConfig{}) -> (Socket, Error)` | Apply the settings to the accepted socket. The listener and the wait for a connection are unchanged. |
| `send` | `(sock Socket, data string) -> (i64, Error)` | Send all of `data` over a socket, looping over short writes; returns `len(data)` on success, or the bytes written so far with an Error — always use destructuring |
| `receive` | `(sock Socket, max_bytes i64) -> (string, Error)` | Receive up to `max_bytes` bytes from a socket — always use destructuring |
| `receive_line` | `(sock Socket, max_bytes i64) -> (string, Error)` | Receive one line, without its trailing `\n` or `\r\n`; bytes read past the newline stay on the socket for the next receive. A line over `max_bytes` is `OutOfRange`; a close before any byte is `Closed`, a close after a partial line returns that partial line — always use destructuring |
| `close` | `(sock Socket)` | Close a socket or listener |
| `set_timeout` | `(sock Socket, ms i64)` | Override both read and write timeouts on an established socket in milliseconds. |
| `resolve` | `(hostname string) -> (string, Error)` | Return the first supported IPv4 or IPv6 address in system resolver order. |
| `resolve_all` | `(hostname string) -> ([string], Error)` | Return all distinct IPv4 and IPv6 addresses in system resolver order. A direct IP address produces one entry. |

`connect`, `listen`, `listen_config`, `accept`, `send`, `receive`, `receive_line`, `resolve`, and `resolve_all` are fallible. Destructure the result (`mut v, err = ...` or `mut v, _ = ...`).

`connect` tries each distinct address in the order returned by `resolve_all` and stops at the first successful connection. If no supported address resolves, all three functions return `NotFound`. If every connection attempt fails, `connect` returns the last connection error unless the overall deadline has expired.

`net.listen_config(ListenerConfig{port: p, host: h})` behaves like `net.listen(p, h)`. Omitted fields keep their defaults. Changing the configuration later leaves the open listener unchanged. Use `SocketConfig` with `accept` to configure each incoming connection separately.

| ListenerConfig field | Default | Behavior |
|---|---|---|
| `host string` | `"0.0.0.0"` | Bind to this address or hostname using the same resolution rules as `listen`. |
| `port i64` | `0` | Zero requests an available port. Values outside 0 through 65535 return `InvalidInput`. |
| `backlog i64` | `128` | Requested number of pending connections. The operating system may cap it. Zero and negative values return `InvalidInput`. |
| `reuse_address bool` | `true` | Allow address reuse under the platform's binding rules. A second listener cannot take over the same live endpoint. |
| `dual_stack bool` | `false` | Enable IPv4 and IPv6 together on the IPv6 wildcard address `"::"`. Other hosts with this option enabled return `InvalidInput`. |

IPv6 listeners default to IPv6 only. If the requested mode is unavailable, the operation returns `Unsupported`. Use bare IPv6 literals such as `"::1"` with `net` functions. Malformed IPv6 literals return `InvalidInput`. `Socket.remote_host` and `Listener.host` omit brackets and ports.

Omitting the configuration is equivalent to passing `SocketConfig{}`. You can reuse the same configuration for independent connections. A negative timeout returns `InvalidInput` unless the operation ignores that field.

| SocketConfig field | Default | Behavior |
|---|---|---|
| `connect_timeout_ms i64` | `0` | Zero keeps the system default. A positive value covers DNS resolution and all connection attempts in milliseconds. Each attempt gets an equal share of the remaining time among untried addresses. Expiry returns `Timeout`. The budget ends when the connection opens. `accept` ignores this field. |
| `read_timeout_ms i64` | `0` | Maximum wait for incoming data in milliseconds. Zero sets no explicit limit. |
| `write_timeout_ms i64` | `0` | Maximum wait when sending data in milliseconds. Zero sets no explicit limit. |
| `keep_alive bool` | `false` | Enable TCP keep-alive probes. |
| `no_delay bool` | `false` | Disable Nagle's algorithm. |

`close` closes the socket or listener behind every copy of the handle, and wakes a thread blocked on it. After that, `send`, `receive`, `receive_line` and `accept` return an Error with code `Closed`, and `close` and `set_timeout` do nothing. A zero-value `Socket` or `Listener` behaves like a closed one.

#### Socket and Listener Members

| `Socket` member | Type | Meaning |
|---|---|---|
| `remote_host` | `string` | peer IP address |
| `remote_port` | `i64` | peer port |
| `is_open` | `bool` | the socket has not been closed |

| `Listener` member | Type | Meaning |
|---|---|---|
| `host` | `string` | bound IP address |
| `port` | `i64` | bound port; after listening on port `0`, the port the system chose |
| `is_open` | `bool` | the listener has not been closed |

Members are read-only. A closed or zero-value `Socket` or `Listener` reads `""`, `0` and `false`.

```gray
import @net

do main() {
    mut listener, listen_err = net.listen(0, "127.0.0.1")
    assert(listen_err == nil, "listen failed")
    mut sock, connect_err = net.connect("127.0.0.1", listener.port)
    assert(connect_err == nil, "connect failed")
    println(listener.host)     // 127.0.0.1
    println(sock.remote_host)  // 127.0.0.1
    net.close(sock)
    println(sock)              // Socket{remote_host: "", remote_port: 0, is_open: false}
    net.close(listener)
    println(listener)          // Listener{host: "", port: 0, is_open: false}
}
```

### 9.21 Threads Module (`@threads`)

Thread lifecycle management. Compiler-only feature; requires POSIX threads.

| Function | Signature | Description |
|----------|-----------|-------------|
| `spawn` | `(fn func()) -> Thread` | Spawn a new thread running `fn`, any `func()` value |
| `spawn_arg` | `(fn func(T1, ...), arg1 T1, ...) -> Thread` | Spawn a new thread running `fn` with one or more arguments. The function must return no value and have one parameter per argument. Each argument must match its parameter's type exactly, in order. Each parameter receives an independent copy, even when the same value is passed twice. A parameter declared with `&` can modify its copy without changing the caller's value. Arguments cannot contain pointers or function values. Strings, arrays and maps, including those inside structs, are copied into the new thread so the spawner's scope may exit before the thread reads them. A `Channel`, `Mutex` or `SpinLock` handle refers to the same object in both threads |
| `join` | `(t Thread)` | Wait for a thread to finish |
| `detach` | `(t Thread)` | Release ownership; the thread runs independently. After detach the handle must not be joined or queried |
| `is_alive` | `(t Thread) -> bool` | True while the thread's body has not returned. Not valid after `detach` or `join` |
| `get_id` | `() -> i64` | Get the current thread's ID |
| `yield` | `()` | Hint the scheduler to run another runnable thread |
| `thread_count` | `() -> i64` | Number of live threads spawned through this module (excludes main and non-Grayscale threads) |

A `Thread` that `spawn` did not return (a zero-value one), or one already passed to `join` or `detach`, is a runtime panic in `join`, `detach`, and `is_alive`. `join` and `detach` clear the handle they are given, and a copy of that handle made earlier is rejected the same way.

#### Thread Members

| Member | Type | Meaning |
|---|---|---|
| `is_alive` | `bool` | the thread's body has not returned |

`is_alive` is read-only and, unlike the `is_alive` function, never panics: a zero-value handle, or one passed to `join` or `detach`, reads `false`.

```gray
import @threads

do work() {}

unsafe do main() {
    mut t = threads.spawn(()work)
    threads.join(t)
    println(t.is_alive)  // false
    println(t)           // Thread{is_alive: false}
}
```

### 9.22 Sync Module (`@sync`)

Synchronization primitives for thread-safe access to shared data. Compiler-only feature; requires POSIX threads.

| Function | Signature | Description |
|----------|-----------|-------------|
| `mutex` | `() -> Mutex` | Create a new mutex |
| `lock` | `(m Mutex)` | Acquire a mutex |
| `unlock` | `(m Mutex)` | Release a mutex |
| `try_lock` | `(m Mutex) -> bool` | Try to acquire a mutex (non-blocking); true if acquired, false if already locked |
| `destroy` | `(m Mutex)` | Destroy a mutex |

A `Mutex` that `mutex()` did not create (a zero-value one, such as a `Mutex` field of a struct made with `new()`), or one already destroyed, is a runtime panic in every function above, rather than a lock that excludes nothing. `destroy` clears the handle it is given, and a copy of that handle made earlier is rejected the same way.

A `Mutex` has no members. It prints as `Mutex{0x...}`, or `Mutex{nil}` when never created or destroyed.

```gray
import @sync

do main() {
    mut m = sync.mutex()
    println(m)  // Mutex{0x...}
    sync.destroy(m)
    println(m)  // Mutex{nil}
}
```

### 9.23 Channels Module (`@channels`)

Message passing between threads. Compiler-only feature; requires POSIX threads.

| Function | Signature | Description |
|----------|-----------|-------------|
| `open` | `(capacity i64) -> Channel` | Create a buffered channel |
| `send` | `(ch Channel, value i64)` | Send an i64 value into a channel |
| `receive` | `(ch Channel) -> i64` | Receive an i64 value from a channel (blocks if empty) |
| `close` | `(ch Channel)` | Close a channel |
| `try_send` | `(ch Channel, value i64) -> bool` | Non-blocking send; returns false if full |
| `try_receive` | `(ch Channel) -> (i64, bool)` | Non-blocking receive; returns value and success |

A capacity below 1 is a runtime panic, as is a capacity whose buffer cannot be allocated or exceeds `--arena-limit`. `send` on a closed channel is a runtime panic, including a `send` that was blocked on a full channel when it closed; `try_send` returns false instead.

Channels are **i64-only**. Sending non-i64 types (`string`, `f64`, `bool`, etc.) is a compile-time error.

A `Channel` that `open` did not create (a zero-value one) is a runtime panic in every function above.

#### Channel Members

| Member | Type | Meaning |
|---|---|---|
| `capacity` | `i64` | buffer size |
| `count` | `i64` | values waiting |
| `is_closed` | `bool` | `close()` was called |

Members are read-only. Reading one never panics: a zero-value `Channel` reads `0`, `0` and `false`.

```gray
import @channels

do main() {
    mut ch = channels.open(4)
    channels.send(ch, 1)
    println("${ch.count} of ${ch.capacity}")  // 1 of 4
    println(ch)  // Channel{capacity: 4, count: 1, is_closed: false}
}
```

### 9.24 Memory Module (`@mem`)

Arena-based memory allocation. Compiler-only feature.

| Function | Signature | Description |
|----------|-----------|-------------|
| `arena` | `(size i64) -> Arena` | Create an arena with the given byte capacity |
| `destroy` | `(arena Arena)` | Destroy an arena and free its memory |
| `reset` | `(arena Arena)` | Reset an arena, reclaiming all allocations without freeing |
| `usage` | `(arena Arena) -> i64` | Return the number of bytes currently used |
| `init` | `(arena Arena, Type) -> ^Type` | Allocate a zero-initialized value of `Type` in the arena |
| `alloc` | `(arena Arena, value T) -> ^T` | Allocate a copy of value in the arena |
| `raw_copy` | `(dest ptr, src ptr, n i64)` | Copy `n` bytes from `src` to `dest` |
| `zero` | `(p ptr, n i64)` | Zero out `n` bytes at `p` |
| `fill` | `(p ptr, value i64, n i64)` | Set `n` bytes at `p` to `value` |

An `Arena` that `arena` did not create (a zero-value one), or one already destroyed, is a runtime panic in `destroy`, `reset`, `usage`, `init`, and `alloc`. `destroy` clears the handle it is given, and a copy of that handle made earlier is rejected the same way.

#### Arena Members

| Member | Type | Meaning |
|---|---|---|
| `size` | `i64` | the initial block size given to `arena` |
| `used` | `i64` | bytes allocated |
| `is_destroyed` | `bool` | `destroy` was called |

Members are read-only. Reading one never panics: a destroyed or zero-value `Arena` reads `0`, `0` and `true`.

```gray
import @mem

unsafe do main() {
    mut a = mem.arena(1024)
    println(a.size)  // 1024
    println(a)       // Arena{size: 1024, used: 0, is_destroyed: false}
    mem.destroy(a)
    println(a)       // Arena{size: 0, used: 0, is_destroyed: true}
}
```

### 9.25 Atomic Module (`@atomic`)

Atomic operations implemented with the C compiler's `__atomic` builtins, so they work on every supported ABI, including Windows x64. Under TinyCC snapshots that lack `stdatomic.h` (such as Ubuntu's 0.9.27), every read-modify-write runs under one process-wide mutex instead. Compiler-only feature.

Every operation is sequentially consistent. `cas` is a strong compare-and-swap with no spurious failures.

#### 64-bit Atomics

All pointer arguments must be `^i64` (pointer to i64) and must point to a valid, 8-byte-aligned `i64`; a misaligned pointer is undefined behavior. A `nil` pointer is not diagnosed; the program crashes with a segmentation fault.

| Function | Signature | Description |
|----------|-----------|-------------|
| `load` | `(ptr ^i64) -> i64` | Atomically load a value |
| `store` | `(ptr ^i64, val i64)` | Atomically store a value |
| `add` | `(ptr ^i64, val i64) -> i64` | Atomic add; returns previous value |
| `sub` | `(ptr ^i64, val i64) -> i64` | Atomic subtract; returns previous value |
| `exchange` | `(ptr ^i64, val i64) -> i64` | Atomic swap; returns previous value |
| `cas` | `(ptr ^i64, expected i64, desired i64) -> bool` | Compare-and-swap; returns true if the swap happened, never the previous value |

`add` and `sub` wrap in two's complement on overflow and never panic: `add(ptr, 1)` on `i64.MAX` stores `i64.MIN` and returns `i64.MAX`.
| `and` | `(ptr ^i64, val i64) -> i64` | Atomic bitwise AND; returns previous value |
| `or` | `(ptr ^i64, val i64) -> i64` | Atomic bitwise OR; returns previous value |
| `xor` | `(ptr ^i64, val i64) -> i64` | Atomic bitwise XOR; returns previous value |

#### Spinlock

| Function | Signature | Description |
|----------|-----------|-------------|
| `spinlock` | `() -> SpinLock` | Create a new spinlock |
| `spin_lock` | `(lk SpinLock)` | Acquire a spinlock (spins until acquired) |
| `spin_trylock` | `(lk SpinLock) -> bool` | Try to acquire; returns true if acquired |
| `spin_unlock` | `(lk SpinLock)` | Release a spinlock |
| `spinlock_destroy` | `(lk SpinLock)` | Destroy a spinlock and free its resources |

A `SpinLock` is a handle to a heap-allocated lock. Copying it copies the handle, so the copy refers to the same lock. After `spinlock_destroy` on one handle, every other copy is dangling and using it is undefined behavior. The destroyed handle itself becomes inert: `spin_lock` and `spin_unlock` do nothing and `spin_trylock` returns `false`. A zero-value `SpinLock` (declared without `atomic.spinlock()`) behaves the same way.

The lock is not recursive: `spin_lock` on a lock the caller already holds spins forever. `spin_unlock` on a lock nobody holds simply marks it free. `spinlock_destroy` on a lock another thread holds frees it anyway, so destroy a lock only after every thread has finished with it.

A `SpinLock` has no members. It prints as `SpinLock{0x...}`, or `SpinLock{nil}` when it was never created or is the handle that was passed to `spinlock_destroy`.

```gray
import @atomic

do main() {
    mut lock = atomic.spinlock()
    println(lock)  // SpinLock{0x...}
    atomic.spinlock_destroy(lock)
    println(lock)  // SpinLock{nil}
}
```

#### Memory Barrier

| Function | Signature | Description |
|----------|-----------|-------------|
| `fence` | `()` | Full memory barrier (sequential consistency) |

The 32-bit and 8-bit atomic primitives in the runtime are internal, used by the runtime's own array and map code. The module exposes no 32-bit or 8-bit functions.

### 9.26 Fmt Module (`@fmt`)

Formatted output and string formatting functions.

#### Formatted Output

| Function | Signature | Description |
|----------|-----------|-------------|
| `printf` | `(format string, args [T])` | Print formatted string to stdout |
| `printfln` | `(format string, args [T])` | Print formatted string to stdout with trailing newline |
| `eprintf` | `(format string, args [T])` | Print formatted string to stderr |
| `eprintfln` | `(format string, args [T])` | Print formatted string to stderr with trailing newline |
| `sprintf` | `(format string, args [T]) -> string` | Return formatted string |

One array element per format directive; each is independently `i64`, `u64`, `f64`, `string`, `bool`, `char`, or a bigint (`i128`/`u128`/`i256`/`u256`, integer directives only). Composite types are rejected.

When `args` is an array literal, each element is checked against its own directive, so the elements may differ in type (`{name, 30}`); this is the only place a mixed-type array literal is allowed, and its elements are never unified to a common type. The literal must have exactly as many elements as the format string has directives. When `args` is an array variable of type `[T]`, every directive must accept `T`; one element is read per directive, and the program panics if the array has fewer elements than directives. `args` is required even when the format string has no directives; plain text goes through `print` or `println`.

> 💡 **Tip:** `eprintln` and `eprint` are builtins, not fmt module functions. Use them without an import.

#### Format Specifiers

Format strings use C-style `%` specifiers:

| Specifier | Type | Description |
|-----------|------|-------------|
| `%d`, `%i` | signed integer or `char` | Signed decimal integer |
| `%u` | unsigned integer | Unsigned decimal integer |
| `%f` | `f32` / `f64` | Decimal floating-point |
| `%e`, `%E` | `f32` / `f64` | Scientific notation (lowercase / uppercase) |
| `%g`, `%G` | `f32` / `f64` | Shorter of `%f` or `%e` (lowercase / uppercase) |
| `%s` | `string` | String |
| `%c` | `char` or signed integer up to `i64` | Single character, printed as its UTF-8 encoding |
| `%b` | `bool` | `true` / `false` |
| `%x`, `%X` | any integer | Hexadecimal (lowercase / uppercase) |
| `%o` | any integer | Octal |
| `%%` | — | Literal `%` |

Width, precision, and flags (`-`, `+`, space, `0`, `#`) follow C printf conventions, except that `%s` width and precision count codepoints (see below), limited to the ones each conversion gives a meaning to:

| Conversion | Flags | Precision |
|------------|-------|-----------|
| `%d`, `%i` | `-` `+` space `0` | yes |
| `%u` | `-` `0` | yes |
| `%x`, `%X`, `%o` | `-` `0` `#` | yes |
| `%f`, `%e`, `%E`, `%g`, `%G` | `-` `+` space `0` `#` | yes |
| `%s` | `-` | yes (maximum codepoints) |
| `%c`, `%b` | `-` | no |

Any other flag or a precision where the table has none is a compile error. C length modifiers (`h`, `hh`, `l`, `ll`, `L`) are not accepted: each value is formatted at the width of its type, so `%d`, `%i`, `%u`, `%x`, `%X`, and `%o` are automatically widened to their 64-bit form for Grayscale's `i64`/`u64` types. A width or precision above 2147483647 is a compile error; C's printf cannot represent it. Escapes in the format string are decoded before directives are read, so `"\x25d"` is a `%d` directive, and a `\0` writes a NUL byte rather than ending the format string. `%s` of a string writes all of its bytes, including any after an embedded NUL. A `%s` width pads to that many codepoints and a precision keeps at most that many codepoints, never splitting a character: `fmt("%.2s", "日本語")` is `"日本"`. `fmt` never uses display columns; a wide character counts as one. `%c` prints a `char` (or an integer codepoint) as UTF-8, so `'é'` prints as `é`, and its width counts characters (`%3c` pads `'é'` to three characters, like `'a'`); an integer that is not a Unicode scalar value (negative, a surrogate U+D800–U+DFFF, or above U+10FFFF) prints U+FFFD. The same directives also accept `i128`, `u128`, `i256`, and `u256`, which are rendered from their raw bit pattern (like C printf: `%x`/`%o` on a negative value show its two's-complement form); for a bigint element only width and `-` apply — the `0`, `#`, `+`, and space flags and precision are ignored. `%f`, `%c`, and `%b` reject bigints. Composite types (structs, arrays, maps) are not supported — use `println` for those.

```gray
import @fmt

mut score i64 = 42
mut x i64 = 7
fmt.printf("%-10s %5d\n", {"score", score})  // "score         42"
fmt.printf("%08.2f\n", {3.14159})            // "00003.14"
mut s string = fmt.sprintf("x = %d", {x})   // "x = 7"
mut parts [i64] = {2026, 9, 28}
fmt.printfln("%d-%02d-%02d", parts)           // "2026-09-28"
```

#### Padding

| Function | Signature | Description |
|----------|-----------|-------------|
| `pad_left` | `(s string, width i64, ch char) -> string` | Pad string on the left to `width` codepoints with `ch` |
| `pad_right` | `(s string, width i64, ch char) -> string` | Pad string on the right to `width` codepoints with `ch` |
| `center` | `(s string, width i64, ch char) -> string` | Center string within `width` codepoints, padding both sides with `ch` |

#### Number Formatting

| Function | Signature | Description |
|----------|-----------|-------------|
| `i64_to_binary` | `(n i64) -> string` | Format integer as binary; a negative `n` is formatted as its 64-bit two's-complement bits |
| `f64_to_fixed` | `(f f64, decimals i64) -> string` | Format f64 with fixed decimal places |
| `format_number` | `(n i64) -> string` | Decimal string with ASCII comma thousands separators (`1234567` → `"1,234,567"`, `-1000` → `"-1,000"`) |
| `format_bytes` | `(n i64) -> string` | Human-readable byte count in binary units B/KiB/MiB/GiB/TiB/PiB; whole bytes below 1024 (`"1023 B"`), one decimal above (`"1.5 KiB"`) |

Formatted output functions take one array element per format directive; each is independently `i64`, `u64`, `f64`, `string`, `bool`, `char`, or a bigint (`i128`/`u128`/`i256`/`u256`, integer directives only). Composite types (structs, arrays, maps) are not supported. Use `println` for printing composite types.

### 9.27 Strconv Module (`@strconv`)

String-to-type and type-to-string conversion functions with proper error handling.

#### Fallible Conversions (string → type)

| Function | Signature | Description |
|----------|-----------|-------------|
| `to_i64` | `(s string, base i64 = 10) -> (i64, Error)` | Parse string as signed integer in given base |
| `to_u64` | `(s string, base i64 = 10) -> (u64, Error)` | Parse string as unsigned integer in given base |
| `to_f64` | `(s string) -> (f64, Error)` | Parse string as floating-point number |
| `to_bool` | `(s string) -> (bool, Error)` | Parse string as boolean |

**Behavior:**
- These are fallible functions. Destructure the result (`mut n, err = strconv.to_i64("42")`).
- `mut n, err = strconv.to_i64(s)` — inspect `err` (non-nil on invalid input).
- `mut n, _ = strconv.to_i64(s)` — discard the error; on invalid input `n` is the zero value (`0`), no panic.

**`to_i64` / `to_u64` rules:**
- The `base` parameter must be an integer between **2 and 36** (inclusive). Invalid bases produce a compile-time error when passed as a literal, or a runtime panic when passed as a variable.
- Leading/trailing whitespace is **not** tolerated; the entire string must be a valid representation.
- `to_u64` rejects strings containing a `-` sign (returns a non-nil error).
- For bases > 10, letters `A`–`Z` (case-insensitive) represent digits 10–35.

**`to_f64` rules:**
- Accepts standard decimal notation (e.g. `"3.14"`, `"-0.5"`, `"100"`).
- Accepts `"inf"`, `"infinity"`, and `"nan"` (case-insensitive), returning `±Inf` / `NaN` respectively. This matches the underlying `strtod` semantics used by the implementation.
- Does **not** accept hex floats.
- A value too small to represent parses as the nearest subnormal or as zero, as it does in `cast`. A value too large to represent produces a non-nil error.

**`to_bool` rules:**
- Accepts `"true"` and `"false"` (case-insensitive: `"TRUE"`, `"True"`, `"FALSE"`, etc. are valid).
- All other strings produce a non-nil error. There is no implicit truthiness; `"1"`, `"0"`, `"yes"`, `"no"` are **not** valid.

#### Type-to-String Conversions (type → string)

| Function | Signature | Description |
|----------|-----------|-------------|
| `from_i64` | `(n i64) -> string` | Convert integer to decimal string |
| `from_u64` | `(n u64) -> string` | Convert unsigned integer to decimal string |
| `from_f64` | `(f f64) -> string` | Convert f64 to string (shortest representation) |
| `from_bool` | `(b bool) -> string` | Convert boolean to `"true"` or `"false"` |
| `format_i64` | `(n i64, base i64) -> string` | Convert signed integer to a string in any base 2–36 |
| `format_u64` | `(n u64, base i64) -> string` | Convert unsigned integer to a string in any base 2–36 |

These functions never fail, except `format_i64` / `format_u64` panic when `base` is
outside 2–36 (a compile-time error when the base is a literal).

**`format_i64` / `format_u64` rules:**
- `base` must be an integer between **2 and 36** (inclusive).
- Digits above 9 are lowercase letters `a`–`z`.
- `format_i64` prefixes negative values with `-`; `format_u64` treats its argument as unsigned.
- The inverse of `to_i64` / `to_u64`: `to_i64(format_i64(n, b), b) == n`.
- `fmt.i64_to_binary` formats the raw two's-complement bit pattern, whereas `format_i64` produces a signed representation.

#### Quoting (string ↔ quoted literal)

| Function | Signature | Description |
|----------|-----------|-------------|
| `quote` | `(s string) -> string` | Wrap `s` in double quotes, escaping special characters |
| `unquote` | `(s string) -> (string, Error)` | Remove surrounding double quotes from `s` and interpret escapes |

**`quote` rules:**
- Wraps the result in `"` and escapes `\`, `"`, newline, carriage return, and tab; other bytes below
  `0x20` and `0x7f` are emitted as `\xNN`. All other bytes are copied unchanged.

**`unquote` rules:**
- Fallible: returns `(string, Error)` and must be destructured (`mut v, err = ...` or `mut v, _ = ...`); single-variable assignment is a compile error.
- Requires `s` to begin and end with `"`.
- Interprets `\n \t \r \\ \" \' \0 \a \b \f \v \$` and `\xNN` (two hex digits).
- An unescaped `"`, a trailing `\`, or an unknown escape produces an error.
- The inverse of `quote`: `unquote(quote(s))` returns `s`.

#### Query Functions

| Function | Signature | Description |
|----------|-----------|-------------|
| `is_numeric` | `(s string) -> bool` | Returns true if string is a valid numeric representation (integer or decimal) |
| `is_integer` | `(s string) -> bool` | Returns true if string is a valid integer (digits only, optional leading sign) |

**`is_numeric` rules:**
- Accepts optional leading `+` or `-`, followed by digits with at most one `.` decimal point.
- Empty strings return `false`.
- Does not accept scientific notation, hex prefixes, or whitespace.

**`is_integer` rules:**
- Accepts optional leading `+` or `-`, followed by one or more digits (`0`–`9`).
- Empty strings return `false`.
- Does not validate whether the value fits in an `i64` or `u64`.

#### Constants

| Constant | Value | Description |
|----------|-------|-------------|
| `BASE_2` | `2` | Binary |
| `BASE_8` | `8` | Octal |
| `BASE_10` | `10` | Decimal (default) |
| `BASE_16` | `16` | Hexadecimal |
| `BASE_36` | `36` | Base-36 (digits + full alphabet) |

Constants can be used qualified (`strconv.BASE_16`) or bare after `import and use @strconv`. Any integer value between 2 and 36 is also accepted directly as the base argument.

### 9.28 Runtime Module (`@runtime`)

Read-only introspection into the compiler-managed arenas (default + heap), execution state, and build info. Answers "what is the Grayscale runtime doing right now?" — it does not offer any control or mutation; manual memory management stays in `@mem`.

| Function | Signature | Description |
|----------|-----------|-------------|
| `arena_usage` | `() -> i64` | Bytes currently used in the default (scope) arena |
| `heap_usage` | `() -> i64` | Bytes currently used in the heap arena (backs `new()`) |
| `total_usage` | `() -> i64` | Combined default + heap arena bytes currently used |
| `peak_usage` | `() -> i64` | High-water mark of combined default + heap arena bytes committed at any point during execution |
| `alloc_count` | `() -> i64` | Total number of arena allocations across the default and heap arenas since program start |
| `arena_blocks` | `() -> i64` | Number of blocks chained in the default arena |
| `heap_blocks` | `() -> i64` | Number of blocks chained in the heap arena |
| `arena_limit` | `() -> i64` | Current arena growth limit in bytes (from `--arena-limit`, or the 1 GB default) |
| `version` | `() -> string` | Grayscale version that compiled this binary |
| `call_depth` | `() -> i64` | Current call stack depth |
| `call_limit` | `() -> i64` | Maximum allowed call stack depth (10,000) |
| `function_name` | `() -> string` | Name of the currently executing function (`Type.func` for a struct function), resolved at compile time |
| `caller_name` | `() -> string` | Name of the function that called the currently executing function; empty string from `main` |
| `uptime` | `() -> f64` | Seconds elapsed since the program started |

### 9.29 Chars Module (`@chars`)

Scalar operations on a single `char`: the classification predicates (`is_alpha`,
`is_digit`, `is_upper`, `is_lower`, …), ASCII case folding, and an escape renderer.
Every predicate is ASCII-only; a non-ASCII codepoint always returns `false`.

#### Case

| Function | Signature | Description |
|----------|-----------|-------------|
| `to_upper` | `(c char) -> char` | ASCII uppercase |
| `to_lower` | `(c char) -> char` | ASCII lowercase |

Only the 26 ASCII letters in the relevant case are folded. Digits, symbols, whitespace, and
non-ASCII codepoints (`char` is a full Unicode codepoint) are returned unchanged.

#### Classification

| Function | Signature | Description |
|----------|-----------|-------------|
| `is_alpha` | `(c char) -> bool` | ASCII letter (a-z, A-Z) |
| `is_digit` | `(c char) -> bool` | Decimal digit (0-9) |
| `is_alnum` | `(c char) -> bool` | ASCII letter or decimal digit |
| `is_whitespace` | `(c char) -> bool` | Space, tab, newline, carriage return, vertical tab, or form feed |
| `is_upper` | `(c char) -> bool` | Uppercase ASCII letter (A-Z) |
| `is_lower` | `(c char) -> bool` | Lowercase ASCII letter (a-z) |
| `is_ascii` | `(c char) -> bool` | 7-bit ASCII codepoint (0–127) |
| `is_control` | `(c char) -> bool` | ASCII control char: C0 range (0–31) or DEL (127) |
| `is_printable` | `(c char) -> bool` | Printable ASCII, space (32) through `~` (126) |
| `is_punct` | `(c char) -> bool` | Printable ASCII that is not a letter, digit, or space |
| `is_hex_digit` | `(c char) -> bool` | `0`–`9`, `a`–`f`, or `A`–`F` |
| `is_word_char` | `(c char) -> bool` | Identifier char: `[A-Za-z0-9_]` |
| `is_vowel` | `(c char) -> bool` | `a e i o u` in either case; `y` is not a vowel |
| `is_consonant` | `(c char) -> bool` | ASCII letter that is not a vowel |

Every predicate is ASCII-only: a non-ASCII codepoint always returns `false`.

#### Transform

| Function | Signature | Description |
|----------|-----------|-------------|
| `escape` | `(c char) -> string` | Printable rendering for debugging or codegen |
| `mirror` | `(c char) -> char` | Swaps `(` `)`, `[` `]`, `{` `}`, `<` `>` with their partner; every other codepoint is unchanged |

`escape` renders backslash and the common control characters (`\n`, `\t`, `\r`, `\0`) as
two-character escapes, other control characters and DEL as `\xNN`, non-ASCII codepoints as
`\u{...}`, and printable ASCII unchanged.

#### Width

| Function | Signature | Description |
|----------|-----------|-------------|
| `width` | `(c char) -> i64` | Terminal display width of c |
| `string_width` | `(s string) -> i64` | Total terminal display width of s |

`width` follows `wcwidth` semantics: `-1` for a C0/C1 control character, `0` for a
zero-width codepoint (combining marks, joiners, variation selectors), `2` for a wide
codepoint (CJK ideographs, Hangul syllables, fullwidth forms, default-presentation
emoji), `1` for everything else — including East Asian "ambiguous width" codepoints,
which this module always treats as `1`.

`string_width` sums `width` over the string's codepoints, treating a `-1` result as
`0`. It does not expand tabs — a literal `\t` contributes `0`, not a tab stop's worth
of columns. Width is computed per codepoint: a ZWJ emoji sequence (family emoji, flag
sequences) is summed from its parts rather than treated as the one terminal cell it
occupies, so `string_width` over-counts those; grapheme-cluster segmentation is out
of scope for this module.

```gray
import @chars

println(chars.width('A'))          // 1
println(chars.width('中'))         // 2 (CJK ideograph)
println(chars.string_width("café")) // 4
println(chars.string_width("中文")) // 4 (two wide chars)
```

**Behavior:**
- No function in this module fails.

### 9.30 Path Module (`@path`)

Separator-aware path manipulation on strings. Every function treats both `/` and `\` as
separators on every platform, and recognizes Windows drive letters (`C:`) and UNC prefixes
(`\\server\share`). Results use the platform's separator (`\` on Windows, `/` elsewhere),
except `to_forward_slashes`. Only `absolute_path` consults the environment (the working directory).

| Function | Signature | Description |
|----------|-----------|-------------|
| `join_parts` | `(parts [string]) -> string` | Join the non-empty parts and normalize; `""` when all parts are empty |
| `normalize_path` | `(p string) -> string` | Collapse separators, drop `.`, resolve `..` lexically; empty result becomes `.` |
| `split_dir_file` | `(p string) -> (string, string)` | Split after the final separator into directory (with trailing separator) and file name |
| `file_extension` | `(p string) -> string` | Suffix of the final element from its last dot, including the dot; `""` if none |
| `is_absolute` | `(p string) -> bool` | Leading separator, UNC prefix, or drive letter followed by a separator |
| `relative_path` | `(base string, target string) -> (string, Error)` | Lexical path from `base` to `target` |
| `absolute_path` | `(p string) -> (string, Error)` | Normalized absolute path, resolving against the working directory |
| `to_forward_slashes` | `(p string) -> string` | Replace every `\` with `/` |

`relative_path` and `absolute_path` are fallible: always use destructuring. `relative_path`
fails when only one path is absolute, when the roots (drive or UNC) differ, or when `base`
holds unresolvable `..` elements. `absolute_path` fails when the working directory cannot be
read or when `p` is drive-relative (`C:file`).

```gray
import @path

println(path.join_parts({"src", "stdlib", "../runtime", "io.c"}))   // src/runtime/io.c
mut dir, file = path.split_dir_file("src/main.gray")                // "src/", "main.gray"
mut rel, err = path.relative_path("/a/b", "/a/c/d")                 // "../c/d"
```

---

## 10. Error Handling

### 10.1 Error Type

The `Error` type represents an error condition. An `Error` has two fields:

| Field | Type | Meaning |
|---|---|---|
| `code` | `ErrorCode` | classification of the error (see 10.5) |
| `msg` | `string` | human-facing message (`.message` is an accepted alias) |

Both fields can be assigned. Assigning a field of a `nil` `Error` creates one, with `.Unknown` and `""` for the field not assigned. Copies of an `Error` refer to the same error, so a change shows through each of them.

Errors are created with `error(code ErrorCode, message string = "")`:

```gray
error(.NotFound, "no such file")        // code and message
error(.NotFound)                        // message defaults to ""
error(.Unknown, "something went wrong") // no more specific code applies
```

`.Unknown` (ErrorCode slot 0) is not a "no error" sentinel — "no error" is `nil`, one level up in the `(T, Error)` tuple. Reading `err.code` at all means you are holding a real error.

An `Error` is usable as a local, a parameter, a return value, and a struct field. It cannot be an array element or a map key/value; to keep a collection of errors, wrap the `Error` in a struct, or store `err.code` / `err.msg`.

```gray
do main() {
    mut err = error(.NotFound, "no such file")
    println(err.code)  // NotFound
    println(err.msg)   // no such file
    println(err)       // Error{code: NotFound, msg: "no such file"}
}
```

### 10.2 Error Returns

Functions that may fail return a `(T, Error)` tuple; these are fallible functions. Destructuring is required; single-var assignment from a fallible function is a compile error. See [Section 4.5](#45-return-value-handling) for the full rules.

```gray
do read_file(path string) -> (string, Error) {
    if !file_exists(path) {
        return "", error(.NotFound, "file not found")
    }
    return contents, nil
}
```

Every standard library function that returns an `Error` sets both a specific `ErrorCode` and a fixed message. Only user `error()` calls may omit the message.

### 10.3 Error Checking

Whether an error occurred is checked by comparing to `nil`:

```gray
mut content, err = read_file("data.txt")
if err != nil {
    println("Error: ${err.msg}")
    return
}
```

Which error occurred is checked on `err.code`, either with `==` / `!=` or with `when`:

```gray
if err.code == .NotFound {
    content = ""
}

when err.code {
    is .NotFound       { use_defaults() }
    is .PermissionDenied { escalate() }
    default            { log(err.msg) }
}
```

`err.code` is an `ErrorCode`, an open enum (10.5). A `when` on it always requires a `default` branch and can never be `#strict`.

### 10.5 ErrorCode

`ErrorCode` is a single, program-wide enum whose variant set is **open**: it is assembled at compile time from a compiler-owned builtin list plus every user enum marked `#error_code`. The compiler owns the numbering, so `cast(someErrorCode, i64)` is that variant's global slot, not a 0-based position within one enum.

#### Builtin error codes

Pass a code as the first argument to `error()`. For example, use `error(.NotFound, "no such file")` when a file is missing. The message is optional. Use `nil` for success.

| Code | When to use it |
|---|---|
| `.Unknown` | No more specific code applies. This is slot 0. |
| `.NotFound` | The requested resource does not exist. |
| `.AlreadyExists` | A resource with the requested name already exists. |
| `.PermissionDenied` | The caller lacks permission to perform the operation. |
| `.InvalidInput` | An argument or input is invalid for the operation. |
| `.OutOfRange` | A value falls outside the allowed bounds. |
| `.Unsupported` | The operation or feature is unsupported. |
| `.Timeout` | The operation exceeded its time limit. |
| `.Interrupted` | An interruption stopped the operation before it finished. |
| `.Closed` | The resource or connection has closed. |
| `.WouldBlock` | A nonblocking operation would have to wait. |
| `.Unavailable` | A required resource or service is unavailable. |
| `.IoFailure` | An input or output operation failed without a more specific cause. |
| `.ParseFailure` | Input does not follow the expected syntax. |
| `.EncodingFailure` | Data could not be encoded or decoded. |
| `.ConversionFailure` | A value could not be converted to the requested type or format. |
| `.NotAuthenticated` | The caller has not established its identity. |
| `.ConnectionRefused` | The destination refused the connection attempt. |
| `.ConnectionReset` | The peer abruptly reset an established connection. |
| `.AddressInUse` | The requested address is already in use. |
| `.BrokenPipe` | A write failed because the receiving end closed. |
| `.WriteZero` | A write of nonempty data made no progress. |

#### Defining custom error codes

Mark a named enum with `#error_code` to add its variants to `ErrorCode`. Use the same dot syntax to create an error and check its code.

```gray
#error_code
const PaymentErrors enum {
    PAYMENT_DECLINED
    PAYMENT_CANCELED
    PAYMENT_EXPIRED
}

fn main() {
    mut err = error(.PAYMENT_DECLINED, "Payment declined")
    if err.code == .PAYMENT_DECLINED {
        println(err.msg)
    }
}
```

- `error(.PAYMENT_DECLINED, ...)`, `when err.code { is .PAYMENT_DECLINED ... }`, and `PaymentErrors.PAYMENT_DECLINED` all denote the same value.
- The enum must be plain integer-backed. String-backed enums, enums with explicit `= N` variant values, tagged (payload) enums, and `#flags` enums are rejected under `#error_code`.
- Every variant name across the whole `ErrorCode` set must be unique; a name already present (builtin or another `#error_code` enum) is a compile error.
- `PaymentErrors` stays usable as its own enum type. A `#error_code` enum value and an `ErrorCode` value are freely interchangeable in comparisons and assignments — they share one value space.

### 10.6 Runtime Errors

Certain operations produce runtime errors that terminate program execution:

- Division by zero (integer or float)
- Array index out of bounds
- Map key not found
- Invalid type conversion

Runtime errors include location information (file, line, column).

---

## 11. Memory Model

### 11.1 Automatic Scope-Based Arena Management (ASBAM)

Grayscale uses **Automatic Scope-Based Arena Management (ASBAM)**, a memory management model that combines arena allocators with scope-driven lifecycle control and automatic escape detection. There is no garbage collector, no reference counting, and no ownership annotations. The compiler infers everything from scope structure.

ASBAM is built on four principles:

1. **Arena allocation** — memory is allocated from arena regions and freed in bulk, not per-object. There is no per-allocation overhead.
2. **Scope-driven lifecycle** — every scope boundary (function, loop iteration, conditional block) defines a memory region. When the scope ends, its region is reclaimed in a single operation.
3. **Automatic escape detection** — when a value created inside a scope is stored somewhere that outlives that scope, the compiler automatically deep-copies it to the outer scope's arena before the inner arena is reclaimed.
4. **Dual-arena separation** — two arenas serve distinct roles: a default arena for scope-bound temporaries, and a heap arena for persistent allocations via `new()`.

When a block of code ends, whether a function body, a loop iteration, or a conditional block, any memory it created is freed. If a value needs to survive because it escapes the scope, ASBAM handles it automatically.

```gray
do process(name string) {
    mut upper = strings.to_upper(name)    // allocated in this scope
    mut parts = strings.split(upper, ",") // allocated in this scope
    println(parts[0])
}
// function ends -> upper and parts are freed
```

No imports, no annotations, no cleanup calls.

When a value is stored somewhere that outlives the current scope, Grayscale copies it to the outer scope:

```gray
mut results [string] = {}

for_each line in lines {
    mut upper = strings.to_upper(line)
    arrays.append(results, upper)         // upper escapes into results
}
// results lives until its scope ends
// each iteration's other temporaries are freed
```

### 11.2 Reference Semantics

Composite types (arrays, maps) have value semantics for plain assignment and for function parameters (unless the parameter is declared mutable) — assigning one to a variable, into an existing struct field, or into a container element (`grid[0] = row`, `m["k"] = arr`, `arrays.append(outer, row)`), or reading one out of a container (`mut e [i64] = grid[0]`), copies it:

```gray
mut a [i64] = {1, 2, 3}
mut b [i64] = a
b[0] = 99
println(a[0])   // 1 - b is an independent copy, not an alias
```

A literal that embeds an existing value copies it too — a struct, array or map literal that names an existing variable, element or field as one of its fields/elements/values gets its own independent copy:

```gray
const Box struct {
    items [i64]
}

mut arr [i64] = {1, 2, 3}
mut box Box = Box{items: arr}   // struct literal embeds a copy of arr
box.items[0] = 99
println(arr[0])                  // 1 - box.items is independent of arr
```

The same holds for an array or map literal that embeds an existing array/map as one of its elements/values (`{arr}`, `{"key": existing_map}`).

### 11.3 Deep Copy

The `copy()` function creates a deep copy of any value, including nested structures:

```gray
mut original = Person{name: "Alice", age: 30}
mut duplicate = copy(original)
duplicate.age = 31  // original.age is still 30
```

**Handle types are rejected.** `copy()` cannot be applied to a `Builder`, `Channel`, `Mutex`, `SpinLock`, `Thread`, `Database`, `Router`, `Socket`, `Listener`, or `Arena`, or to a value that holds one in a struct field, array element, or map value: a handle shares its state with every copy (a compile-time error).

**Pointer fields alias, not copy.** A pointer-typed field is deliberately left pointing at its original referent — `copy()` does not follow it and duplicate the pointee. If a struct holds a pointer into itself (a self-referential field), the copy's field still points at the *original* value, not the copy's own:

```gray
const Node struct {
    val i64
    self_ptr ^i64
}

mut n Node = Node{val: 1}
n.self_ptr = addr(n.val)
mut n2 = copy(n)
n2.val = 999
println(n2.self_ptr^)  // 1, not 999 - still aliases n.val
```

This matches pointer-copy semantics in other systems languages. The pointer checker (11.7) still guarantees safety around it: a copy that carries a pointer aliasing its source is tied to the source's lifetime, so it cannot escape to an outer scope while the source is reclaimed.

### 11.4 Zero Values

The `new()` function allocates a zero-initialized value of any type on the heap arena and returns a pointer to it:

| Type | Zero Value |
|------|------------|
| integer types | `0` |
| `f32` / `f64` | `0.0` |
| `string` | `""` |
| `bool` | `false` |
| `char` | `'\0'` |
| `[T]` | Empty array (valid for append) |
| `map[K:V]` | Empty map (`{:}`) |
| enum | First variant |
| struct | All fields zero-initialized |

### 11.5 Scoped Blocks

Three block types create memory scopes:

- **Function bodies:** temporaries freed on return, return values survive by copying to the caller's scope
- **Loop iterations** (`for`, `for_each`, `as_long_as`): each iteration's temporaries freed, values that escape into outer-scope containers survive
- **Conditional blocks** (`if`, `or`, `otherwise`): temporaries freed on block exit, values assigned to outer-scope variables survive

Nested scopes work correctly; a loop inside an if inside a function creates three scope levels, each cleaning up independently.

### 11.6 Manual Control

The `@mem` module provides explicit arena control for users who need it:

```gray
import @mem

unsafe {
    mut scratch = mem.arena(4096)
    mut node = mem.init(scratch, Node)
    // ... use node ...
    mem.reset(scratch)
    mem.destroy(scratch)
}
```

### 11.7 Memory Safety

Grayscale is **memory safe by default**. ASBAM prevents common memory errors automatically, and the pointer checker — a compile-time pass that traces the lifetime of every pointer value — catches the rest. Memory safety is not unconditionally guaranteed — opting into the `@mem` module, raw pointers, unsynchronized threading, or C interop (`extern import`) introduces hazards that the programmer is responsible for. But for programs that stay within Grayscale's defaults, memory safety holds without annotations or manual management: the pointer checker proves no pointer is ever readable after the memory it points to has been reclaimed.

**Compile-time checked:**

| Hazard | Grayscale Behavior |
|--------|-------------|
| Returning a pointer to a local variable | `return addr(local)` is rejected, however the address is laundered — through an intermediate variable, a struct field, an array/map literal, a function call that forwards it, or a returned `new()` object's pointer field |
| Storing a pointer where the destination outlives its referent | Assigning `addr()` of a shorter-lived value into a longer-lived variable, struct field, or array element is rejected; so is storing it in a file-scope variable, passing it to `arrays.append`/`prepend`/`insert_at`/`fill`, and writing it through a pointer or `&mut` parameter (which hands the caller a dangling pointer once the callee returns). The check follows the address through a helper that stores its parameter, and through a call made via a function value or a struct field of function type |
| Writing through a pointer to a const-declared variable | `addr()` on a const-declared variable produces a read-only pointer; assignment through it is rejected |
| Dangling pointer into a relocated container | `addr()`, `raw()`, or `ref()` on a dynamic `[T]` array element or a map value is rejected; the backing store relocates when the array grows or the map rehashes. Fixed-size `[T,N]` array elements are allowed — their storage never moves |
| Pointer-type reinterpretation | `cast()` between two pointer types is rejected; `cast()` converts values, not pointer identity |
| Double-`destroy`/`reset` of a `@mem` arena | A second `mem.destroy()` or `mem.reset()` on an arena already destroyed is rejected. Flow-sensitive within the function: a destroy on only one branch of an `if`/`when`, or on an earlier loop iteration, is still seen. Also traced across a function call: a helper that destroys or resets its own arena parameter (directly, or by forwarding it to another helper that does) is treated as destroying/resetting the caller's arena at the call site |
| Use of a `@mem` pointer after `mem.destroy()` or `mem.reset()` | Dereferencing a pointer into an arena that has been destroyed, or reset past the point the pointer was taken, is rejected — including when the destroy/reset happened on only one branch, on a prior iteration of an enclosing loop, or inside a helper the arena was passed to. The pointer stays tracked when it is copied into another variable, a struct field, an array or map element, or `arrays.append`/`prepend`/`insert_at`, so dereferencing it from there is rejected too |
| A pointer allocated inside a called function and handed back to the caller | Traced the same way as a destroy/reset: a helper that allocates on its own arena parameter and returns the pointer is followed at the call site, so `do make(a Arena) -> ^i64 { return mem.alloc(a, 1) }` followed by `mem.destroy(a); use(p)` in the caller is a compile error, not a runtime fallback |
| An arena reached through a struct field | An arena stored in a field and destroyed/reset by reading it back through that same field — including across a function call that takes the struct (or a pointer to it) and destroys the field itself — is traced |

**Prevented by ASBAM:**

| Hazard | How |
|--------|-----|
| Memory leaks in long-running programs | Scopes free allocations on exit |
| Use-after-free (default arena) | Out-of-scope values can't be named — if you can't reach it, it's freed |
| Dangling returns (default arena) | Return values are copied to the caller's scope — the data moves, the pointer stays valid |
| Loop memory accumulation | Each iteration is a scope; temporaries cleaned up on iteration end |

**Runtime-checked (safe by default):**

| Hazard | Grayscale Behavior |
|--------|-------------|
| Nil pointer dereference | Runtime panic |
| Array out-of-bounds | Runtime panic |
| Map key not found | Runtime panic |
| Division by zero | Runtime panic |
| Integer overflow | Runtime panic (checked arithmetic); `wrap_add`, `wrap_sub`, `wrap_mult` and `wrap_div` wrap instead and are unsafe |
| Stack overflow (deep recursion) | Runtime panic past 10,000 calls deep, or sooner when the thread's stack runs out |
| Double-`destroy` on a `@mem` arena the checker can't trace to a named arena parameter | Runtime panic |
| Allocating (`mem.init()`/`mem.alloc()`) from a `@mem` arena the checker can't trace as already destroyed | Runtime panic |
| Dereferencing a `@mem` pointer after its arena was `destroy()`ed, when the checker can't trace the destroy at compile time (for example a helper with no arena parameter that destroys a file-scope arena) | Runtime panic whenever the variable holding the pointer was itself directly assigned from `mem.init()`/`mem.alloc()` — the same arena expression used at that call is re-checked at every dereference of that variable, when the arena is a variable, a struct field, or a chained pointer deref. Not caught this way if the pointer is copied into another variable, struct field, or container before being dereferenced there instead — see "Not checked" below |

**Not checked (programmer responsibility):**

| Hazard | When It Can Happen |
|--------|-------------------|
| Dereferencing a `@mem` pointer whose arena was reached through an array/map element or a function call result | The compile-time trace follows a variable, a global, a struct field, and a pointer-dereference chain of those; an arena named by indexing a container (`arenas[0]`) or produced by a function call is not traced, and the runtime dereference check does not cover it either. `mem.destroy()`, `mem.reset()`, `mem.init()` and `mem.alloc()` on a destroyed arena still panic, but a pointer dereferenced after `mem.destroy(arenas[0])` reads freed memory without a diagnostic |
| A `@mem` pointer copied before it is dereferenced, when the destroy is hidden from the compile-time trace | The compile-time trace follows a copy into another variable, a struct field or a container, but the runtime dereference check follows only the variable a `mem.init()`/`mem.alloc()` result was directly assigned to. When the destroy happens where the trace cannot see it (for example a helper with no arena parameter that destroys a file-scope arena), a dereference through the copy is not caught |
| Use of a `@mem` pointer after `mem.reset()` (as opposed to `mem.destroy()`) on a path the compile-time checker can't trace | The runtime dereference check only inspects an arena's `destroyed` flag, which `mem.reset()` does not set. A pointer taken before a reset the checker couldn't trace, then dereferenced after it, is not caught at compile time or at runtime — the memory may already have been handed out again by a later allocation |
| Data races | Multiple threads accessing shared data without `sync.lock()` |
| Aliased pointer mutation | Two or more pointers to the same variable created via `addr()` or `raw()`. Changes through one are visible through all others. Safe in single-threaded code; requires `sync.lock()` in threaded code. |
| Nil dereference via `raw()` | `raw()` pointers skip nil checks on dereference. If a `raw()` pointer is nil, behavior is undefined. |
| Const mutation via `raw()` | `raw()` bypasses const-source write protection. The programmer is responsible for correctness. |
| Pointer retained by a C function | Passing `addr()` of a Grayscale value to a C function (`extern import`) that stores the pointer. The value is freed when its scope ends; the pointer the C side still holds dangles. The pointer checker does not cross the `extern.` call. |
| Memory freed across the C boundary | A C function frees memory Grayscale still references, or a Grayscale-owned allocation is passed to C `free()`. Neither side tracks the other's lifetimes. |
| Out-of-bounds write by a C function | A C function writes past the end of a buffer passed from Grayscale. Bounds checking does not cross the `extern.` call. |
| Pointer arithmetic | Not supported in the language (disallowed by design) |

For programs that stay in the safe subset — no `@mem`, no `raw()`, no threading, no wrapping arithmetic, no C interop — the pointer checker makes use-after-free a compile error, not a runtime hazard. `@mem`, `raw()`, threading, wrapping arithmetic, and `extern import` are Grayscale's explicit unsafe opt-ins; reaching for one of them is what puts memory safety back in the programmer's hands.

**The `unsafe` marker.** The five opt-ins are lexically marked. `raw()`, `wrap_add()`, `wrap_sub()`, `wrap_mult()`, `wrap_div()`, every function of the `@mem` and `@threads` modules, and every `extern.` call is a compile error unless it sits inside an `unsafe { ... }` block or an unsafe function:

```gray
import @mem

do read_fresh() -> i64 {
    unsafe {
        mut arena = mem.arena(4096)
        mut slot = mem.init(arena, i64)
        slot^ = 42
        mut result i64 = slot^
        mem.destroy(arena)
        return result
    }
}

private unsafe do bump(counter ^i64) {
    mut shared = raw(counter^)
    shared^ += 1
}
```

- An `unsafe { ... }` block is an ordinary scope: names declared inside it end with it, and `return`, `break`, and `continue` behave as in any other block.
- `unsafe do` marks the whole function body. With `private`, the order is `private unsafe do`.
- The marker sits where the unsafe surface is touched. A function that uses an unsafe primitive inside its own `unsafe` block or `unsafe do` body does not force its callers to open one.
- `import @mem`, `import @threads`, and `extern import` stay legal at file scope; the error is raised at the call.
- An `unsafe` block nested inside another `unsafe` block or unsafe function is legal and redundant.

### 11.8 Under the Hood

ASBAM is implemented using arena allocators. An arena is a block of memory that grows as needed and is freed all at once. There is no per-object deallocation — when a scope ends, its entire arena is discarded in a single O(1) operation.

#### Dual-Arena Architecture

Every Grayscale program starts with two arenas, and each thread gets its own independent pair:

- **The default arena** — used by all runtime allocations: strings, arrays, maps, and temporaries. This is the arena that scopes swap in and out. When a scope ends, this arena is either watermark-reset (void functions) or destroyed entirely (non-void functions and blocks).
- **The heap arena** — used exclusively by `new()`. It lives for the entire program and is never swapped or reset. This is why pointers returned by `new()` are always valid until the program exits.

The per-thread isolation means multithreaded programs never contend over memory allocation.

#### How Scopes Work

When a non-void function is called, a fresh arena is created and set as the active arena. All allocations inside that function go to this new arena. When the function returns, the return value is copied to the caller's arena, and the function's arena is destroyed.

Void functions use a cheaper strategy: they save a watermark on the current arena and reset to that point on exit, reclaiming memory without creating or destroying anything.

Functions that accept mutable reference parameters (`&`) skip scoping entirely and run directly in the caller's arena. This is necessary because writes to passed arrays or maps must survive the function call.

#### Block and Loop Scopes

Loop iterations (`for`, `for_each`) and conditional blocks (`if`, `otherwise`) outside any loop or other `if` each get their own arena. A conditional block inside a loop or another `if` uses the enclosing scope's arena. For loops, a new arena is created and destroyed on **every iteration**, which is why temporaries inside a loop never accumulate regardless of how many iterations run.

When a value created inside a scoped block needs to survive — for example, appending to an outer array inside a loop — Grayscale automatically copies it to the outer scope's arena before the inner arena is destroyed.

#### Early Exits

When `return`, `break`, or `continue` exits through nested scopes, the runtime unwinds all live arenas in reverse order. A `break` inside an `if` inside a loop will clean up the if-block arena and the loop iteration arena before jumping out. A labeled `break` or `continue` also cleans up the arenas of every loop it leaves. This ensures no memory is leaked regardless of control flow.

#### Growth

Arenas start at a fixed size but are not limited by it. If an allocation exceeds the remaining space, the arena chains a new, larger block automatically. An arena never fails due to its initial size being too small.

By default, the runtime's managed arenas (default and heap) are capped at **1 GB** each. If a program attempts to grow beyond this limit, it panics. Use the `--arena-limit` flag to adjust the cap:

```bash
gray build main.gray --arena-limit=256MB   # restrict to 256 MB
gray build main.gray --arena-limit=2GB     # allow up to 2 GB
```

`grayc` rejects any `--arena-limit` value that is not a positive number of bytes up to 9223372036854775807 (an empty value, a sign, trailing characters, zero, and overflow are all errors); `gray build` also accepts the `KB`, `MB`, and `GB` suffixes.

User-created arenas (via `mem.arena()`) are not subject to this limit.

---

## 12. Program Execution

### 12.1 Program Structure

A Grayscale program consists of one or more source files that are compiled to a native binary by the Grayscale compiler. Each file may contain:

1. Import declarations
2. Using declarations
3. Top-level declarations (functions, structs, enums, constants)

### 12.2 Entry Point

Every Grayscale program must define a `main` function with no parameters and no return value:

```gray
do greet(name string) -> string {
    return "Hello, ${name}!"
}

do main() {
    println(greet("Grayscale"))
}
```

The `main` function is not called explicitly; it is invoked automatically when the program runs.

`main()` exits when control reaches its closing brace. An explicit `return` statement inside `main()` is not allowed. To terminate early, branch the remaining work behind an `if`/`otherwise`, or call `exit(code)` to end the program with a specific status.

### 12.3 Evaluation Order

Expressions are evaluated left-to-right. Function arguments are evaluated before the function is called.

Short-circuit evaluation applies to `&&` and `||`:

```gray
// If a is false, b() is not called
if a && b() { ... }

// If a is true, b() is not called
if a || b() { ... }
```

### 12.4 Program Termination

A program terminates when:

1. The `main` function returns
2. A runtime error occurs

---

## 13. CLI Commands

The `gray` command-line tool provides the following commands:

| Command | Description |
|---------|-------------|
| `gray <file.gray/.grayscale>` | Compile and run a source file |
| `gray build <file.gray/.grayscale>` | Compile to a distributable binary |
| `gray check <file.gray/.grayscale>` | Type-check without compiling |
| `gray test [path...]` | Compile and run `#test` functions |
| `gray watch <file.gray/.grayscale>` | Watch for changes and re-run on save |
| `gray fmt <path>` | Format source files |
| `gray fmt --stdin` | Format source from stdin and print the result |
| `gray doc <path>` | Generate documentation from `#doc` attributes |
| `gray new <name>` | Scaffold a new project |
| `gray man <name>` | Show documentation for builtins, stdlib, language reference, and error codes |
| `gray report` | Print system info for bug reports |
| `gray verify` | Run the built-in language verification test suite |
| `gray update` | Check for updates and upgrade |
| `gray install <build>` | Install an experimental build by number |
| `gray version` | Show version information |
| `gray cross build <file.gray/.grayscale>` | Cross-compile for another platform via Zig |
| `gray cross targets` | List supported cross-compilation targets |
| `gray completion <shell>` | Generate a shell tab-completion script |

### Global Flags

These flags are available on `gray <file>`, `build`, `check`, and `watch`:

| Flag | Description |
|------|-------------|
| `-q, --quiet <codes>` | Suppress warnings. Use `all` to suppress all, or a comma-separated list of warning codes (e.g. `W1001,W1003`; see ERRORS.md). |
| `--no-color` | Disable colored diagnostic output. |
| `--arena-limit=<size>` | Maximum arena memory per program. Accepts a size with unit suffix: `KB`, `MB`, or `GB` (e.g. `512MB`, `1GB`). Defaults to `1GB`. When exceeded at runtime, the program panics. |
| `--cc <compiler>` | C compiler for this invocation (see [C Compiler](#c-compiler)). |
| `-define:NAME=VALUE` | Override the value of the `#define` constant `NAME` at build time (see [7.5.7](#757-define-attribute)). May be repeated for different names. |

### Command Help

Every command prints its own help. `gray [command] --help` and `gray help [command]` are equivalent.

```bash
gray build --help
gray help build
```

The output has the command's description and examples, then its usage line and its flags. For a subcommand, name the parent first: `gray cross build --help` or `gray help cross build`. Naming a command that does not exist, as in `gray help nosuch` or `gray cross nosuch`, is an error.

`gray help` with no command, like `gray --help`, prints the root help: the command list and the global flags.

### C Compiler

`gray` compiles the generated C with the first of `$GRAY_CC`, `$CC`, `cc`, `gcc` or `clang` found on PATH. GCC, Clang and TinyCC (`tcc`) are supported. TinyCC compiles much faster, which suits the edit-run loop; it builds the runtime from source on every compile instead of linking `libgrayrt.a`.

```bash
GRAY_CC=tcc gray main.gray
```

`--cc <compiler>` on `gray <file.gray/.grayscale>` and `gray build` chooses the compiler for one invocation and takes precedence over `$GRAY_CC` and `$CC`. The value is a compiler name on PATH or a path to a compiler; if it cannot be found, `gray` reports it by name and exits non-zero.

```bash
gray main.gray --cc tcc
gray build main.gray -o app --cc /usr/local/bin/clang
```

`GRAY_CC` and `CC` are different settings. `GRAY_CC` chooses the compiler `gray` uses to compile `.gray/.grayscale` programs. When building Grayscale from source, `CC` chooses the compiler `make` uses to build `grayc` and the runtime, and `gray` falls back to `$CC` only when `$GRAY_CC` is unset.

```bash
CC=clang GRAY_CC=gcc make selfhost build   # grayc and the runtime built with clang
```

`make help` lists every make target. `make help TARGET=<name>` prints what one target does, the variables it reads and an example. `TARGET` is a variable because make rejects `--` options before the Makefile is read and accepts only one goal. An unknown name fails with an `Unknown target` error, and `TARGET=` on any target other than `help` is ignored.

```bash
make help TARGET=build
```

### 13.1 `gray <file.gray/.grayscale>`

Compile and run a source file in one step.

```
gray <file.gray/.grayscale> [flags] [-- args...]
```

Arguments after `--` are forwarded to the compiled program.

```bash
gray main.gray
gray main.gray -q all
gray main.gray -- --port 8080
```

### 13.2 `gray build`

Compile a source file to a native binary.

```
gray build <file.gray/.grayscale> [flags]
```

| Flag | Description |
|------|-------------|
| `-o, --output <name>` | Output binary name. Defaults to the input filename without `.gray/.grayscale`. |
| `--emit-c` | Emit the generated C source to a file without compiling to a binary. No binary is produced. Uses `-o` for the output path, or defaults to `<input>.c` (e.g., `main.gray` → `main.c`). A default path that is a symlink is not written to, and the command exits with an error. |
| `--time` | Show compilation timing. |
| `-g` | Build for a debugger. |
| `-q, --quiet <codes>` | Suppress warnings. |
| `--no-color` | Disable colored output. |
| `--arena-limit=<size>` | Cap arena memory (e.g. `512MB`, `1GB`). Default: `1GB`. |

The optimization level is chosen automatically. With `-g` the program is compiled without optimization, as a single unit with debug information, so a debugger shows `.gray/.grayscale` files, lines and variables:

```bash
gray build main.gray -g
lldb ./main
```

Unoptimized code uses more stack, so in a `-g` build deep recursion with large stack frames can end the program with a signal instead of a Grayscale panic.

```bash
gray build main.gray -o myapp
gray build main.gray --emit-c
gray build main.gray --emit-c -o output.c
gray build main.gray --time -q all
gray build main.gray --arena-limit=256MB
```

### 13.3 `gray check`

Type-check a file or project without compiling. Returns a non-zero exit code if errors are found.

```
gray check <file.gray/.grayscale | directory | directory/...> [flags]
```

A directory is checked as one merged module (§8.2); files directly in it form a module, and `dir/...` additionally checks each subdirectory as its own module. Unlike `fmt`, `doc` and `test`, which handle each file independently, `check` merges the files in a directory, so a directory of standalone programs fails with a duplicate definition. `check` does not require `main`.

| Flag | Description |
|------|-------------|
| `-q, --quiet <codes>` | Suppress warnings. |
| `--json` | Print diagnostics as a JSON document on stdout. |

```bash
gray check main.gray
gray check src/
gray check src/...
gray check main.gray --json
```

With `--json`, every lexer, parser and typechecker diagnostic is reported in one document, and the exit code is unchanged. A check with no diagnostics prints an empty list. Suppressed warnings are left out. `line`, `column` and `end_column` start at 1, and `help` is an empty string when there is none.

```json
{"diagnostics": [{"severity": "error", "code": "E3001", "message": "type mismatch: cannot assign string to i64", "file": "main.gray", "line": 4, "column": 5, "end_column": 5, "help": ""}]}
```

### 13.4 `gray test`

Compile and run every function marked with the `#test` attribute.

```
gray test [path...] [flags]
```

With no path, `gray test` scans the current directory recursively for `.gray/.grayscale`
files containing a `#test` function (the same as `gray test ./...`). Paths
follow the same patterns as `gray fmt` (see §13.6): a single file, a directory
(non-recursive), or `dir/...` (recursive). Each source file is compiled to its
own temporary test binary and run.

| Flag | Description |
|------|-------------|
| `--filter <text>` | Run only the `#test` functions whose name contains `<text>`. |
| `--no-color` | Disable colored output. |
| `-define:NAME=VALUE` | Override a `#define` constant in every test binary (see [7.5.7](#757-define-attribute)). |

A failed `assert`, runtime panic, or `exit` call inside a `#test` function is
reported as a failure and the runner continues. The exit code is non-zero if any test fails
or any file fails to compile.

`--filter` matches function names, not file names, and is case-sensitive. A test that does not
match is not executed, the totals count only the tests that ran, and a file with no matching test
is not listed. A file that fails to compile is still reported. If no test matches in any file,
`gray test` says so and exits non-zero. An empty value is an error.

```bash
gray test
gray test --filter adds
gray test math_test.gray
gray test ./src/...
```

### 13.5 `gray watch`

Watch a file or directory for changes and re-run on save. Automatically discovers and watches imported files.

```
gray watch <file.gray/.grayscale | directory> [flags]
```

| Flag | Description |
|------|-------------|
| `-q, --quiet <codes>` | Suppress warnings. |
| `--no-color` | Disable colored output. |

When watching a directory, Grayscale finds the file containing `main()` and watches all `.gray/.grayscale` files in the directory.

```bash
gray watch main.gray
gray watch src/
```

### 13.6 `gray fmt`

Format `.gray/.grayscale` source files in place, or source read from stdin. Normalizes indentation to 4 spaces, removes trailing whitespace, ensures a final newline, and collapses runs of more than 2 blank lines.

```
gray fmt <path> [flags]
gray fmt --stdin [--check]
```

| Flag | Description |
|------|-------------|
| `--check` | Check formatting without modifying files. Exits non-zero if any file would change. Intended for CI. |
| `--stdin` | Read source from stdin and print the formatted source to stdout. Takes no path, and modifies no file. |

With `--stdin`, source with lexer or parser errors prints nothing on stdout,
prints the diagnostics to stderr and exits non-zero. With `--stdin --check`,
no source is printed and the command exits non-zero if the source would change.

Supported path patterns:

| Pattern | Scope |
|---------|-------|
| `file.gray/.grayscale` | Single file |
| `dir` | All `.gray/.grayscale` files in directory (non-recursive) |
| `...`, `./...`, or `dir/...` | Recursive walk for all `.gray/.grayscale` files |

Symlinks found inside a directory are skipped. A symlink named as an argument
is processed.

A file named more than once is processed once. A path that does not exist, or
is neither a `.gray/.grayscale` file nor a directory, is reported and skipped; the command
still processes the remaining paths and then exits non-zero. `gray doc` and
`gray test` accept the same patterns.

```bash
gray fmt main.gray
gray fmt src/
gray fmt ./...
gray fmt --check ./...
gray fmt --stdin < main.gray
```

### 13.7 `gray doc`

Generate markdown documentation from `#doc` attributes in source files.

```
gray doc <path> [flags]
```

| Flag | Description |
|------|-------------|
| `-o, --output <path>` | Output file path. Defaults to `DOCS.md`. |

Supports the same path patterns as `gray fmt` (single file, directory, `./...` recursive).

An existing output file is replaced only if `gray doc` generated it. Any other
file is left unchanged and the command exits with an error. The command also
exits with an error, writing nothing, when the output path is a symlink.

```bash
gray doc main.gray
gray doc ./...
gray doc src/ -o API.md
```

### 13.8 `gray new`

Scaffold a new Grayscale project.

```
gray new [project-name] [flags]
```

| Flag | Description |
|------|-------------|
| `-t, --template <name>` | Template to use. One of: `basic`, `cli`, `lib`, `multi`, `server`, `client`. Defaults to `basic`. |
| `-s, --server-type <type>` | `minimal` or `normal`. Only applies to `server` and `client` templates. Defaults to `normal`. |
| `-c, --comments` | Include a quick-reference comment block in the entry file. |
| `-f, --force` | Overwrite an existing directory. |

Running `gray new` with no arguments enters interactive mode, which prompts for the project name, template, and options.

```bash
gray new myapp
gray new myapp -t cli
gray new myapi -t server -s minimal
gray new myapp -t basic -c
gray new                          # interactive mode
```

### 13.9 `gray man`

Show documentation for builtin functions, stdlib modules, stdlib types, language reference (keywords, types, symbols, attributes), and error, warning and panic codes.

```
gray man [name]
```

| Argument | Result |
|----------|--------|
| *(none)* | Show usage and list available stdlib modules. |
| `builtins` | List all builtin functions by category. |
| `<module>` | List all functions and types in a stdlib module. |
| `<name>` | Show documentation for a specific function or type. |
| `<module>.<name>` | Qualified lookup to resolve ambiguity. |
| `lang` | Overview of all language reference categories. |
| `keywords` | List all keywords by category. |
| `types` | List all types by category. |
| `symbols` | List all symbols. |
| `attributes` | List all attributes. |
| `<code>` | Show the kind, category and message of an error (E), warning (W) or panic (P) code. Case is ignored. |

```bash
gray man
gray man builtins
gray man math
gray man println
gray man strings.contains
gray man lang
gray man keywords
gray man struct
gray man i8
gray man flags
gray man E3001
```

> 💡 **Tip:** Do not include `()` in the name — the shell interprets bare parentheses as a function definition before `gray` sees them. Use the name alone: `gray man println`, not `gray man println()`.

> 💡 **Tip:** For attributes, omit the `#` prefix — the shell treats `#` as a comment. Use `gray man flags`, not `gray man #flags`.

### 13.10 `gray report`

Print system information for filing bug reports.

```
gray report
```

Output includes Grayscale version, commit hash, OS, CPU, RAM, C compiler version, and target triple.

### 13.11 `gray update`

Check for updates and upgrade to a newer version.

```
gray update
```

### 13.12 `gray install`

Install an experimental build of Grayscale by its build number, replacing the current installation. A build older than the running one can be installed; a warning is printed first. Before installing, `gray install` offers to show the build's section of `CHANGELOG.md`, then asks for confirmation; both questions default to no. Any other version is downloaded from the releases page.

```
gray install <build>
```

```bash
gray install build8
```

### 13.13 `gray version`

Show the installed version, build commit, build timestamp, and whether newer versions are available.

```
gray version
```

### 13.14 `gray verify`

Run the built-in language verification suite. Compiles and runs an embedded Grayscale test program to confirm the toolchain (compiler, runtime, C backend) is working. Exits non-zero on failure.

```
gray verify
```

Not available on Windows, which has no runtime yet.

### 13.15 `gray cross build`

Cross-compile a Grayscale source file for another platform using Zig as the C cross-compiler backend.

```
gray cross build <file.gray/.grayscale> --target <target> [flags]
```

| Flag | Description |
|------|-------------|
| `--target <target>` | Target platform (required) |
| `-o, --output <name>` | Output binary name (default: the source file name without its extension, followed by `-` and the target, with `.exe` appended for Windows targets, e.g. `main-linux-arm64`) |
| `--emit-c` | Emit generated C source to a file (no binary) |
| `--time` | Show compilation timing |
| `-q, --quiet <codes>` | Suppress warnings (`all` or comma-separated codes) |
| `--no-color` | Disable colored output |

**Supported targets:**

| Target | Zig Triple |
|--------|------------|
| `linux-amd64` | `x86_64-linux-gnu` |
| `linux-arm64` | `aarch64-linux-gnu` |
| `windows-amd64` | `x86_64-windows-gnu` |
| `mac-arm64` | `aarch64-macos` |
| `mac-amd64` | `x86_64-macos` |

Zig must be installed and available on PATH. It is only required for cross-compilation — native builds (`gray build`) use the system C compiler.

Examples:

```
gray cross build main.gray --target linux-amd64
gray cross build main.gray --target windows-amd64 -o myapp.exe
gray cross build main.gray --target linux-arm64 --emit-c
```

### 13.16 `gray cross targets`

List all supported cross-compilation targets and their corresponding Zig triples.

```
gray cross targets
```

### 13.17 `gray completion`

Generate a tab-completion script for `bash`, `zsh`, `fish`, or `powershell`.

```
gray completion <shell>
```

`make grayc install`, `make selfhost install`, `gray update`, and `gray install` install the script for the shell named by `$SHELL` (PowerShell on Windows), and `gray completion install` does the same on demand. No rc file is modified; when the script cannot be written, one line names the command to run instead.

| Shell | Installed to |
|-------|--------------|
| zsh | `_gray` in the first writable directory on zsh's `fpath` |
| bash | `$XDG_DATA_HOME/bash-completion/completions/gray` (default `~/.local/share/...`) |
| fish | `$XDG_CONFIG_HOME/fish/completions/gray.fish` (default `~/.config/...`) |
| powershell | `~/.gray/completions/gray.ps1` |

To load the script by hand instead:

| Shell | Setup |
|-------|-------|
| zsh | add `source <(gray completion zsh)` to `~/.zshrc`, after `compinit` has run |
| bash | add `source <(gray completion bash)` to `~/.bashrc` |
| fish | `gray completion fish > ~/.config/fish/completions/gray.fish` |
| powershell | add `gray completion powershell \| Out-String \| Invoke-Expression` to your profile |

Once loaded, Tab completes:

- subcommand names
- `.gray` and `.grayscale` files and directories, for `gray <file>` and the commands that take source paths (`build`, `check`, `watch`, `fmt`, `doc`, `test`, `cross build`)
- flag values for `gray new --template`, `gray new --server-type`, and `gray cross build --target`
- names for `gray man`, such as `gray man os.exec`

---

For every error, warning, and panic code, see [ERRORS.md](ERRORS.md). `gray man <code>` prints the entry for a single code.

*This document is the authoritative specification for the Grayscale programming language.*
