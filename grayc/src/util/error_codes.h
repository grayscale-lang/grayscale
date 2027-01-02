/*
 * error_codes.h — Single source of truth for all compiler error, warning,
 * and panic codes, used by both the compiler and ERRORS.md generation.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAYC_ERROR_CODES_H
#define GRAYC_ERROR_CODES_H

/* --- E1xxx: Reading Your Code (Lexer) ---
 *
 * NOTE: Lexer errors are NOT emitted via diagnostic_error_message() inside lexer.c.
 * Instead, when the lexer encounters an invalid token it sets two fields
 * on the Lexer struct: error_code (e.g. "E1010") and error_message, and
 * returns a TOKEN_ILLEGAL token. The parser's next_token() helper in
 * parser.c detects TOKEN_ILLEGAL and surfaces the error via diagnostic_error_message()
 * at that point. This keeps the lexer free of diagnostic dependencies.
 * All E1xxx codes defined here are emitted through that single path.
 */
#define GRAY_LEXER_ERRORS \
    GRAY_ERROR("E1003", "syntax", "unclosed multi-line comment; add */") \
    GRAY_ERROR("E1005", "syntax", "unclosed character; add a closing single quote") \
    GRAY_ERROR("E1006", "syntax", "invalid escape sequence in string; valid escapes are \\n \\t \\\\ \\\" and \\x") \
    GRAY_ERROR("E1007", "syntax", "invalid escape sequence in character") \
    GRAY_ERROR("E1010", "syntax", "invalid number format; hex (0x), octal (0o), or binary (0b) prefix must be followed by digits") \
    GRAY_ERROR("E1011", "syntax", "number cannot have consecutive underscores") \
    GRAY_ERROR("E1012", "syntax", "numeric literals cannot start with an underscore; did you mean '%s'?") \
    GRAY_ERROR("E1013", "syntax", "number cannot end with an underscore") \
    GRAY_ERROR("E1014", "syntax", "number cannot have an underscore before the decimal point") \
    GRAY_ERROR("E1015", "syntax", "number cannot have an underscore after the decimal point") \
    GRAY_ERROR("E1016", "syntax", "number cannot end with a trailing decimal point; add a digit after the dot") \
    GRAY_ERROR("E1017", "syntax", "unclosed raw string; add a closing backtick") \
    GRAY_ERROR("E1018", "syntax", "a char holds exactly one character; use a string for multiple") \
    GRAY_ERROR("E1019", "syntax", "unexpected '#' character; use '//' for comments") \
    GRAY_ERROR("E1020", "syntax", "unexpected '|' character; use '||' for logical OR") \
    GRAY_ERROR("E1021", "syntax", "unclosed string; add a closing double quote") \
    GRAY_ERROR("E1022", "syntax", "unexpected character") \
    GRAY_ERROR("E1023", "syntax", "string literals cannot span multiple lines; use a raw string with backticks for multi-line text") \
    GRAY_ERROR("E1024", "syntax", "identifier exceeds the maximum length of 255 characters") \
    GRAY_ERROR("E1025", "syntax", "this symbol is not part of the language; declare a type parameter with 'generic' (e.g. 'do identity(kind generic, x kind) -> kind')") \
    GRAY_ERROR("E1026", "syntax", "NUL byte in source file; remove the NUL byte")

/* --- E2xxx: Understanding Your Code (Parser) --- */
#define GRAY_PARSER_ERRORS \
    GRAY_ERROR("E2001", "syntax", "unexpected symbol") \
    GRAY_ERROR("E2002", "syntax", "missing symbol; expected a bracket, parenthesis, or keyword") \
    GRAY_ERROR("E2010", "syntax", "cannot use module '%s' before importing it; add 'import @%s' before the using statement") \
    GRAY_ERROR("E2011", "syntax", "constant '%s' must have a value; add = followed by a value") \
    GRAY_ERROR("E2012", "syntax", "duplicate parameter name '%s'") \
    GRAY_ERROR("E2013", "syntax", "duplicate field name '%s' in struct '%s'") \
    GRAY_ERROR("E2014", "syntax", "duplicate variant name '%s' in enum '%s'") \
    GRAY_ERROR("E2015", "syntax", "duplicate field '%s' in struct literal; field can only be initialized once") \
    GRAY_ERROR("E2016", "syntax", "enum '%s' has no values; an enum must have at least one value") \
    GRAY_ERROR("E2017", "syntax", "stray comma; remove the extra ','") \
    GRAY_ERROR("E2025", "syntax", "expected integer or constant for array size; the second value in [type, size] must be a positive integer or a const integer identifier") \
    GRAY_ERROR("E2036", "syntax", "imports must be at the top of the file, not inside a function") \
    GRAY_ERROR("E2037", "syntax", "duplicate function '%s' in struct '%s'") \
    GRAY_ERROR("E2038", "syntax", "'%s' is a reserved type name and cannot be used as %s name") \
    GRAY_ERROR("E2039", "syntax", "required parameter '%s' cannot come after a parameter with a default value") \
    GRAY_ERROR("E2043", "syntax", "duplicate case value in when statement") \
    GRAY_ERROR("E2050", "syntax", "break and continue can only be used inside a loop") \
    GRAY_ERROR("E2051", "syntax", "nested function declarations are not allowed; define '%s' at the top level") \
    GRAY_ERROR("E2053", "syntax", "%s '%s' must be defined at the file scope, not inside a function") \
    GRAY_ERROR("E2056", "syntax", "executable statements are not allowed at file scope; put this inside a function") \
    GRAY_ERROR("E2057", "syntax", "invalid interpolation syntax; use ${variable} instead of $variable") \
    GRAY_ERROR("E2058", "syntax", "cannot declare a struct or enum inside %s '%s'; define it at the file scope") \
    GRAY_ERROR("E2059", "syntax", "empty when block; add at least one 'is' branch") \
    GRAY_ERROR("E2060", "syntax", "too many return values; a function can return at most %d values") \
    GRAY_ERROR("E2062", "syntax", "too many variables in multi-variable declaration; maximum is %d") \
    GRAY_ERROR("E2063", "syntax", "named return value '%s' conflicts with %s of the same name") \
    GRAY_ERROR("E2064", "syntax", "function '%s' conflicts with field '%s' in struct '%s'") \
    GRAY_ERROR("E2065", "syntax", "enum variant '%s' cannot have the same name as its enum type '%s'") \
    GRAY_ERROR("E2066", "syntax", "struct field '%s' cannot have the same name as its struct type '%s'") \
    GRAY_ERROR("E2067", "syntax", "struct '%s' has no fields; a struct must have at least one field") \
    GRAY_ERROR("E2068", "syntax", "%ss must be declared with 'const', not 'mut'; change 'mut' to 'const'") \
    GRAY_ERROR("E2069", "syntax", "members on the same line must be separated by ';'; add ';' between them or start the next member on a new line") \
    GRAY_ERROR("E2071", "syntax", "empty string interpolation '${}'; interpolation requires an expression between the braces") \
    GRAY_ERROR("E2072", "syntax", "'&' is not a valid operator; use 'addr(x)' to take the address of a variable") \
    GRAY_ERROR("E2073", "syntax", "function calls cannot have whitespace between the name and the opening parenthesis; write 'name(...)' with no space or newline") \
    GRAY_ERROR("E2074", "syntax", "member access cannot have whitespace before the dot; write 'obj.field' or 'Enum.VARIANT' with no space or newline") \
    GRAY_ERROR("E2075", "syntax", "index expressions cannot have whitespace before the opening bracket; write 'arr[i]' with no space or newline") \
    GRAY_ERROR("E2076", "syntax", "postfix operators ('++', '--', '^') cannot have whitespace before them; write 'x++', 'x--', or 'p^' with no space or newline") \
    GRAY_ERROR("E2077", "syntax", "empty index expression '[]'; indexing requires an expression between the brackets, e.g. 'arr[i]'") \
    GRAY_ERROR("E2079", "syntax", "'nil' is a value, not a type; for a function that returns nothing, omit the '-> ...' clause") \
    GRAY_ERROR("E2080", "syntax", "invalid character in C header path; only [A-Za-z0-9./_+-] are permitted") \
    GRAY_ERROR("E2081", "syntax", "'^' is a dereference operator, not a type modifier; for a pointer return type write '^%s', not '%s^'") \
    GRAY_ERROR("E2082", "syntax", "arrays and maps of typed func signatures are not supported; use '[func]', '[func, N]' or 'map[K:func]' with '()func_name' values instead") \
    GRAY_ERROR("E2083", "syntax", "enum variant '%s' cannot have both a payload and an explicit value") \
    GRAY_ERROR("E2084", "syntax", "blank identifier '_' requires '='; use '%s _ = <expr>' to discard a result") \
    GRAY_ERROR("E2085", "syntax", "when statement already has a default branch; only one default is allowed") \
    GRAY_ERROR("E2086", "syntax", "'%s' requires a value on the left side; '%s' checks whether a value belongs to a collection or range") \
    GRAY_ERROR("E2088", "syntax", "mixed keyword aliases in the same file; '%s' used here, but '%s' was used on line %d") \
    GRAY_ERROR("E2089", "syntax", "#discard attribute can only be applied to function declarations, not struct fields") \
    GRAY_ERROR("E2090", "syntax", "duplicate '%s' attribute; each attribute may appear at most once per declaration") \
    GRAY_ERROR("E2091", "syntax", "unknown attribute '%s'; valid attributes are doc, json, flags, strict, discard, deprecated, test") \
    GRAY_ERROR("E2092", "syntax", "'#[...]' attribute list must be on a single line") \
    GRAY_ERROR("E2093", "syntax", "malformed '#[...]' attribute list") \
    GRAY_ERROR("E2094", "syntax", "attribute is applied to the wrong kind of declaration, or its argument is malformed") \
    GRAY_ERROR("E2095", "syntax", "a field tag cannot be shared across grouped field names; give each field its own tag, separating fields with ';' or a new line") \
    GRAY_ERROR("E2096", "syntax", "'generic' declares a type parameter and is only valid as the type of a function parameter; it cannot be used in variable declarations, struct fields, enum variants, return types, container element types, tuple positions, or global variables") \
    GRAY_ERROR("E2097", "syntax", "a 'generic' parameter cannot have a default value; its argument is the type the caller passes") \
    GRAY_ERROR("E2098", "syntax", "imports must come before all other declarations in the file") \
    GRAY_ERROR("E2099", "syntax", "a mutable (&) parameter cannot have a default value; the caller must pass a variable to modify") \
    GRAY_ERROR("E2100", "syntax", "%d names but %d values in declaration; give one value per name, or a single value for all of them") \
    GRAY_ERROR("E2101", "syntax", "a declaration with a list of values takes one shared type after the last name; per-name types are not supported") \
    GRAY_ERROR("E2102", "syntax", "'or_default' needs a binding to substitute into; write 'mut value = call() or_default fallback'") \
    GRAY_ERROR("E2103", "syntax", "a label can only be placed before a loop; '%s' is followed by something that is not 'for', 'for_each', 'as_long_as' or 'loop'") \
    GRAY_ERROR("E2104", "syntax", "statements on the same line must be separated by ';'; add ';' between them or start the next statement on a new line") \
    GRAY_ERROR("E2105", "syntax", "expected a type; write it on the same line, after the name, and separate names that share a type with ','") \
    GRAY_ERROR("E2106", "syntax", "a 'generic' parameter cannot be mutable; remove '&' from the type parameter")

