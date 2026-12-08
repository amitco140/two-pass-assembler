/**
 * @file symbol_table.c
 * @brief Implements symbol insertion, lookup, relocation, and attribute updates.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "common/symbol_table.h"

#include <stdlib.h>
#include <string.h>

static char *symbol_table_strdup(const char *value) {
  char *copy;
  size_t length;

  if (value == NULL) {
    return NULL;
  }

  length = strlen(value);
  copy = (char *)malloc(length + 1);
  if (copy == NULL) {
    return NULL;
  }

  memcpy(copy, value, length + 1);
  return copy;
}

void symbol_table_init(SymbolTable *table) {
  if (table == NULL) {
    return;
  }

  table->items = NULL;
  table->count = 0;
  table->capacity = 0;
}

void symbol_table_destroy(SymbolTable *table) {
  size_t index;

  if (table == NULL) {
    return;
  }

  for (index = 0; index < table->count; index++) {
    free((char *)table->items[index].name);
  }

  free(table->items);
  table->items = NULL;
  table->count = 0;
  table->capacity = 0;
}

Symbol *symbol_table_find(SymbolTable *table, const char *name) {
  size_t index;

  if (table == NULL || name == NULL) {
    return NULL;
  }

  for (index = 0; index < table->count; index++) {
    if (strcmp(table->items[index].name, name) == 0) {
      return &table->items[index];
    }
  }

  return NULL;
}

int symbol_table_put(SymbolTable *table, const char *name, long value, unsigned int attributes) {
  Symbol *existing;
  Symbol *new_items;
  size_t new_capacity;
  char *name_copy;

  if (table == NULL || name == NULL) {
    return 0;
  }

  existing = symbol_table_find(table, name);
  if (existing != NULL) {
    existing->value = value;
    existing->attributes = attributes;
    return 1;
  }

  if (table->count == table->capacity) {
    new_capacity = table->capacity == 0 ? 16 : table->capacity * 2;
    new_items = (Symbol *)realloc(table->items, new_capacity * sizeof(Symbol));
    if (new_items == NULL) {
      return 0;
    }
    table->items = new_items;
    table->capacity = new_capacity;
  }

  name_copy = symbol_table_strdup(name);
  if (name_copy == NULL) {
    return 0;
  }

  table->items[table->count].name = name_copy;
  table->items[table->count].value = value;
  table->items[table->count].attributes = attributes;
  table->count++;
  return 1;
}
