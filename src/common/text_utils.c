/**
 * @file text_utils.c
 * @brief Implements shared whitespace, token, and line parsing helpers.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "common/text_utils.h"

#include <string.h>

/** @brief Test whether a character is assembly whitespace. */
static int is_assembly_space(char character) {
  return character == ' ' || character == '\t' || character == '\n' || character == '\r';
}

char *assembler_skip_spaces(char *text) {
  if (text == NULL)
    return NULL;

  while (*text != '\0' && is_assembly_space(*text))
    text++;

  return text;
}

void assembler_trim_right(char *text) {
  size_t length;

  if (text == NULL)
    return;

  length = strlen(text);
  while (length > 0 && is_assembly_space(text[length - 1]))
    text[--length] = '\0';
}

int assembler_next_token(char **cursor, char *token, size_t token_size) {
  char *start;
  size_t token_length;
  size_t copy_length;

  if (cursor == NULL || *cursor == NULL || token == NULL || token_size == 0)
    return 0;

  *cursor = assembler_skip_spaces(*cursor);
  if (**cursor == '\0')
    return 0;

  start = *cursor;
  token_length = 0;
  while (start[token_length] != '\0' && !is_assembly_space(start[token_length]))
    token_length++;

  copy_length = token_length;
  if (copy_length >= token_size)
    copy_length = token_size - 1;

  memcpy(token, start, copy_length);
  token[copy_length] = '\0';
  *cursor = start + token_length;
  return 1;
}
