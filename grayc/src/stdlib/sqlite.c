/*
 * sqlite.c — Implementation of the sqlite stdlib module.
 * Provides database open/close, query execution, and row retrieval
 * backed by the embedded SQLite3 amalgamation.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#include "sqlite.h"
#include "../vendor/sqlite3.h"
#include <string.h>
#include <stdio.h>

/* SQLite reads a path or statement up to its first NUL, so an embedded one
 * would silently cut it short: a different file, or only part of the SQL. */
static void sqlite_validate_text(GrayString text) {
    if (memchr(text.data, '\0', (size_t)text.len))
        gray_panic_code("P0144", "sqlite: a database path or SQL statement contains an embedded null byte");
}

GraySqlite *gray_sqlite_open(GrayArena *arena, GrayString path) {
    sqlite_validate_text(path);
    /* A Database handle outlives the function that opens it, so it cannot live in that function's arena. */
    GraySqlite *database = (GraySqlite *)malloc(sizeof(GraySqlite));
    if (!database) gray_panic_code("P0180", "sqlite.open: out of memory allocating the database handle");
    char *path_copy = malloc((size_t)path.len + 1);
    if (!path_copy) gray_panic_code("P0180", "sqlite.open: out of memory allocating the database handle");
    memcpy(path_copy, path.data, (size_t)path.len);
    path_copy[path.len] = '\0';
    database->path = (GrayString){path_copy, path.len};
    sqlite3 *handle = NULL;
    int result_code =sqlite3_open(path.data, &handle);
    if (result_code !=SQLITE_OK) {
        if (handle) sqlite3_close(handle);
        database->handle = NULL;
        return database;
    }
    database->handle = handle;
    return database;
}

void gray_sqlite_close(GraySqlite *database) {
    if (database && database->handle) {
        sqlite3_close((sqlite3 *)database->handle);
        database->handle = NULL;
    }
}

/* Bind all parameters from a [string] array to a prepared statement. */
static int bind_string_parameters(sqlite3_stmt *statement, GrayArray parameters) {
    for (int32_t i = 0; i < parameters.len; i++) {
        GrayString *parameter_string = (GrayString *)((char *)parameters.data + i * parameters.elem_size);
        int result_code = sqlite3_bind_text(statement, i + 1, parameter_string->data, parameter_string->len, SQLITE_STATIC);
        if (result_code != SQLITE_OK) return result_code;
    }
    return SQLITE_OK;
}

/* Skip the whitespace, comments and empty statements that start at text. */
static const char *skip_blank_sql(const char *text) {
    for (;;) {
        if (*text && strchr(" \t\n\f\r;", *text)) {
            text++;
        } else if (text[0] == '-' && text[1] == '-') {
            text += strcspn(text, "\n");
        } else if (text[0] == '/' && text[1] == '*') {
            const char *comment_end = strstr(text + 2, "*/");
            text = comment_end ? comment_end + 2 : text + strlen(text);
        } else {
            return text;
        }
    }
}

/* Report whether anything follows the first statement. This reads the text only:
 * preparing a statement is enough to apply some PRAGMAs. */
static bool sql_has_multiple_statements(GrayArena *arena, GrayString sql_text) {
    char *prefix = gray_arena_alloc(arena, (size_t)sql_text.len + 1);
    memcpy(prefix, sql_text.data, (size_t)sql_text.len);
    prefix[sql_text.len] = '\0';
    char *semicolon = strchr(skip_blank_sql(prefix), ';');
    while (semicolon) {
        char following = semicolon[1];
        semicolon[1] = '\0';
        int complete = sqlite3_complete(prefix);
        semicolon[1] = following;
        if (complete) return *skip_blank_sql(semicolon + 1) != '\0';
        semicolon = strchr(semicolon + 1, ';');
    }
    return false;
}

/* A PRAGMA takes no placeholders, and preparing one can apply it, so one that is
 * given parameters has to be recognized from its text. */
static bool is_pragma_with_parameters(GrayString sql_text, GrayArray parameters) {
    return parameters.len > 0 && sqlite3_strnicmp(skip_blank_sql(sql_text.data), "pragma", 6) == 0;
}

/* Step through a prepared statement and collect all result rows into a GrayArray
 * of GrayMap. Caller is responsible for sqlite3_finalize. */
