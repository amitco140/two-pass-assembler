/**
 * @file label.c
 * @brief Implements shared label parsing and validation helpers.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "common/label.h"

#include "common/assembler_limits.h"
#include "common/reserved_words.h"

#include <ctype.h>
#include <string.h>

/** @brief Check whitespace relevant to an assembler source line.
 *  @param character Character to test.
 *  @return Non-zero for spaces, tabs, or line endings.
 */
static int is_label_space(char character) {
  return character == ' ' || character == '\t' || character == '\n' || character == '\r';
}

int assembler_parse_label(char **cursor, char *label, size_t label_size) {
  char *start;
  char *end;
  size_t length;

  if (cursor == NULL || *cursor == NULL || label == NULL || label_size == 0) {
    return 0;
  }

  start = *cursor;
  while (*start != '\0' && is_label_space(*start)) {
    start++;
  }
  end = start;
  while (*end != '\0' && !is_label_space(*end) && *end != ':') {
    end++;
  }
  if (*end != ':') {
    *cursor = start;
    label[0] = '\0';
    return 0;
  }

  length = (size_t)(end - start);
  if (length <= ASSEMBLER_MAX_LABEL_LENGTH && length < label_size) {
    memcpy(label, start, length);
    label[length] = '\0';
  } else {
    /* Keep the label marked invalid rather than silently truncating it. */
    label[0] = '\0';
  }
  *cursor = end + 1;
  /* The assignment requires whitespace between a label and its statement. */
  if (end[1] != '\0' && !is_label_space(end[1])) {
    return -1;
  }
  return 1;
}

int assembler_valid_label(const char *label) {
  size_t index;
  size_t length;

  if (label == NULL) {
    return 0;
  }
  length = strlen(label);
  if (length == 0 || length > ASSEMBLER_MAX_LABEL_LENGTH || !isalpha((unsigned char)label[0])) {
    return 0;
  }
  for (index = 1; index < length; index++) {
    if (!isalnum((unsigned char)label[index])) {
      return 0;
    }
  }
  return !is_reserved_word(label);
}