/* --- E3xxx: Type Problems (Typechecker) --- */
#define GRAY_TYPE_ERRORS \
    GRAY_ERROR("E3001", "types", "type mismatch: cannot assign %s to %s") \
    GRAY_ERROR("E3002", "types", "invalid operands: cannot use '%s' with %s and %s") \
    GRAY_ERROR("E3003", "types", "%s index must be an integer, got %s") \
    GRAY_ERROR("E3004", "types", "strings are not element-assignable; individual string characters cannot be modified by index") \
    GRAY_ERROR("E3005", "types", "cannot modify constant '%s'; declare with 'mut' to make it mutable") \
    GRAY_ERROR("E3006", "types", "too many variables; the function returns %d value(s) but variable %d was requested") \
    GRAY_ERROR("E3007", "types", "cannot negate type '%s'; only numeric types support negation") \
    GRAY_ERROR("E3008", "types", "type '%s' does not support indexing; only arrays, maps, and strings can be indexed") \
    GRAY_ERROR("E3009", "types", "cannot iterate over type '%s'; for_each requires an array, map, or string") \
    GRAY_ERROR("E3010", "types", "struct '%s' has no field '%s'") \
    GRAY_ERROR("E3011", "types", "'%s' is a type, not a value; did you mean to declare a type? (e.g., 'mut x %s = ...')") \
    GRAY_ERROR("E3012", "types", "'%s()' requires a variable, field, or index expression; cannot take %s of a literal or expression") \
    GRAY_ERROR("E3013", "types", "type '%s' does not support access via dot notation") \
    GRAY_ERROR("E3015", "types", "'%s' is a %s, not a function; it cannot be called") \
    GRAY_ERROR("E3016", "types", "cannot dereference non-pointer type '%s'; only ^T types can use ^") \
    GRAY_ERROR("E3017", "types", "'fmt.%s()' cannot format value of type '%s'; use 'println()' for composite types, or access individual fields") \
    GRAY_ERROR("E3018", "types", "type mismatch in 'when'; comparing '%s' with '%s'") \
    GRAY_ERROR("E3019", "types", "signedness mismatch: cannot convert between '%s' and '%s' without a cast; the value may not round-trip") \
    GRAY_ERROR("E3024", "types", "function '%s' must return a value but has no return statement") \
    GRAY_ERROR("E3027", "types", "cannot pass %s to %s of '%s'; expected a mutable variable") \
    GRAY_ERROR("E3031", "types", "function '%s' cannot be used as a value; did you mean '%s()' or '()%s'?") \
    GRAY_ERROR("E3032", "types", "cannot compare enum '%s' with enum '%s'; different enum types are never equal") \
    GRAY_ERROR("E3033", "types", "duplicate value in enum '%s': '%s' and '%s' both have the same value") \
    GRAY_ERROR("E3034", "types", "'any' type is reserved for internal use and cannot be used in declarations") \
    GRAY_ERROR("E3035", "types", "not all code paths in '%s' return a value") \
    GRAY_ERROR("E3036", "types", "value %s is out of range for type '%s' (valid range: %s to %s)") \
    GRAY_ERROR("E3038", "types", "'void' cannot be used as %s") \
    GRAY_ERROR("E3039", "types", "'ensure' expects a function call; for example: 'ensure close(file)'") \
    GRAY_ERROR("E3040", "types", "'%s' returns %d values; use 'mut a, b = %s()' to capture all of them") \
    GRAY_ERROR("E3041", "types", "cannot interpolate %s of tagged enum '%s'") \
    GRAY_ERROR("E3043", "types", "cannot convert %s to %s") \
    GRAY_ERROR("E3044", "types", "cannot access field '%s' on type '%s'; use an instance variable instead") \
    GRAY_ERROR("E3045", "types", "'%s' requires a function that returns (T, Error); '%s()' does not return an error") \
    GRAY_ERROR("E3046", "types", "integer literal %s does not fit any integer type; integers range from -2^255 (i256) to 2^256 - 1 (u256)") \
    GRAY_ERROR("E3047", "types", "enum '%s' has no member '%s'") \
    GRAY_ERROR("E3048", "types", "operator '+' on strings requires both operands to be strings; got '%s' and '%s'") \
    GRAY_ERROR("E3049", "types", "cannot use '%s' on enum values; enums only support == and != comparisons") \
    GRAY_ERROR("E3050", "types", "array needs a type annotation; declare as [T] (e.g., mut x [i64] = {1, 2, 3})") \
    GRAY_ERROR("E3051", "types", "map needs a type annotation; declare as [K:V] or map[K:V] (e.g., mut x [string:i64] = {\"a\": 1})") \
    GRAY_ERROR("E3052", "types", "too many elements in array initializer; declared size is %d, got %d") \
    GRAY_ERROR("E3053", "types", "type mismatch in %s; expected '%s', got '%s'") \
    GRAY_ERROR("E3054", "types", "mutable arrays cannot have a fixed size; remove the size or use 'const' (e.g., mut %s %.*s] = ...)") \
    GRAY_ERROR("E3055", "types", "const arrays must have a fixed size; declare as [T, N] (e.g., const %s [%.*s, %d] = ...)") \
    GRAY_ERROR("E3056", "types", "#strict when is not exhaustive; missing variant '%s.%s'") \
    GRAY_ERROR("E3057", "types", "type '%s' cannot be used as a map key; only primitive types (integers, floats, string, bool, char) and enums without payloads are hashable") \
    GRAY_ERROR("E3058", "types", "in instantiation of generic function '%s' with %s") \
    GRAY_ERROR("E3059", "types", "maps cannot be declared const; use 'mut' for maps or a struct for fixed data") \
    GRAY_ERROR("E3061", "types", "%s '%s' cannot contain itself by value") \
    GRAY_ERROR("E3062", "types", "'%s' cannot be declared const; use 'mut' (every operation on a '%s' mutates its state)") \
    GRAY_ERROR("E3066", "types", "function reference signature mismatch: expected %s, got %s") \
    GRAY_ERROR("E3068", "types", "'void' is not a user-facing type; omit the '-> R' clause to declare a function with no return value") \
    GRAY_ERROR("E3069", "types", "'&' on a parameter must come before the name, not the type; write '&%s %s' to mark this parameter mutable") \
    GRAY_ERROR("E3070", "types", "'ensure' may only appear at the top level of a function body; lift it out of the enclosing block") \
    GRAY_ERROR("E3071", "types", "cannot 'return nil' from a function whose return type contains a 'generic' parameter's name; 'nil' is not a valid value for every type argument (e.g. i64, string)") \
    GRAY_ERROR("E3072", "types", "cannot return 'nil' from a function that returns '%s'; nil is only valid for pointer and error types") \
    GRAY_ERROR("E3073", "types", "'return' is not allowed in 'main()'; 'main()' exits when control reaches the closing brace") \
    GRAY_ERROR("E3074", "types", "arrays cannot be compared with comparison operators; use 'arrays.is_equal(a, b)' for equality, or compare elements individually for ordering") \
    GRAY_ERROR("E3075", "types", "chained struct function calls are not supported; assign the intermediate result to a variable, then call the next struct function on it") \
    GRAY_ERROR("E3076", "types", "maps cannot be compared with comparison operators; use 'maps.is_equal(a, b)' for equality (maps have no defined ordering)") \
    GRAY_ERROR("E3077", "types", "structs cannot be compared with comparison operators; compare individual fields instead (e.g., 'a.x == b.x', 'a.x < b.x')") \
    GRAY_ERROR("E3078", "types", "pointer arithmetic is not supported; '^T' is the address of one value, not a buffer") \
    GRAY_ERROR("E3079", "types", "cannot take a mutable reference to const variable '%s'; declare '%s' as 'const', or 'copy()' the value to get an independent mutable instance") \
    GRAY_ERROR("E3080", "types", "function must return named variable '%s', not a different expression") \
    GRAY_ERROR("E3081", "types", "function '%s' used as a statement without being called; did you mean '%s()'?") \
    GRAY_ERROR("E3083", "types", "'from_c_string()' requires a raw C pointer; '%s' is not a pointer type. 'from_c_string()' is only valid with values from C interop ('extern import \"header.h\"')") \
    GRAY_ERROR("E3084", "types", "'type_of()' expects a value, not a type name '%s'; use 'type_of(instance)' instead") \
    GRAY_ERROR("E3085", "types", "'in' operator type mismatch: cannot check if '%s' is in '%s'") \
    GRAY_ERROR("E3086", "types", "'fmt.%s' format string must be a string literal; use string interpolation for dynamic values") \
    GRAY_ERROR("E3087", "types", "'%%n' is not permitted in fmt format strings") \
    GRAY_ERROR("E3088", "types", "'fmt.%s' format directive '%%%s' expects %s but element %d has type '%s'") \
    GRAY_ERROR("E3089", "usage", "'%s()' can fail; use '%s' to handle the error, '%s' to discard it, or add %s") \
    GRAY_ERROR("E3090", "types", "'!' only works on bool; got '%s'") \
    GRAY_ERROR("E3091", "types", "'%s' cannot be used as a condition") \
    GRAY_ERROR("E3092", "types", "cannot compare '%s' to nil; only Error types and pointers can be nil") \
    GRAY_ERROR("E3093", "types", "cannot use '%s' on '%s'") \
    GRAY_ERROR("E3094", "types", "cannot assign '%s' to element of '%s'") \
    GRAY_ERROR("E3095", "types", "'in' only works with arrays, maps, and strings; got '%s'") \
    GRAY_ERROR("E3096", "types", "cannot negate unsigned type '%s'; negation of unsigned types is not defined") \
    GRAY_ERROR("E3098", "types", "type mismatch: cannot assign '%s' to '%s' through pointer dereference") \
    GRAY_ERROR("E3099", "types", "'%s' is a stdlib type name and the module that provides it is imported; rename this type or drop the import") \
    GRAY_ERROR("E3100", "types", "type name '%s' cannot be used as a value") \
    GRAY_ERROR("E3101", "types", "func reference variables must be declared with 'const', not 'mut'; func references are compile-time aliases") \
    GRAY_ERROR("E3102", "types", "function '%s' returns a func type; func references cannot be assigned from function return values. Use '()func_name' or 'ref(func_name)' to create a func reference") \
    GRAY_ERROR("E3103", "types", "#json struct '%s' cannot have func-typed field '%s'; func references have no JSON representation") \
    GRAY_ERROR("E3104", "types", "#json struct '%s' cannot declare functions; #json structs are data-only — move '%s' to a standalone function") \
    GRAY_ERROR("E3105", "types", "'fmt.%s': unknown format directive '%%%c'") \
    GRAY_ERROR("E3106", "types", "'fmt.%s': dangling '%%' at end of format string") \
    GRAY_ERROR("E3107", "types", "'fmt.%s': format string has %d directive(s) but %d element(s) were passed (too few)") \
    GRAY_ERROR("E3108", "types", "'fmt.%s': format string has %d directive(s) but %d element(s) were passed (too many)") \
    GRAY_ERROR("E3109", "types", "#json struct '%s' cannot have default field values; field '%s' has a default") \
    GRAY_ERROR("E3110", "types", "implicit enum selector '.%s' requires type context; use the full form 'EnumName.%s' or add a type annotation") \
    GRAY_ERROR("E3111", "types", "payload types are not allowed on string enum variants") \
    GRAY_ERROR("E3112", "types", "payload types are not allowed on #flags enum variants") \
    GRAY_ERROR("E3113", "types", "variant '%s' of enum '%s' expects %d payload value(s), got %d") \
    GRAY_ERROR("E3114", "types", "variant '%s' of enum '%s' has no payload; remove the arguments") \
    GRAY_ERROR("E3115", "types", "enum '%s' is not a tagged enum; variant '%s' cannot be called") \
    GRAY_ERROR("E3116", "types", "wrong number of bindings for variant '%s'; expected %d, got %d") \
    GRAY_ERROR("E3117", "types", "cannot compare enum '%s' with '%s'; use an enum variant like '%s.VARIANT', or cast to an integer with 'cast(value, i64)'") \
    GRAY_ERROR("E3118", "types", "cannot assign %s to enum '%s'; use an enum variant like '%s.VARIANT'") \
    GRAY_ERROR("E3119", "types", "fixed-size arrays are not allowed in function parameters; use '[%s]' instead of '%s' for parameter '%s'") \
    GRAY_ERROR("E3120", "types", "pointer ordering comparisons are not supported; only == and != are allowed on pointers") \
    GRAY_ERROR("E3121", "types", "cannot use '%s' as a condition in a when statement; allowed types are integers, floats, string, char, bool, and enum") \
    GRAY_ERROR("E3122", "safety", "cannot modify value through pointer '%s'; the pointee is a const-declared variable") \
    GRAY_ERROR("E3123", "iteration", "'for_each' with both positions discarded accesses nothing; use 'for _ in range(0, len(collection))' to iterate by count") \
    GRAY_ERROR("E3124", "types", "operator '%s' is not defined for tagged enum '%s'; tagged enums carry payloads and cannot be compared with == or !=") \
    GRAY_ERROR("E3125", "types", "'%s' is not a compile-time integer constant; array size must be a const integer value") \
    GRAY_ERROR("E3126", "types", "array size must be greater than zero; '%s' resolves to %s") \
    GRAY_ERROR("E3127", "types", "generic parameter '%s' is used as a struct literal, so its argument must be a struct type, but '%s' is not a struct") \
    GRAY_ERROR("E3128", "types", "a 'generic' parameter takes a type name, but got a non-type expression; pass a type name like 'MyStruct' or 'i64'") \
    GRAY_ERROR("E3129", "safety", "empty loop body; this will loop forever at runtime") \
    GRAY_ERROR("E3130", "types", "bare 'func' is not allowed as a struct field type") \
    GRAY_ERROR("E3131", "types", "file-scope 'const' requires an explicit type annotation; write 'const %s %s = ...' instead") \
    GRAY_ERROR("E3132", "types", "alias target type '%s' is not defined") \
    GRAY_ERROR("E3133", "types", "alias '%s' creates a circular reference") \
    GRAY_ERROR("E3134", "types", "alias '%s' cannot target a module-qualified type; only local types can be aliased") \
    GRAY_ERROR("E3135", "types", "alias '%s' cannot target 'generic'; it declares a type parameter and is only valid as the type of a function parameter") \
    GRAY_ERROR("E3136", "types", "empty array literal has no elements to infer a type from; add at least one element or use a typed declaration") \
    GRAY_ERROR("E3137", "types", "constant division overflows; %lld / %lld cannot be represented in type '%s'") \
    GRAY_ERROR("E3138", "types", "float literal overflows f64; max magnitude is 1.7976931348623157e308") \
    GRAY_ERROR("E3140", "types", "#json struct '%s' field '%s' has type '%s', which has no JSON representation; #json fields must be a number type, string, bool, enum, #json struct, or an array of a number type, string, bool, or #json struct") \
    GRAY_ERROR("E3141", "types", "'%s' is a struct, not an enum; it has no variant or member '%s'") \
    GRAY_ERROR("E3142", "types", "function '%s' cannot have a func return type; a returned func value cannot be called, assigned, or stored") \
    GRAY_ERROR("E3143", "types", "#flags enum '%s' has %d variants; a #flags enum may have at most 63, one per usable bit of int64") \
    GRAY_ERROR("E3144", "types", "#error_code attribute can only be applied to enum declarations") \
    GRAY_ERROR("E3145", "types", "#error_code enum '%s' must be plain integer-backed; string-backed enums cannot contribute to the ErrorCode set") \
    GRAY_ERROR("E3146", "types", "#error_code enum '%s' variant '%s' has an explicit value; the compiler owns ErrorCode numbering") \
    GRAY_ERROR("E3147", "types", "#error_code enum '%s' cannot have payload variants") \
    GRAY_ERROR("E3148", "types", "ErrorCode variant '%s' is already defined; every variant name in the ErrorCode set must be unique") \
    GRAY_ERROR("E3149", "types", "'when err.code' must have a default branch; ErrorCode is an open enum and can never be exhaustive") \
    GRAY_ERROR("E3150", "types", "'io.read_lines' line limit cannot be negative; pass 0 to read to end of file") \
    GRAY_ERROR("E3151", "types", "'when err.code' cannot be #strict; ErrorCode is an open enum and can never be exhaustive") \
    GRAY_ERROR("E3152", "types", "#error_code enum '%s' cannot also be #flags; ErrorCode is numbered by global slot, not by power-of-2 bit position") \
    GRAY_ERROR("E3153", "types", "'Error' cannot be an array element or map key/value; wrap it in a struct, or store 'err.code' / 'err.msg' instead") \
    GRAY_ERROR("E3154", "safety", "cannot pass the address of stack variable '%s' to a C function; the C side may retain it past the variable's scope. Allocate with new() or take the address of a file-scope variable instead") \
    GRAY_ERROR("E3155", "types", "cannot implicitly narrow %s to %s; use cast(value, %s) to convert explicitly") \
    GRAY_ERROR("E3156", "types", "cannot compare %s with %s") \
    GRAY_ERROR("E3157", "types", "cannot assign nil to '%s'; only Error and pointer types are nullable") \
    GRAY_ERROR("E3158", "types", "cannot pass %s to a C function") \
    GRAY_ERROR("E3159", "types", "type conflict in generic call: '%s' of '%s' is %s, but argument %d is %s") \
    GRAY_ERROR("E3160", "types", "parameter '%s' has no type annotation; omitting the type is only allowed when the default value is an enum member (e.g. %s = MyEnum.VALUE)") \
    GRAY_ERROR("E3161", "types", "'%s()' cannot %s %s") \
    GRAY_ERROR("E3162", "safety", "cannot return 'addr(%s)'; '%s' is a local variable whose memory is freed when this function returns") \
    GRAY_ERROR("E3163", "safety", "'%s' outlives the variable '%s' it points to, whose memory is freed when its scope exits") \
    GRAY_ERROR("E3164", "safety", "'%s' points into arena '%s', which has already been destroyed") \
    GRAY_ERROR("E3165", "safety", "'%s' points into arena '%s', whose memory was released by 'mem.reset()'") \
    GRAY_ERROR("E3166", "safety", "'%s(%s)' called again; '%s' was already destroyed") \
    GRAY_ERROR("E3167", "safety", "cast() cannot reinterpret pointer types ('%s' to '%s'); pointer casts are not supported") \
    GRAY_ERROR("E3168", "types", "a C interop value's type is only known to the C compiler; assign it to a typed variable (e.g. 'mut n i64 = extern.strlen(s)'), or convert it with 'from_c_string()', before using it here") \
    GRAY_ERROR("E3169", "safety", "'%s' escapes this function but points into arena '%s', which is torn down before the pointer can be used") \
    GRAY_ERROR("E3170", "types", "malformed #json field tag '%s' on '%s.%s'; expected exactly `json:\"Name\"`") \
    GRAY_ERROR("E3171", "types", "#json struct '%s' mixes tagged and untagged fields; '%s' %s, but '%s' %s") \
    GRAY_ERROR("E3172", "types", "#json struct '%s' fields '%s' and '%s' both serialize under JSON key '%s'") \
    GRAY_ERROR("E3173", "types", "#json struct '%s' field '%s' has tagged enum type '%s'; tagged enum variants carry payloads with no flat JSON representation") \
    GRAY_ERROR("E3174", "types", "'%s' is not a #json struct (or an array of one); json.%s() requires the #json attribute") \
    GRAY_ERROR("E3175", "types", "default value for field '%s' has wrong type; expected %s, got %s") \
    GRAY_ERROR("E3176", "types", "#flags enum '%s' variant '%s' has value %s; a flag must be a single bit (a power of two)") \
    GRAY_ERROR("E3177", "types", "'fmt.%s': length modifier '%s' in a format directive is not supported; each value is formatted at the width of its type") \
    GRAY_ERROR("E3178", "types", "'fmt.%s': %s has no meaning for the '%%%c' conversion") \
    GRAY_ERROR("E3179", "types", "'fmt.%s': format directive %s %s is larger than 2147483647, the most C's printf can represent") \
    GRAY_ERROR("E3180", "types", "cannot use '%s' on string type") \
    GRAY_ERROR("E3181", "types", "modulo (%) only works on integers, not floats") \
    GRAY_ERROR("E3182", "types", "cannot use nil with operator '%s'") \
    GRAY_ERROR("E3183", "types", "'%s' returns %d values but only %d variable(s) provided") \
    GRAY_ERROR("E3184", "types", "cannot return a value from a void function") \
    GRAY_ERROR("E3185", "types", "missing return value; function expects a return value") \
    GRAY_ERROR("E3186", "types", "type '%s' does not support function calls via dot notation") \
    GRAY_ERROR("E3187", "types", "cannot use a void expression as %s; it does not produce a value") \
    GRAY_ERROR("E3188", "types", "function expects %d return value(s), got %d") \
    GRAY_ERROR("E3189", "types", "#strict when is not exhaustive; missing value '%s'") \
    GRAY_ERROR("E3190", "types", "#strict when on a non-enum type requires a default branch to be exhaustive") \
    GRAY_ERROR("E3191", "types", "Error has no field '%s'") \
    GRAY_ERROR("E3192", "types", "cannot modify value through a pointer; the pointee is a const-declared variable") \
    GRAY_ERROR("E3193", "types", "cannot pass a pointer to a const-declared variable to parameter '%s' of '%s'") \
    GRAY_ERROR("E3194", "types", "array size must be greater than zero; got %ld") \
    GRAY_ERROR("E3195", "types", "type mismatch: cannot compare map[%s:%s] with map[%s:%s]") \
    GRAY_ERROR("E3196", "types", "cannot infer type from 'nil'") \
    GRAY_ERROR("E3197", "types", "cannot pass '%s' as a C callback; its %s parameter has no C-compatible layout, but C callback APIs require 'void *', which Grayscale cannot express") \
    GRAY_ERROR("E3198", "types", "cannot pass '%s' as a C callback; its %s return type has no C-compatible layout, but the C API's function-pointer type declares a scalar return, which Grayscale cannot express") \
    GRAY_ERROR("E3199", "types", "argument %d of '%s' does not match its generic parameter type '%s' (got %s)") \
    GRAY_ERROR("E3200", "types", "type conflict in generic call: '%s' of struct function '%s' is %s, but argument %d is %s") \
    GRAY_ERROR("E3201", "types", "%s by zero; the divisor is always zero") \
    GRAY_ERROR("E3202", "types", "cannot interpolate %s") \
    GRAY_ERROR("E3203", "types", "%s index cannot be negative") \
    GRAY_ERROR("E3204", "types", "'for %s in ...' only supports a range; use 'for_each %s in ...' to iterate over a collection") \
    GRAY_ERROR("E3205", "types", "a range can only be iterated with 'for', checked with 'in' or 'not_in', matched with 'is', or stored in a variable") \
    GRAY_ERROR("E3206", "types", "range step cannot be zero") \
    GRAY_ERROR("E3207", "types", "'or_default' has %d fallback value(s) but the call returns %d value(s) besides the Error; give one fallback per value") \
    GRAY_ERROR("E3208", "types", "'or_default' fallback of type '%s' does not match the call's '%s' value") \
    GRAY_ERROR("E3209", "types", "'%s.%s()' is not available on a %s enum; it is only generated for plain enums") \
    GRAY_ERROR("E3210", "types", "json.parse() needs a declared target type; use it as the initializer of a typed declaration or as a return value") \
    GRAY_ERROR("E3211", "types", "'%s' requires a function that returns (T, Error); the operand is not a function call") \
    GRAY_ERROR("E3212", "types", "'%s' only works on bool; got '%s'") \
    GRAY_ERROR("E3213", "types", "enum '%s': variant '%s' takes the value after the largest i64, which does not fit in i64") \
    GRAY_ERROR("E3214", "types", "-define:%s: '%s' is not a valid %s value") \
    GRAY_ERROR("E3215", "types", "'distinct alias %s' must target a primitive type (an integer, f32, f64, bool, char, or string), not '%s'") \
    GRAY_ERROR("E3216", "safety", "cannot pass a string to '%s'; the C function keeps the pointer past the string's scope. Pass to_c_string(...) instead") \
    GRAY_ERROR("E3217", "types", "'%s' nests types more than %d levels deep") \
    GRAY_ERROR("E3218", "types", "variable '%s' needs a type or a value") \
    GRAY_ERROR("E3219", "types", "member '%s' of '%s' is read-only") \
    GRAY_ERROR("E3220", "types", "expression has no effect")

