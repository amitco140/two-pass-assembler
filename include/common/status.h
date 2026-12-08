/**
 * @file status.h
 * @brief Defines the common status codes returned by assembler modules.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef STATUS_H
#define STATUS_H

/** @brief Result of processing an assembler stage or source file. */
typedef enum AssemblerStatus {
  /** The operation completed successfully. */
  ASSEMBLER_STATUS_OK = 0,

  /** The current file failed, but the program can continue to the next file. */
  ASSEMBLER_STATUS_ERROR = 1,

  /** The whole program must stop, for example when memory allocation fails.
   *  All allocated memory must be freed first.
   */
  ASSEMBLER_STATUS_FATAL = 2
} AssemblerStatus;

#endif
