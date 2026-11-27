/*
 * constants.h — Shared numeric constants referenced across multiple
 * compiler stages, including diagnostic buffer sizes and time conversions.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_CONSTANTS_H
#define GRAY_CONSTANTS_H

/* --- Buffer sizes --- */
#define MAX_IDENTIFIER_LENGTH 255
/* Room for a name built from identifiers: a module, a struct and a function
 * name joined, with the prefix the generated C puts in front of them. A type
 * spelling nests without bound and must not be built in a fixed buffer. */
#define NAME_BUFFER_SIZE             (4 * (MAX_IDENTIFIER_LENGTH + 1))
#define MESSAGE_BUFFER_SIZE          NAME_BUFFER_SIZE
/* Structs, tagged enums, arrays and maps held inside one another. */
#define MAX_TYPE_NESTING             64
#define MESSAGE_BUFFER_LARGE_SIZE    (2 * NAME_BUFFER_SIZE)
#define SOURCE_LINE_MAX              2048
#define TYPE_NAME_MAX                NAME_BUFFER_SIZE
#define IDENTIFIER_BUFFER_SIZE       NAME_BUFFER_SIZE

/* --- Time unit conversions --- */
#define NANOSECONDS_PER_SECOND              1000000000LL
#define NANOSECONDS_PER_MILLISECOND               1000000LL
#define MILLISECONDS_PER_SECOND              1000LL

#endif