/* --- E4xxx: Name Problems (References) --- */
#define GRAY_REFERENCE_ERRORS \
    GRAY_ERROR("E4001", "names", "undefined variable '%s'") \
    GRAY_ERROR("E4002", "names", "undefined function '%s'") \
    GRAY_ERROR("E4003", "names", "variable '%s' already declared in this scope (line %d)") \
    GRAY_ERROR("E4004", "names", "function '%s' already declared") \
    GRAY_ERROR("E4005", "names", "module '%s' has no function named '%s'") \
    GRAY_ERROR("E4006", "names", "name '%s' uses reserved prefix ('gray_', '_gray_', 'Gray'); these are reserved for the compiler") \
    GRAY_ERROR("E4007", "names", "a type named '%s' is already declared") \
    GRAY_ERROR("E4008", "names", "'main()' cannot have parameters or a return type; it must be declared as 'do main() { }'") \
    GRAY_ERROR("E4012", "names", "variable '%s' shadows a type definition with the same name") \
    GRAY_ERROR("E4013", "names", "variable '%s' shadows a function with the same name") \
    GRAY_ERROR("E4014", "names", "variable '%s' shadows an imported module with the same name") \
    GRAY_ERROR("E4015", "names", "'%s' is private and cannot be accessed from outside its file") \
    GRAY_ERROR("E4016", "names", "undefined type '%s'; check the spelling or import the module that defines it") \
    GRAY_ERROR("E4017", "names", "function '%s.%s' is private and cannot be called from outside the struct") \
    GRAY_ERROR("E4018", "names", "struct '%s' has no function named '%s'") \
    GRAY_ERROR("E4019", "names", "cannot take a function reference to '%s'; %s functions are not first-class values") \
    GRAY_ERROR("E4020", "names", "type alias '%s' is already declared") \
    GRAY_ERROR("E4021", "names", "type alias '%s' is private and cannot be accessed from outside its file") \
    GRAY_ERROR("E4022", "names", "struct function '%s.%s' conflicts with the top-level function '%s'; a bare call inside the struct resolves to the top-level one, so rename one of them") \
    GRAY_ERROR("E4023", "names", "module '%s' has no function named '%s'") \
    GRAY_ERROR("E4024", "names", "module '%s' has no member named '%s'") \
    GRAY_ERROR("E4025", "names", "public alias '%s' cannot target private type '%s'; the alias would re-export it, so mark the alias 'private' or make the type public") \
    GRAY_ERROR("E4026", "names", "'main' is reserved for the program entry point; it can only name a top-level 'do main()' function") \
    GRAY_ERROR("E4027", "names", "a reserved keyword cannot be used as a name") \
    GRAY_ERROR("E4028", "names", "a built-in name cannot be used as a user-defined name") \
    GRAY_ERROR("E4029", "names", "'private' cannot be used inside a function; it only applies to top-level declarations") \
    GRAY_ERROR("E4030", "names", "variable '%s' shadows the C function 'extern.%s' called here; rename the variable") \
    GRAY_ERROR("E4031", "names", "'%s' is provided by more than one module in scope ('%s' and '%s'); call it qualified, e.g. '%s.%s'") \
    GRAY_ERROR("E4032", "names", "cannot take a function reference to '%s'; it has a 'generic' parameter, which can only be resolved by calling it directly with its type arguments") \
    GRAY_ERROR("E4033", "names", "module '%s' is not imported") \
    GRAY_ERROR("E4034", "names", "C interop requires a C header import") \
    GRAY_ERROR("E4035", "names", "program has no main() function; every program needs 'do main() { }'") \
    GRAY_ERROR("E4036", "names", "function '%s' conflicts with a type of the same name") \
    GRAY_ERROR("E4037", "names", "'%s.%s()' expects a type name as argument %d") \
    GRAY_ERROR("E4038", "names", "cannot take a function reference to '%s.%s'; stdlib functions are not first-class values") \
    GRAY_ERROR("E4039", "names", "generic parameter '%s' is used in the type of parameter '%s' before it is declared; declare it earlier in the parameter list") \
    GRAY_ERROR("E4040", "names", "-define: names '%s', but the program declares no such constant") \
    GRAY_ERROR("E4041", "names", "'%s' is not a known statement; did you mean '%s'?") \
    GRAY_ERROR("E4042", "names", "loop label '%s' is already used by an enclosing loop") \
    GRAY_ERROR("E4043", "names", "no enclosing loop is labeled '%s'") \
    GRAY_ERROR("E4044", "names", "'%s' is already declared as %s at %s:%d")

