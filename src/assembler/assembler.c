/**
 * @file assembler.c
 * @brief Orchestrates preprocessing, both assembly passes, and output cleanup.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "assembler/assembler.h"

#include "first_pass/first_pass.h"
#include "preprocessor/preprocessor.h"
#include "second_pass/second_pass.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 *  @brief Checks if the input file path has a .as suffix.
 *  @param input_path The input file path to check.
 *  @return Non-zero if the input path has a .as suffix, zero otherwise.
 */
static int has_source_suffix(const char *input_path) {
  size_t length;

  if (input_path == NULL) {
    return 0;
  }

  length = strlen(input_path);
  return length >= 3 && strcmp(input_path + length - 3, ".as") == 0;
}

/**
 * @brief Constructs an output file path by replacing the .as suffix with a new suffix.
 * @param input_path The input file path with a .as suffix.
 * @param suffix The new suffix to replace .as with (e.g., ".am", ".ob").
 * @return A newly allocated string containing the output path, or NULL on failure.
 *         The caller is responsible for freeing the returned string.
 */
static char *make_output_path(const char *input_path, const char *suffix) {
  size_t input_length;
  size_t suffix_length;
  size_t base_length;
  char *output_path;

  if (input_path == NULL || suffix == NULL) {
    return NULL;
  }

  input_length = strlen(input_path);
  suffix_length = strlen(suffix);
  base_length = input_length - 3;
  output_path = (char *)malloc(base_length + suffix_length + 1);
  if (output_path == NULL) {
    return NULL;
  }

  memcpy(output_path, input_path, base_length);
  strcpy(output_path + base_length, suffix);
  return output_path;
}

/**
 * @brief Removes output files generated during the assembly process.
 * @param source_path The path to the expanded source file.
 * @param object_path The path to the object file.
 * @param entries_path The path to the entries file.
 * @param externals_path The path to the externals file.
 */
static void remove_output_files(const char *source_path, const char *object_path,
                                const char *entries_path, const char *externals_path) {
  if (source_path != NULL) {
    remove(source_path);
  }
  if (object_path != NULL) {
    remove(object_path);
  }
  if (entries_path != NULL) {
    remove(entries_path);
  }
  if (externals_path != NULL) {
    remove(externals_path);
  }
}

AssemblerStatus assembler_run_file(const char *input_path, Diagnostics *diagnostics) {
  AssemblerStatus status;
  FirstPassResult first_pass;
  SecondPassOptions options;
  char *expanded_path;
  char *object_path;
  char *entries_path;
  char *externals_path;

  if (diagnostics == NULL) {
    return ASSEMBLER_STATUS_ERROR;
  }

  if (!has_source_suffix(input_path)) {
    diagnostics_report(diagnostics, input_path, 0, "input file must have .as suffix");
    return ASSEMBLER_STATUS_ERROR;
  }

  expanded_path = make_output_path(input_path, ".am");
  object_path = make_output_path(input_path, ".ob");
  entries_path = make_output_path(input_path, ".ent");
  externals_path = make_output_path(input_path, ".ext");
  if (expanded_path == NULL || object_path == NULL || entries_path == NULL ||
      externals_path == NULL) {
    diagnostics_report(diagnostics, input_path, 0, "out of memory while building output paths");
    free(expanded_path);
    free(object_path);
    free(entries_path);
    free(externals_path);
    return ASSEMBLER_STATUS_FATAL;
  }

  /* Remove stale artifacts before starting a new assembly attempt. */
  remove_output_files(expanded_path, object_path, entries_path, externals_path);

  status = preprocessor_expand_file(input_path, expanded_path, diagnostics);
  if (status != ASSEMBLER_STATUS_OK || diagnostics_has_errors(diagnostics)) {
    remove_output_files(expanded_path, object_path, entries_path, externals_path);
    free(expanded_path);
    free(object_path);
    free(entries_path);
    free(externals_path);
    return status == ASSEMBLER_STATUS_FATAL ? ASSEMBLER_STATUS_FATAL : ASSEMBLER_STATUS_ERROR;
  }

  first_pass_result_init(&first_pass);
  status = first_pass_run_file(expanded_path, &first_pass, diagnostics);
  if (status != ASSEMBLER_STATUS_OK || diagnostics_has_errors(diagnostics)) {
    first_pass_result_destroy(&first_pass);
    remove_output_files(expanded_path, object_path, entries_path, externals_path);
    free(expanded_path);
    free(object_path);
    free(entries_path);
    free(externals_path);
    return status == ASSEMBLER_STATUS_FATAL ? ASSEMBLER_STATUS_FATAL : ASSEMBLER_STATUS_ERROR;
  }

  options.object_path = object_path;
  options.entries_path = entries_path;
  options.externals_path = externals_path;
  status = second_pass_run_file(expanded_path, &first_pass, &options, diagnostics);

  first_pass_result_destroy(&first_pass);
  if (status != ASSEMBLER_STATUS_OK || diagnostics_has_errors(diagnostics)) {
    remove_output_files(expanded_path, object_path, entries_path, externals_path);
    if (status != ASSEMBLER_STATUS_FATAL) {
      status = ASSEMBLER_STATUS_ERROR;
    }
  }

  free(expanded_path);
  free(object_path);
  free(entries_path);
  free(externals_path);
  return status;
}
