/**
 * @file second_pass.h
 * @brief Declares symbol resolution and output generation for the second pass.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef SECOND_PASS_H
#define SECOND_PASS_H

#include "common/diagnostics.h"
#include "common/status.h"
#include "first_pass/first_pass.h"

typedef struct SecondPassOptions {
  const char *object_path;
  const char *entries_path;
  const char *externals_path;
} SecondPassOptions;

/** @brief Resolve labels and write the assembler output files.
 *  @param input_path Path to the
 * expanded .am file.
 *  @param first_pass Result produced by the first pass.
 *  @param options Output file paths.
 *  @param diagnostics Where to report errors.
 *  @return Stage status.
 */
AssemblerStatus second_pass_run_file(const char *input_path, FirstPassResult *first_pass,
                                     const SecondPassOptions *options, Diagnostics *diagnostics);

#endif