/* --- E5xxx: Usage Problems --- */
#define GRAY_USAGE_ERRORS \
    GRAY_ERROR("E5007", "usage", "cannot modify immutable %s '%s'; declare with 'mut' to allow modification") \
    GRAY_ERROR("E5008", "arguments", "'%s()' expects %s argument(s), got %d") \
    GRAY_ERROR("E5009", "arguments", "invalid base %lld for 'strconv.%s'; base must be between 2 and 36") \
    GRAY_ERROR("E5011", "usage", "return value of '%s' is not used; assign it to a variable or use '_' to discard") \
    GRAY_ERROR("E5012", "usage", "the throwaway '_' is only meaningful when discarding the result of a function call; the right-hand side has no return value to discard") \
    GRAY_ERROR("E5013", "usage", "function calls are not allowed in file-scope initializers; move this declaration into a function body") \
    GRAY_ERROR("E5014", "usage", "'here()' takes no arguments; the call site's file, line, and column are substituted at compile time") \
    GRAY_ERROR("E5015", "usage", "++ and -- require a variable; you cannot increment a literal or expression") \
    GRAY_ERROR("E5016", "naming", "'%s' is a builtin function and cannot be used as %s name") \
    GRAY_ERROR("E5017", "usage", "'embed()' argument must be a string literal file path, not an expression") \
    GRAY_ERROR("E5018", "usage", "'embed()' cannot open '%s': file not found or unreadable") \
    GRAY_ERROR("E5023", "usage", "cannot use '%s' on type '%s'; only integer types support increment/decrement") \
    GRAY_ERROR("E5025", "usage", "cannot assign to this expression; left side of '=' must be a variable, field, or index") \
    GRAY_ERROR("E5026", "arguments", "argument %d of '%s': expected %s, got %s") \
    GRAY_ERROR("E5027", "usage", "'embed()' path must not escape the source file's directory tree") \
    GRAY_ERROR("E5028", "usage", "cannot pass a func reference to '%s()'; func references are not printable values") \
    GRAY_ERROR("E5029", "usage", "'copy()' cannot be used on a func reference; func references are compile-time aliases, not copyable values") \
    GRAY_ERROR("E5030", "usage", "cannot call the return value of '%s' directly; func references must be created with '()func_name' or 'ref(func_name)' before calling") \
    GRAY_ERROR("E5031", "usage", "unknown parameter name '%s' in call to '%s'") \
    GRAY_ERROR("E5032", "usage", "parameter '%s' is already provided positionally (argument %d) in call to '%s'") \
    GRAY_ERROR("E5033", "usage", "positional argument after named argument in call to '%s'") \
    GRAY_ERROR("E5034", "usage", "named arguments are not supported for builtin function '%s'") \
    GRAY_ERROR("E5035", "naming", "'%s' is a standard library module and cannot be used as %s name") \
    GRAY_ERROR("E5036", "usage", "'%s' is a type, not a function; use 'cast(value, %s)' to convert") \
    GRAY_ERROR("E5037", "usage", "'copy()' cannot be applied to a pointer; dereference first with 'copy(p^)'") \
    GRAY_ERROR("E5038", "usage", "tagged enum '%s' cannot be passed to '%s()'; use when/is to destructure the payload first") \
    GRAY_ERROR("E5039", "usage", "constant expression overflows type '%s'") \
    GRAY_ERROR("E5040", "usage", "constant requires a compile-time value; function calls are evaluated at runtime") \
    GRAY_ERROR("E5042", "usage", "'#discard' attribute is not allowed on void function '%s'; only functions that return a value can use '#discard'") \
    GRAY_ERROR("E5043", "usage", "'fields()' requires a struct instance, got '%s'") \
    GRAY_ERROR("E5045", "arguments", "'%s.%s' requires %s; got %lld") \
    GRAY_ERROR("E5046", "usage", "'#test' function '%s' must take no parameters and have no return type") \
    GRAY_ERROR("E5047", "usage", "'#test' function '%s' cannot be called directly; it runs only under 'gray test'") \
    GRAY_ERROR("E5049", "arguments", "return type mismatch: expected %s, got %s") \
    GRAY_ERROR("E5050", "arguments", "wrong number of arguments to C function '%s'; the imported header declares %s argument(s), the call passes %d") \
    GRAY_ERROR("E5051", "usage", "cannot call '%s' on '%s'; it is a fixed-size array field and its length cannot change") \
    GRAY_ERROR("E5052", "usage", "unknown C symbol '%s'; no such function, constant, or macro in the imported header(s)") \
    GRAY_ERROR("E5053", "types", "C function '%s' returns '%s', which cannot be used as '%s'") \
    GRAY_ERROR("E5054", "arguments", "argument %d of C function '%s' has type '%s', which C cannot convert to the parameter type '%s' the imported header declares") \
    GRAY_ERROR("E5055", "usage", "named arguments are not supported for C interop calls; pass arguments to 'extern.%s' positionally") \
    GRAY_ERROR("E5056", "arguments", "'math.%s' requires %s; got %g") \
    GRAY_ERROR("E5057", "arguments", "'%s.%s()' arguments must share one number type") \
    GRAY_ERROR("E5058", "arguments", "'%s.is_equal()' does not support %s of type %s") \
    GRAY_ERROR("E5060", "arguments", "'csv.filter_rows()' requires a function reference") \
    GRAY_ERROR("E5061", "arguments", "'csv.filter_rows()' callback must be func([string]) -> bool") \
    GRAY_ERROR("E5062", "arguments", "default value for parameter '%s' has wrong type; expected %s, got %s") \
    GRAY_ERROR("E5063", "arguments", "'to_char()' index %lld is out of bounds") \
    GRAY_ERROR("E5064", "arguments", "cannot call a bare 'func' value; its signature is not known, so pass it to a function with a typed 'func(...) -> T' parameter instead") \
    GRAY_ERROR("E5065", "usage", "'%s' is unsafe; use it inside an 'unsafe' block or an 'unsafe' function") \
    GRAY_ERROR("E5066", "usage", "-define: names '%s', which is not marked #define") \
    GRAY_ERROR("E5067", "arguments", "callback '%s' passed as argument %d of C function '%s' does not match the function pointer type '%s' the imported header declares") \
    GRAY_ERROR("E5068", "arguments", "'%s' wraps integers only; got %s and %s") \
    GRAY_ERROR("E5069", "usage", "'size_of()' requires a type or a value with a known static type") \
    GRAY_ERROR("E5070", "usage", "'copy()' cannot be applied to '%s'; it is a handle to shared state, not a copyable value") \
    GRAY_ERROR("E5071", "arguments", "missing required parameter '%s' in call to '%s'") \
    GRAY_ERROR("E5072", "usage", "enum variant '%s' requires a compile-time constant; '%s' is not a const whose value is known at compile time") \
    GRAY_ERROR("E5073", "usage", "enum variant '%s' must be an integer or string constant") \
    GRAY_ERROR("E5074", "usage", "'threads.spawn_arg' cannot pass a value of type '%s'; it holds a pointer or a function value that the new thread could not own")

