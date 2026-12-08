/**
 * @file symbol_table.h
 * @brief Declares symbol storage, lookup, and attribute management.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef SYMBOL_TABLE_H
#define SYMBOL_TABLE_H

#include <stddef.h>

typedef enum SymbolAttribute {
  SYMBOL_ATTRIBUTE_CODE = 1,
  SYMBOL_ATTRIBUTE_DATA = 2,
  SYMBOL_ATTRIBUTE_EXTERNAL = 4,
  SYMBOL_ATTRIBUTE_ENTRY = 8
} SymbolAttribute;

typedef struct Symbol {
  const char *name;
  long value;
  unsigned int attributes;
} Symbol;

typedef struct SymbolTable {
  Symbol *items;
  size_t count;
  size_t capacity;
} SymbolTable;

/** @brief Initialize an empty symbol table.
 *  @param table Symbol table to initialize.
 */
void symbol_table_init(SymbolTable *table);

/** @brief Release memory owned by a symbol table.
 *  @param table Symbol table to destroy.
 */
void symbol_table_destroy(SymbolTable *table);

/** @brief Find a symbol by name.
 *  @param table Symbol table to search.
 *  @param name Symbol name.
 *  @return Pointer to the symbol, or NULL when not found.
 */
Symbol *symbol_table_find(SymbolTable *table, const char *name);

/** @brief Add or update a symbol entry.
 *  @param table Symbol table to modify.
 *  @param name Symbol name.
 *  @param value Symbol numeric value.
 *  @param attributes Bitmask of SymbolAttribute values.
 *  @return Non-zero on success.
 */
int symbol_table_put(SymbolTable *table, const char *name, long value, unsigned int attributes);

#endif
