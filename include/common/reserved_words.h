/**
 * @file reserved_words.h
 * @brief Declares detection of reserved assembler words.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef RESERVED_WORDS_H
#define RESERVED_WORDS_H

/**
 * @brief Checks if a given word is a reserved assembler word (instruction, directive, or keyword).
 * @param word The word to check.
 * @return Non-zero (1) if the word is reserved, zero (0) otherwise.
 */
int is_reserved_word(const char *word);

#endif /* RESERVED_WORDS_H */