/* --- E6xxx: Import Problems --- */
#define GRAY_IMPORT_ERRORS \
    GRAY_ERROR("E6001", "imports", "unknown module '@%s'") \
    GRAY_ERROR("E6002", "imports", "cannot find file or directory '%s'") \
    GRAY_ERROR("E6003", "imports", "directory '%s' contains no source files") \
    GRAY_ERROR("E6004", "imports", "cannot import own module directory") \
    GRAY_ERROR("E6005", "imports", "cannot import the program's entry point") \
    GRAY_ERROR("E6006", "imports", "module name derived from the import path is not a usable identifier") \
    GRAY_ERROR("E6007", "imports", "standard library imports cannot be aliased") \
    GRAY_ERROR("E6008", "imports", "cannot assign to '%s.%s'; a module %s is read-only from outside the module that declares it") \
    GRAY_ERROR("E6009", "imports", "'%s' and '%s' produce the same compiled name; one of them would be lost") \
    GRAY_ERROR("E6010", "imports", "unknown module '%s'; no import, struct, or variable by that name is in scope") \
    GRAY_ERROR("E6011", "imports", "module '%s' is already imported in this file") \
    GRAY_ERROR("E6012", "imports", "#json struct '%s' requires 'import @json' in the same file") \
    GRAY_ERROR("E6013", "imports", "C interop symbols cannot be brought into scope with 'using'; every C call must stay qualified with 'extern.'") \
    GRAY_ERROR("E6014", "imports", "malformed import statement") \
    GRAY_ERROR("E6015", "imports", "C header '%s' could not be found for the current target") \
    GRAY_ERROR("E6016", "imports", "C header '%s' conflicts with C header '%s': both declare '%s' with incompatible types") \
    GRAY_ERROR("E6017", "imports", "import '%s' matches both a .gray and a .grayscale file; import one by its full file name")

