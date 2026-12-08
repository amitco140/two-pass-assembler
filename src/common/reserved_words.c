/**
 * @file reserved_words.c
 * @brief Implements recognition of instructions, directives, and macro keywords.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "common/reserved_words.h"
#include <string.h>
#include <stddef.h>

static const char *const RESERVED_WORDS[] = {
    /* Instructions */
    "add", "sub", "and", "or", "nor", "move", "mvhi", "mvlo", "addi", "subi", "andi", "ori", "nori",
    "bne", "beq", "blt", "bgt", "lb", "sb", "lw", "sw", "lh", "sh", "jmp", "la", "call", "hlt",

    /* Directives */
    "db", "dh", "dw", "asciz", "entry", "extern",

    /* Keywords */
    "mcro", "mcroend"};

#define RESERVED_WORDS_COUNT (sizeof(RESERVED_WORDS) / sizeof(RESERVED_WORDS[0]))

/** @brief Checks if a given word is a reserved assembler word (instruction, directive, or keyword).
 *
 *  Logic:
 *  - Iterates through a static array of predefined assembler instruction names, directives, and
 * keywords.
 *  - Uses strcmp to find an exact match for the given word.
 *
 *  @param word The word to check.
 *  @return Non-zero (1) if the word is reserved, zero (0) otherwise.
 */
int is_reserved_word(const char *word) {
  size_t i;
  if (word == NULL) {
    return 0;
  }
  for (i = 0; i < RESERVED_WORDS_COUNT; i++) {
    if (strcmp(word, RESERVED_WORDS[i]) == 0) {
      return 1;
    }
  }
  return 0;
}
