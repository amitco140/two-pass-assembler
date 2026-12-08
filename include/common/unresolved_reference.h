/**
 * @file unresolved_reference.h
 * @brief Declares references recorded in the first pass for later resolution.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef UNRESOLVED_REFERENCE_H
#define UNRESOLVED_REFERENCE_H

typedef enum ReferenceKind { REFERENCE_J_ADDRESS, REFERENCE_BRANCH_OFFSET } ReferenceKind;

typedef struct UnresolvedReference {
  ReferenceKind kind;
  const char *symbol_name;
  long instruction_address;
  long source_line;
} UnresolvedReference;

#endif
