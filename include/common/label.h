/**
 * @file label.h
 * @brief Declares shared label parsing and validation helpers.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef LABEL_H
#define LABEL_H

#include <stddef.h>

/** @brief Parse a label at the beginning of a source line.
 *  @param cursor Pointer to the current line cursor; advanced past the colon when found.
 *  @param label Destination buffer for the label name.
 *  @param label_size Destination buffer capacity, including its terminator.
 *  @return 1 when a valid colon-delimited label was found, 0 when no label
 *          was found,
 * and -1 when a label was found without required
 *          whitespace after its colon.
 */
int assembler_parse_label(char **cursor, char *label, size_t label_size);

/** @brief Validate an assembler label name.
 *  @param label Candidate label name.
 *  @return Non-zero when the name follows the label grammar and is not reserved.
 */
int assembler_valid_label(const char *label);

#endif