static GrayArray sqlite_collect_rows(GrayArena *arena, sqlite3_stmt *statement, int *step_code) {
    int column_count = sqlite3_column_count(statement);
    GrayArray rows = gray_array_new(arena, sizeof(GrayMap), 8, GRAY_ELEM_MAP);

    while ((*step_code = sqlite3_step(statement)) == SQLITE_ROW) {
        GrayMap row_map = gray_map_new_kind(arena, sizeof(GrayString), sizeof(GrayString), column_count * 2, GRAY_ELEM_STRING, GRAY_ELEM_STRING);
        for (int i = 0; i < column_count; i++) {
            const char *column_name = sqlite3_column_name(statement, i);
            GrayString key = gray_string_new(arena, column_name, (int32_t)strlen(column_name));

            const char *value_text = (const char *)sqlite3_column_text(statement, i);
            GrayString value;
            if (value_text) {
                value = gray_string_new(arena, value_text, (int32_t)sqlite3_column_bytes(statement, i));
            } else {
                value = gray_string_lit("");
            }
            GRAY_MAP_SET(arena, &row_map, &key, &value);
        }
        GRAY_ARRAY_PUSH(arena, &rows, &row_map);
    }

    return rows;
}

/* _result variants */

GrayResult_sqlite gray_sqlite_open_result(GrayArena *arena, GrayString path) {
    GrayResult_sqlite result;
    result.v0 = gray_sqlite_open(arena, path);
    if (!result.v0->handle) {
        result.v1 = gray_error_new(arena, GRAY_ERR_IoFailure, gray_string_format(arena, "cannot open database '%s'", path.data));
    } else {
        result.v1 = NULL;
    }
    return result;
}

GrayResult_bool gray_sqlite_exec_result(GrayArena *arena, GraySqlite *database, GrayString sql_text) {
    sqlite_validate_text(sql_text);
    GrayResult_bool result;
    if (!database || !database->handle) {
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_format(arena, "database handle is nil"));
        return result;
    }
    char *error_text = NULL;
    int result_code =sqlite3_exec((sqlite3 *)database->handle, sql_text.data, NULL, NULL, &error_text);
    if (result_code !=SQLITE_OK) {
        GrayString message = error_text ? gray_string_format(arena, "exec failed: %s", error_text)
                           : gray_string_format(arena, "exec failed (code %d)", result_code);
        if (error_text) sqlite3_free(error_text);
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_ParseFailure, message);
    } else {
        if (error_text) sqlite3_free(error_text);
        result.v0 = true;
        result.v1 = NULL;
    }
    return result;
}

GrayResult_bool gray_sqlite_exec_params_result(GrayArena *arena, GraySqlite *database, GrayString sql_text, GrayArray parameters) {
    sqlite_validate_text(sql_text);
    GrayResult_bool result;
    if (!database || !database->handle) {
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_format(arena, "database handle is nil"));
        return result;
    }
    if (sql_has_multiple_statements(arena, sql_text)) {
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_lit("exec_params accepts only one SQL statement"));
        return result;
    }
    if (is_pragma_with_parameters(sql_text, parameters)) {
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_lit("exec_params parameter count does not match the placeholder count"));
        return result;
    }
    sqlite3_stmt *statement = NULL;
    int result_code = sqlite3_prepare_v2((sqlite3 *)database->handle, sql_text.data, sql_text.len, &statement, NULL);
    if (result_code != SQLITE_OK || !statement) {
        const char *errmsg = sqlite3_errmsg((sqlite3 *)database->handle);
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_ParseFailure, gray_string_format(arena, "exec_params failed: %s", errmsg ? errmsg : "unknown error"));
        return result;
    }
    if (parameters.len != sqlite3_bind_parameter_count(statement)) {
        sqlite3_finalize(statement);
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_lit("exec_params parameter count does not match the placeholder count"));
        return result;
    }
    result_code = bind_string_parameters(statement, parameters);
    if (result_code != SQLITE_OK) {
        const char *errmsg = sqlite3_errmsg((sqlite3 *)database->handle);
        sqlite3_finalize(statement);
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_format(arena, "exec_params bind failed: %s", errmsg ? errmsg : "unknown error"));
        return result;
    }
    result_code = sqlite3_step(statement);
    sqlite3_finalize(statement);
    if (result_code != SQLITE_DONE) {
        const char *errmsg = sqlite3_errmsg((sqlite3 *)database->handle);
        result.v0 = false;
        result.v1 = gray_error_new(arena, GRAY_ERR_ParseFailure, gray_string_format(arena, "exec_params failed: %s", errmsg ? errmsg : "unknown error"));
    } else {
        result.v0 = true;
        result.v1 = NULL;
    }
    return result;
}