/* --- E7xxx+: Standard Library --- */
#define GRAY_STDLIB_ERRORS \
    GRAY_ERROR("E7014", "stdlib", "cannot convert %s to char; value must be a valid Unicode scalar value (0 to 1114111, excluding the surrogates 55296 to 57343)") \
    GRAY_ERROR("E7015", "stdlib", "'len()' is not supported for type '%s'") \
    GRAY_ERROR("E9002", "stdlib", "'arrays.%s()' requires a numeric array, got array of '%s'") \
    GRAY_ERROR("E9003", "stdlib", "'arrays.%s()' requires a function reference; use '()func_name' to pass a function") \
    GRAY_ERROR("E9004", "stdlib", "'arrays.%s()' callback signature mismatch; %s") \
    GRAY_ERROR("E9005", "stdlib", "invalid range: start (%s) must be %s end (%s)") \
    GRAY_ERROR("E9006", "stdlib", "'arrays.%s()' does not support arrays of '%s'; only primitive and string element types are supported") \
    GRAY_ERROR("E9007", "stdlib", "'arrays.%s()' requires a comparable array (numeric, string, bool, or enum without payloads), got array of '%s'") \
    GRAY_ERROR("E12001", "stdlib", "'maps.%s()' requires a map argument, got an array") \
    GRAY_ERROR("E12006", "stdlib", "duplicate key in map literal") \
    GRAY_ERROR("E12007", "stdlib", "'maps.%s()' does not support maps with '%s' values; only primitive and string value types are supported") \
    GRAY_ERROR("E12008", "stdlib", "'maps.sorted_keys()' requires string, integer, or char keys, got '%s'")

/* --- E8xxx: Bitwise Operators --- */
#define GRAY_BITWISE_ERRORS \
    GRAY_ERROR("E8001", "bitwise", "'%s' can only be used with integers or #flags enums; got '%s' and '%s'") \
    GRAY_ERROR("E8002", "bitwise", "'bit_not' can only be used with integers; got '%s'")

