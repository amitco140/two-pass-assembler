/**
 * @file text_utils.h
 * @brief Declares shared helpers for parsing assembly source text.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef TEXT_UTILS_H
#define TEXT_UTILS_H

#include <stddef.h>

#define ASSEMBLER_TOKEN_BUFFER_SIZE 64

/** @brief Advance past leading assembly whitespace.
 *  @param text Cursor to advance.
 *  @return First non-whitespace character, or NULL when text is NULL.
 */
char *assembler_skip_spaces(char *text);

/** @brief Remove trailing assembly whitespace in place.
 *  @param text Null-terminated string to trim.
 */
void assembler_trim_right(char *text);

/** @brief Copy the next whitespace-delimited token and advance its cursor.
 *  @param cursor Address of the cursor to advance.
 *  @param token Destination buffer.
 *  @param token_size Size of the destination buffer.
 *  @return Non-zero when a token was found.
 */
int assembler_next_token(char **cursor, char *token, size_t token_size);

#endif
