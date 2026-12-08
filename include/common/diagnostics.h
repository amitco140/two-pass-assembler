/**
 * @file diagnostics.h
 * @brief Declares shared diagnostic reporting and error-count tracking.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

typedef struct Diagnostics {
  unsigned long error_count;
} Diagnostics;

/** @brief Initialize an empty diagnostics accumulator.
 *  @param diagnostics Diagnostics object to initialize.
 */
void diagnostics_init(Diagnostics *diagnostics);

/** @brief Record and print a diagnostic message.
 *  @param diagnostics Diagnostics object to update.
 *  @param file_name Source file name, or NULL when not tied to a file.
 *  @param line_number One-based line number, or 0 when not tied to a line.
 *  @param message Human-readable diagnostic message.
 */
void diagnostics_report(Diagnostics *diagnostics, const char *file_name, long line_number,
                        const char *message);

/** @brief Return whether any errors have been reported.
 *  @param diagnostics Diagnostics object to inspect.
 *  @return Non-zero when at least one error exists.
 */
int diagnostics_has_errors(const Diagnostics *diagnostics);

#endif
