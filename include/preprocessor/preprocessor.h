/**
 * @file preprocessor.h
 * @brief Declares the macro-expansion preprocessor interface.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef PREPROCESSOR_H
#define PREPROCESSOR_H

#include "common/diagnostics.h"
#include "common/status.h"

/** @brief Expand macros from an .as file into an .am file.
 *  @param input_path Path to the source .as file.
 *  @param output_path Path to the generated .am file.
 *  @param diagnostics Diagnostics accumulator for errors.
 *  @return Stage status.
 */
AssemblerStatus preprocessor_expand_file(const char *input_path, const char *output_path,
                                         Diagnostics *diagnostics);

#endif