/* --- P0xxx: Runtime Panics --- */
#define GRAY_PANIC_CODES \
    GRAY_PANIC("P0001", "memory",     "cannot allocate from a destroyed arena; mem.destroy() was already called on this arena") \
    GRAY_PANIC("P0002", "memory",     "mem.destroy() called on an arena that was already destroyed; each arena can only be destroyed once") \
    GRAY_PANIC("P0003", "runtime",    "maximum recursion depth exceeded (%d calls deep); your function is calling itself too many times") \
    GRAY_PANIC("P0004", "arithmetic", "addition result is too large; value exceeds the range of i64") \
    GRAY_PANIC("P0005", "arithmetic", "subtraction result is too large; value exceeds the range of i64") \
    GRAY_PANIC("P0006", "arithmetic", "multiplication result is too large; value exceeds the range of i64") \
    GRAY_PANIC("P0007", "arithmetic", "negation result is too large; value exceeds the range of i64") \
    GRAY_PANIC("P0008", "arithmetic", "addition result is too large; value exceeds the range of u64") \
    GRAY_PANIC("P0009", "arithmetic", "subtraction result is negative, but u64 cannot hold negative values") \
    GRAY_PANIC("P0010", "arithmetic", "multiplication result is too large; value exceeds the range of u64") \
    GRAY_PANIC("P0011", "arithmetic", "%s addition result is too large; value exceeds the range of this type") \
    GRAY_PANIC("P0012", "arithmetic", "%s subtraction result is too large; value exceeds the range of this type") \
    GRAY_PANIC("P0013", "arithmetic", "%s multiplication result is too large; value exceeds the range of this type") \
    GRAY_PANIC("P0014", "arithmetic", "%s negation result is too large; value exceeds the range of this type") \
    GRAY_PANIC("P0015", "arithmetic", "%s addition result is too large; value exceeds the range of this unsigned type") \
    GRAY_PANIC("P0016", "arithmetic", "%s subtraction result is negative, but this unsigned type cannot hold negative values") \
    GRAY_PANIC("P0017", "arithmetic", "%s multiplication result is too large; value exceeds the range of this unsigned type") \
    GRAY_PANIC("P0018", "arithmetic", "cast to %s failed; value %lld is outside the valid range (%lld to %lld)") \
    GRAY_PANIC("P0019", "arithmetic", "cast to %s failed; value %lld is outside the valid range (0 to %llu)") \
    GRAY_PANIC("P0020", "arithmetic", "cannot convert f64 to i64; the value is too large, too small, or NaN") \
    GRAY_PANIC("P0021", "arithmetic", "i128 addition result is too large; value exceeds the range of i128") \
    GRAY_PANIC("P0022", "arithmetic", "i128 subtraction result is too large; value exceeds the range of i128") \
    GRAY_PANIC("P0023", "arithmetic", "i128 multiplication result is too large; value exceeds the range of i128") \
    GRAY_PANIC("P0024", "arithmetic", "u128 addition result is too large; value exceeds the range of u128") \
    GRAY_PANIC("P0025", "arithmetic", "u128 subtraction result is negative, but u128 cannot hold negative values") \
    GRAY_PANIC("P0026", "arithmetic", "u128 multiplication result is too large; value exceeds the range of u128") \
    GRAY_PANIC("P0027", "arithmetic", "i256 addition result is too large; value exceeds the range of i256") \
    GRAY_PANIC("P0028", "arithmetic", "i256 subtraction result is too large; value exceeds the range of i256") \
    GRAY_PANIC("P0029", "arithmetic", "i256 multiplication result is too large; value exceeds the range of i256") \
    GRAY_PANIC("P0030", "arithmetic", "u256 addition result is too large; value exceeds the range of u256") \
    GRAY_PANIC("P0031", "arithmetic", "u256 subtraction result is negative, but u256 cannot hold negative values") \
    GRAY_PANIC("P0032", "arithmetic", "u256 multiplication result is too large; value exceeds the range of u256") \
    GRAY_PANIC("P0033", "bounds",     "index out of bounds; tried to access index %lld but the length is %d") \
    GRAY_PANIC("P0034", "iteration",  "cannot modify array during for_each iteration") \
    GRAY_PANIC("P0035", "iteration",  "cannot modify map during for_each iteration") \
    GRAY_PANIC("P0043", "bounds",     "arrays.insert_at: index %lld is out of bounds for an array of length %d") \
    GRAY_PANIC("P0044", "bounds",     "arrays.remove_at: index %lld is out of bounds for an array of length %d") \
    GRAY_PANIC("P0045", "bounds",     "arrays.get_first called on an empty array") \
    GRAY_PANIC("P0046", "bounds",     "arrays.get_last called on an empty array") \
    GRAY_PANIC("P0047", "bounds",     "arrays.remove_first called on an empty array") \
    GRAY_PANIC("P0048", "bounds",     "arrays.remove_last called on an empty array") \
    GRAY_PANIC("P0049", "bounds",     "to_char() index out of bounds; index %lld is negative") \
    GRAY_PANIC("P0050", "bounds",     "to_char() index out of bounds; index %lld but string has %lld characters") \
    GRAY_PANIC("P0051", "crypto",     "crypto.random_hex: length must be non-negative (got %lld)") \
    GRAY_PANIC("P0052", "crypto",     "crypto.random_hex: failed to read from /dev/urandom") \
    GRAY_PANIC("P0054", "strconv",    "strconv.to_i64: invalid base %lld; must be between 2 and 36") \
    GRAY_PANIC("P0055", "strconv",    "strconv.to_i64: cannot convert '%s' to i64 (base %lld)") \
    GRAY_PANIC("P0056", "strconv",    "strconv.to_u64: invalid base %lld; must be between 2 and 36") \
    GRAY_PANIC("P0057", "strconv",    "strconv.to_u64: cannot convert '%s' to u64 (base %lld)") \
    GRAY_PANIC("P0058", "strconv",    "strconv.to_u64: cannot convert '%s' to u64; value is negative") \
    GRAY_PANIC("P0059", "strconv",    "strconv.to_f64: cannot convert '%s' to f64") \
    GRAY_PANIC("P0061", "memory",     "mem.arena() size %lld bytes exceeds the maximum allowed size of 1 GB") \
    GRAY_PANIC("P0062", "random",     "random.sample() count %lld exceeds array length %d") \
    GRAY_PANIC("P0063", "random",     "random.sample() count cannot be negative (%lld)") \
    GRAY_PANIC("P0064", "math",       "math.sqrt() requires a non-negative number, got %g") \
    GRAY_PANIC("P0065", "math",       "math.log() requires a positive number, got %g") \
    GRAY_PANIC("P0066", "math",       "math.log2() requires a positive number, got %g") \
    GRAY_PANIC("P0067", "math",       "math.log10() requires a positive number, got %g") \
    GRAY_PANIC("P0068", "math",       "math.asin() requires value in [-1, 1], got %g") \
    GRAY_PANIC("P0069", "math",       "math.acos() requires value in [-1, 1], got %g") \
    GRAY_PANIC("P0070", "math",       "math.factorial() requires a non-negative integer, got %lld") \
    GRAY_PANIC("P0071", "strings",    "strings.replace() result exceeds maximum string length") \
    GRAY_PANIC("P0072", "strings",    "strings.repeat() count cannot be negative (%lld)") \
    GRAY_PANIC("P0073", "strings",    "strings.repeat() result exceeds maximum string length") \
    GRAY_PANIC("P0074", "uuid",       "uuid.parse: invalid UUID string") \
    GRAY_PANIC("P0075", "runtime",    "assertion failed") \
    GRAY_PANIC("P0076", "runtime",    "panic") \
    GRAY_PANIC("P0078", "arithmetic", "division by zero") \
    GRAY_PANIC("P0079", "arithmetic", "%s result is too large; value exceeds the range of this type") \
    GRAY_PANIC("P0080", "runtime",    "nil pointer dereference") \
    GRAY_PANIC("P0081", "runtime",    "key not found in map") \
    GRAY_PANIC("P0082", "bounds",     "string index %lld out of bounds (length %d)") \
    GRAY_PANIC("P0083", "runtime",    "sleep duration cannot be negative (%lld)") \
    GRAY_PANIC("P0084", "runtime",    "cannot convert '%s' to i64") \
    GRAY_PANIC("P0085", "runtime",    "cannot convert '%s' to f64") \
    GRAY_PANIC("P0088", "io",         "io.append_file() cannot append to a directory") \
    GRAY_PANIC("P0089", "io",         "io.copy_file() cannot copy a directory; use io.walk() to enumerate files and copy them individually") \
    GRAY_PANIC("P0090", "runtime",    "range step cannot be zero") \
    GRAY_PANIC("P0091", "arithmetic", "cannot convert f64 to u64; the value is negative, too large, or NaN") \
    GRAY_PANIC("P0092", "arithmetic", "shift amount %lld is out of range; must be in [0, %d] for this operand type") \
    GRAY_PANIC("P0093", "arithmetic", "cast from i128 failed; value is outside the representable range of i64") \
    GRAY_PANIC("P0094", "arithmetic", "cast from i128 failed; value is negative or outside the representable range of u64") \
    GRAY_PANIC("P0095", "arithmetic", "cast from u128 failed; value exceeds the representable range of i64") \
    GRAY_PANIC("P0096", "arithmetic", "cast from u128 failed; value exceeds the representable range of u64") \
    GRAY_PANIC("P0097", "arithmetic", "cast from i256 failed; value is outside the representable range of i64") \
    GRAY_PANIC("P0098", "arithmetic", "cast from i256 failed; value is negative or outside the representable range of u64") \
    GRAY_PANIC("P0099", "arithmetic", "cast from u256 failed; value exceeds the representable range of i64") \
    GRAY_PANIC("P0100", "arithmetic", "cast from u256 failed; value exceeds the representable range of u64") \
    GRAY_PANIC("P0101", "server",     "server.cors: origin contains CR or LF — HTTP header injection is not allowed") \
    GRAY_PANIC("P0102", "arithmetic", "invalid digit in integer literal") \
    GRAY_PANIC("P0103", "io",         "file path contains an embedded null byte") \
    GRAY_PANIC("P0104", "memory",     "arena memory limit exceeded: attempted to grow beyond the maximum of %zu bytes") \
    GRAY_PANIC("P0106", "math",       "math.next_power_of_two() result is too large for i64, got %lld") \
    GRAY_PANIC("P0107", "arithmetic", "cast to %s failed; value %lld does not match any variant of %s") \
    GRAY_PANIC("P0108", "threads",    "threads.spawn: failed to create OS thread (%s); the process thread limit was likely reached") \
    GRAY_PANIC("P0109", "threads",    "threads.spawn: out of memory allocating thread state") \
    GRAY_PANIC("P0110", "strconv",    "strconv.format_i64: invalid base %lld; must be between 2 and 36") \
    GRAY_PANIC("P0111", "strconv",    "strconv.format_u64: invalid base %lld; must be between 2 and 36") \
    GRAY_PANIC("P0113", "bounds",     "binary.%s: byte array has the wrong length to decode; need %d bytes but have %d") \
    GRAY_PANIC("P0115", "runtime",    "read of '%s' on a nil Error; check the error is non-nil before reading its fields") \
    GRAY_PANIC("P0116", "strings",    "string builder size exceeds maximum string length") \
    GRAY_PANIC("P0117", "memory",     "dereferenced a pointer into an arena that has been destroyed or reset") \
    GRAY_PANIC("P0118", "runtime",    "call through a nil function value") \
    GRAY_PANIC("P0119", "strings",    "strings.truncate: max is smaller than the ellipsis length") \
    GRAY_PANIC("P0120", "bounds",     "arrays.swap: index out of bounds for an array of length %d") \
    GRAY_PANIC("P0121", "arrays",     "arrays.average called on an empty array") \
    GRAY_PANIC("P0122", "math",       "math.remap: input range is empty (in_lo == in_hi)") \
    GRAY_PANIC("P0123", "random",     "random.rand_string: alphabet is empty but length is greater than 0") \
    GRAY_PANIC("P0124", "io",         "io.read_stdin_all: input exceeds maximum string length") \
    GRAY_PANIC("P0125", "csv",        "csv: referenced a column that is not in the header") \
    GRAY_PANIC("P0126", "crypto",     "crypto.totp: digits must be between 1 and 9") \
    GRAY_PANIC("P0128", "time",       "time.days_in_month: month must be between 1 and 12") \
    GRAY_PANIC("P0129", "runtime",    "cannot convert '%s' to enum %s") \
    GRAY_PANIC("P0130", "runtime",    "array capacity overflow") \
    GRAY_PANIC("P0131", "bounds",     "fixed-size array field needs exactly %d elements, but the assigned array has %d") \
    GRAY_PANIC("P0132", "server",     "server: response header contains CR or LF — HTTP header injection is not allowed") \
    GRAY_PANIC("P0133", "random",     "random.choice called on an empty array") \
    GRAY_PANIC("P0134", "random",     "random.rand_i64, rand_f64 or rand_char called with an empty range; min must be less than max") \
    GRAY_PANIC("P0135", "json",       "json.parse: field '%s' expects %s, but the JSON value is %s") \
    GRAY_PANIC("P0136", "runtime",    "cannot convert '%s' to %s; value is outside its range") \
    GRAY_PANIC("P0137", "arithmetic", "cannot convert a float to %s; the value is out of range, or NaN") \
    GRAY_PANIC("P0138", "arithmetic", "cast from %s to %s failed; the value is outside the range of %s") \
    GRAY_PANIC("P0139", "os",         "environment variable name or value contains an embedded null byte") \
    GRAY_PANIC("P0140", "time",       "time: timestamp %lld is outside the range of dates that can be broken into parts") \
    GRAY_PANIC("P0141", "os",         "os.exec: the command or an argument contains an embedded null byte") \
    GRAY_PANIC("P0142", "json",       "json: a non-finite floating-point value (inf or nan) cannot be written as JSON") \
    GRAY_PANIC("P0144", "sqlite",     "sqlite: a database path or SQL statement contains an embedded null byte") \
    GRAY_PANIC("P0145", "time",       "time: a format, layout or text contains an embedded null byte") \
    GRAY_PANIC("P0146", "regex",      "regex: a pattern or text contains an embedded null byte") \
    GRAY_PANIC("P0147", "arithmetic", "cast to %s failed; value '%.*s' does not match any variant of %s") \
    GRAY_PANIC("P0148", "csv",        "csv: malformed quoting in row %d") \
    GRAY_PANIC("P0149", "json",       "json.parse: input is not valid JSON") \
    GRAY_PANIC("P0150", "json",       "json.parse: the JSON value is not %s") \
    GRAY_PANIC("P0151", "json",       "json.parse: duplicate key '%.*s'") \
    GRAY_PANIC("P0152", "random",     "random.rand_bytes called with a negative length") \
    GRAY_PANIC("P0153", "random",     "random.roll_dice called with a count or sides less than 1") \
    GRAY_PANIC("P0154", "os",         "os.cpu_usage called with an interval_ms less than 1") \
    GRAY_PANIC("P0155", "runtime",    "len() of a range exceeds the largest i64") \
    GRAY_PANIC("P0156", "random",     "random.roll_dice total exceeds the largest i64") \
    GRAY_PANIC("P0157", "time",       "time function result exceeds the range of i64") \
    GRAY_PANIC("P0158", "random",     "random.rand_char range holds only surrogate codepoints") \
    GRAY_PANIC("P0159", "channels",   "channels.open capacity is too large to allocate a buffer") \
    GRAY_PANIC("P0160", "channels",   "channels.open: out of memory allocating the channel") \
    GRAY_PANIC("P0161", "atomic",     "atomic.spinlock: out of memory allocating the lock") \
    GRAY_PANIC("P0162", "fmt",        "fmt.f64_to_fixed called with a negative decimals count") \
    GRAY_PANIC("P0163", "fmt",        "fmt.f64_to_fixed result exceeds maximum string length") \
    GRAY_PANIC("P0164", "functions",  "function reference signature mismatch: expected %s, got %s") \
    GRAY_PANIC("P0165", "net",        "net: a host contains an embedded null byte") \
    GRAY_PANIC("P0166", "net",        "net: a host is longer than the maximum hostname length") \
    GRAY_PANIC("P0167", "strings",    "formatted result exceeds maximum string length") \
    GRAY_PANIC("P0168", "sync",       "sync.%s on a mutex that was never created with sync.mutex() or was already destroyed") \
    GRAY_PANIC("P0169", "channels",   "channels.%s on a channel that was never created with channels.open()") \
    GRAY_PANIC("P0170", "threads",    "threads.%s on a thread handle that was never returned by threads.spawn() or was already joined or detached") \
    GRAY_PANIC("P0171", "mem",        "mem.%s on an arena that was never created with mem.arena() or was already destroyed") \
    GRAY_PANIC("P0172", "channels",   "channels.send on a closed channel") \
    GRAY_PANIC("P0173", "channels",   "channels.open capacity %lld is below 1") \
    GRAY_PANIC("P0174", "regex",      "regex: the pattern needs more nesting or work than the matcher allows") \
    GRAY_PANIC("P0175", "os",         "environment variable name is empty or contains '='") \
    GRAY_PANIC("P0176", "sync",       "sync.mutex: out of memory allocating the mutex") \
    GRAY_PANIC("P0177", "path",       "path: out of memory building a path") \
    GRAY_PANIC("P0178", "server",     "server: out of memory allocating router storage") \
    GRAY_PANIC("P0179", "net",        "net: out of memory buffering received data") \
    GRAY_PANIC("P0180", "sqlite",     "sqlite.open: out of memory allocating the database handle") \
    GRAY_PANIC("P0181", "runtime",    "stack overflow (%d calls deep); the thread has no stack left for another call") \
    GRAY_PANIC("P0182", "net",        "net: out of memory tracking sockets") \
    GRAY_PANIC("P0183", "server",     "server.listen: cannot listen on %.*s:%lld: %s")

