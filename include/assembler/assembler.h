/**
 * @file assembler.h
 * @brief Declares the top-level interface for assembling source files.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include "common/diagnostics.h"
#include "common/status.h"

/** @brief Assemble one input source file.
 *  @param input_path Path to an .as file.
 *  @param diagnostics Diagnostics accumulator for errors.
 *  @return Stage status.
 */
AssemblerStatus assembler_run_file(const char *input_path, Diagnostics *diagnostics);

#endif
