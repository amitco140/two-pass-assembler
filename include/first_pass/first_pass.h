/**
 * @file first_pass.h
 * @brief Declares first-pass parsing, symbol collection, and partial encoding.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef FIRST_PASS_H
#define FIRST_PASS_H

#include "common/diagnostics.h"
#include "common/memory_image.h"
#include "common/status.h"
#include "common/symbol_table.h"
#include "common/unresolved_reference.h"

typedef struct FirstPassResult {
  SymbolTable symbols;
  MemoryImage code_image;
  MemoryImage data_image;
  UnresolvedReference *unresolved_items;
  unsigned long unresolved_count;
  unsigned long unresolved_capacity;
  int allocation_failed;
  int memory_limit_exceeded; /* Set when the current source line exceeds machine memory. */
  long icf;                  /* Instruction Counter Final value */
  long dcf;                  /* Data Counter Final value */
} FirstPassResult;

/** @brief Initialize a fresh first-pass result container.
 *  @param result Result object to
 * initialize.
 */
void first_pass_result_init(FirstPassResult *result);

/** @brief Release memory owned by a first-pass result container.
 *  @param result Result object to
 * destroy.
 */
void first_pass_result_destroy(FirstPassResult *result);

/** @brief Run the first pass over an expanded .am source file.
 *  @param input_path Path to the expanded .am file.
 *  @param result Output object populated by the first pass; must be
 *                initialized with first_pass_result_init() beforehand.
 *  @param diagnostics Diagnostics accumulator for errors.
 *  @return Stage status.
 */
AssemblerStatus first_pass_run_file(const char *input_path, FirstPassResult *result,
                                    Diagnostics *diagnostics);

#endif
