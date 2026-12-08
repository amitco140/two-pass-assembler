/**
 * @file diagnostics.c
 * @brief Implements formatted error reporting and error counting.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "common/diagnostics.h"

#include <stdio.h>

void diagnostics_init(Diagnostics *diagnostics) {
  if (diagnostics == NULL) {
    return;
  }

  diagnostics->error_count = 0;
}

void diagnostics_report(Diagnostics *diagnostics, const char *file_name, long line_number,
                        const char *message) {
  const char *error_text = "error";
  const char *safe_message = message == NULL ? "(no diagnostic message)" : message;

  if (diagnostics != NULL) {
    diagnostics->error_count++;
  }

  if (file_name != NULL && line_number > 0) {
    printf("%s: line %ld: %s: %s\n", file_name, line_number, error_text, safe_message);
  } else if (file_name != NULL) {
    printf("%s: %s: %s\n", file_name, error_text, safe_message);
  } else {
    printf("%s: %s\n", error_text, safe_message);
  }
}

int diagnostics_has_errors(const Diagnostics *diagnostics) {
  if (diagnostics == NULL) {
    return 0;
  }

  return diagnostics->error_count > 0;
}