GrayResult_array gray_sqlite_query_result(GrayArena *arena, GraySqlite *database, GrayString sql_text) {
    sqlite_validate_text(sql_text);
    GrayResult_array result;
    if (!database || !database->handle) {
        result.v0 = gray_array_new(arena, sizeof(GrayMap), 0, GRAY_ELEM_MAP);
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_format(arena, "database handle is nil"));
        return result;
    }
    if (sql_has_multiple_statements(arena, sql_text)) {
        result.v0 = gray_array_new(arena, sizeof(GrayMap), 0, GRAY_ELEM_MAP);
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_lit("query accepts only one SQL statement"));
        return result;
    }
    sqlite3_stmt *statement = NULL;
    int result_code = sqlite3_prepare_v2((sqlite3 *)database->handle, sql_text.data, sql_text.len, &statement, NULL);
    if (result_code != SQLITE_OK || !statement) {
        result.v0 = gray_array_new(arena, sizeof(GrayMap), 0, GRAY_ELEM_MAP);
        const char *errmsg = sqlite3_errmsg((sqlite3 *)database->handle);
        result.v1 = gray_error_new(arena, GRAY_ERR_ParseFailure, gray_string_format(arena, "query failed: %s", errmsg ? errmsg : "unknown error"));
        return result;
    }
    int step_code = SQLITE_DONE;
    result.v0 = sqlite_collect_rows(arena, statement, &step_code);
    if (step_code != SQLITE_DONE) {
        const char *errmsg = sqlite3_errmsg((sqlite3 *)database->handle);
        result.v1 = gray_error_new(arena, GRAY_ERR_IoFailure, gray_string_format(arena, "%s failed: %s", "query", errmsg ? errmsg : "unknown error"));
    } else {
        result.v1 = NULL;
    }
    sqlite3_finalize(statement);
    return result;
}

GrayResult_array gray_sqlite_query_params_result(GrayArena *arena, GraySqlite *database, GrayString sql_text, GrayArray parameters) {
    sqlite_validate_text(sql_text);
    GrayResult_array result;
    if (!database || !database->handle) {
        result.v0 = gray_array_new(arena, sizeof(GrayMap), 0, GRAY_ELEM_MAP);
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_format(arena, "database handle is nil"));
        return result;
    }
    if (sql_has_multiple_statements(arena, sql_text)) {
        result.v0 = gray_array_new(arena, sizeof(GrayMap), 0, GRAY_ELEM_MAP);
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_lit("query_params accepts only one SQL statement"));
        return result;
    }
    if (is_pragma_with_parameters(sql_text, parameters)) {
        result.v0 = gray_array_new(arena, sizeof(GrayMap), 0, GRAY_ELEM_MAP);
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_lit("query_params parameter count does not match the placeholder count"));
        return result;
    }
    sqlite3_stmt *statement = NULL;
    int result_code = sqlite3_prepare_v2((sqlite3 *)database->handle, sql_text.data, sql_text.len, &statement, NULL);
    if (result_code != SQLITE_OK || !statement) {
        result.v0 = gray_array_new(arena, sizeof(GrayMap), 0, GRAY_ELEM_MAP);
        const char *errmsg = sqlite3_errmsg((sqlite3 *)database->handle);
        result.v1 = gray_error_new(arena, GRAY_ERR_ParseFailure, gray_string_format(arena, "query_params failed: %s", errmsg ? errmsg : "unknown error"));
        return result;
    }
    if (parameters.len != sqlite3_bind_parameter_count(statement)) {
        sqlite3_finalize(statement);
        result.v0 = gray_array_new(arena, sizeof(GrayMap), 0, GRAY_ELEM_MAP);
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_lit("query_params parameter count does not match the placeholder count"));
        return result;
    }
    result_code = bind_string_parameters(statement, parameters);
    if (result_code != SQLITE_OK) {
        const char *errmsg = sqlite3_errmsg((sqlite3 *)database->handle);
        sqlite3_finalize(statement);
        result.v0 = gray_array_new(arena, sizeof(GrayMap), 0, GRAY_ELEM_MAP);
        result.v1 = gray_error_new(arena, GRAY_ERR_InvalidInput, gray_string_format(arena, "query_params bind failed: %s", errmsg ? errmsg : "unknown error"));
        return result;
    }
    int step_code = SQLITE_DONE;
    result.v0 = sqlite_collect_rows(arena, statement, &step_code);
    if (step_code != SQLITE_DONE) {
        const char *errmsg = sqlite3_errmsg((sqlite3 *)database->handle);
        result.v1 = gray_error_new(arena, GRAY_ERR_IoFailure, gray_string_format(arena, "%s failed: %s", "query_params", errmsg ? errmsg : "unknown error"));
    } else {
        result.v1 = NULL;
    }
    sqlite3_finalize(statement);
    return result;
}

GrayString gray_member_Database_path(GraySqlite *database) {
    return database ? database->path : gray_string_lit("");
}

bool gray_member_Database_is_open(GraySqlite *database) {
    return database && database->handle;
}
