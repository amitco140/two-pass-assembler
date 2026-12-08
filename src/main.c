/**
 * @file main.c
 * @brief Provides the cli for assembling source files.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "assembler/assembler.h"
#include "common/diagnostics.h"
#include "common/status.h"

#include <stdio.h>

int main(int argc, char **argv) {
  Diagnostics diagnostics;
  int index;
  int exit_code;
  AssemblerStatus status;

  if (argc < 2) {
    printf("usage: assembler <file.as> [file.as ...]\n");
    return 0;
  }

  exit_code = 0;

  for (index = 1; index < argc; index++) {
    diagnostics_init(&diagnostics);
    status = assembler_run_file(argv[index], &diagnostics);
    if (status == ASSEMBLER_STATUS_FATAL) {
      return 1; /* Memory allocation failure or other fatal error - stop execution completely. */
    }
    /* If there were any errors on any file, set the exit code to 1. */
    if (status != ASSEMBLER_STATUS_OK || diagnostics_has_errors(&diagnostics)) {
      exit_code = 1;
    }
  }

  return exit_code;
}
