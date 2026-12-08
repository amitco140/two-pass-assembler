/**
 * @file macro_table.h
 * @brief Declares the data structures and operations for stored macros.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef MACRO_TABLE_H
#define MACRO_TABLE_H

typedef struct MacroLineNode {
  char *line;
  struct MacroLineNode *next;
} MacroLineNode;

typedef struct MacroNode {
  char *name;
  MacroLineNode *lines_head;
  MacroLineNode *lines_tail;
  struct MacroNode *next;
} MacroNode;

typedef struct MacroTable {
  MacroNode *head;
} MacroTable;

/* Functions */

/** @brief Creates a new empty macro table.
 *  @return A pointer to the newly allocated macro table, or NULL if allocation fails.
 */
MacroTable *create_macro_table(void);

/** @brief Inserts a new macro definition into the macro table.
 *  @param table Pointer to the macro table.
 *  @param name The name of the macro to insert.
 *  @return 0 on success, 1 if the name is a reserved word, 2 if the macro already exists, 3 if
 * memory allocation fails.
 */
int insert_macro(MacroTable *table, const char *name);

/** @brief Frees all memory associated with the macro table.
 *  @param table Pointer to the macro table to free.
 */
void macro_table_free(MacroTable *table);

/** @brief Looks up a macro by its name in the macro table.
 *  @param table Pointer to the macro table.
 *  @param name The name of the macro to find.
 *  @return A pointer to the MacroNode if found, or NULL if it doesn't exist.
 */
MacroNode *macro_table_lookup(MacroTable *table, const char *name);

/** @brief Adds a new line of text to the body of an existing macro.
 *  @param table Pointer to the macro table.
 *  @param macro_name The name of the macro to add the line to.
 *  @param line The line of text to add.
 *  @return 0 on success, 1 if the macro doesn't exist, 2 if memory allocation fails.
 */
int macro_table_add_line(MacroTable *table, const char *macro_name, const char *line);

#endif /* MACRO_TABLE_H */