/* --- Warnings --- */
#define GRAY_WARNINGS \
    GRAY_WARNING("W1001", "cleanup", "variable '%s' is declared but never used") \
    GRAY_WARNING("W1003", "cleanup", "function '%s' is declared but never called") \
    GRAY_WARNING("W1005", "cleanup", "typed blank identifier; '_' doesn't need a type annotation, use 'mut _ = <expr>' instead") \
    GRAY_WARNING("W1004", "cleanup", "'%s' declared with no value — defaults to %s") \
    GRAY_WARNING("W1002", "cleanup", "module '%s' is imported but never used; remove the import or use the module") \
    GRAY_WARNING("W2002", "safety", "%s '%s' shadows a variable declared on line %d") \
    GRAY_WARNING("W2003", "safety", "unreachable code; this statement will never execute because it comes after a return") \
    GRAY_WARNING("W2007", "safety", "variable '%s' shadows a global constant or variable declared on line %d") \
    GRAY_WARNING("W2008", "safety", "parameter '%s' shadows enum variant '%s.%s'") \
    GRAY_WARNING("W2011", "safety", "named return value '%s' is declared in the signature but no matching variable exists in the function body") \
    GRAY_WARNING("W2012", "safety", "'when' condition is a float; equality checks on floats are imprecise; prefer 'math.abs(x - y) < epsilon'") \
    GRAY_WARNING("W2014", "imports", "intra-directory import already included by directory import") \
    GRAY_WARNING("W2015", "imports", "direct import of a file already covered by a directory import in this file is redundant") \
    GRAY_WARNING("W3003", "safety", "fixed-size array %s initialized with only %d of %d elements; remaining will be zero-valued") \
    GRAY_WARNING("W3005", "safety", "when statement matches on enum values without #strict and no default; exhaustiveness is not checked") \
    GRAY_WARNING("W3006", "safety", "empty default branch in when statement; unmatched values are silently ignored") \
    GRAY_WARNING("W3007", "deprecation", "%s '%s' is deprecated") \
    GRAY_WARNING("W3008", "safety", "value of strings.Builder set directly; use strings.builder_clear and strings.builder_append")

/* Look up the canonical message for a code like "E3050" or "W2001".
 * Returns NULL if the code is unknown. The returned pointer is a
 * string literal and lives for the lifetime of the program. */
const char *gray_error_message(const char *code);

#endif
