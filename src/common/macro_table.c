/**
 * @file macro_table.c
 * @brief Implements storage and retrieval of macro definitions and their source lines.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "common/macro_table.h"
#include "common/reserved_words.h"
#include <stdlib.h>
#include <string.h>

/** @brief Creates a new empty macro table.
 *  @return A pointer to the newly allocated macro table, or NULL if allocation fails.
 */
MacroTable *create_macro_table(void) {
  MacroTable *table = (MacroTable *)malloc(sizeof(MacroTable));
  if (table == NULL) {
    return NULL;
  }
  table->head = NULL;
  return table;
}
/** @brief Inserts a new macro definition into the macro table.
 *
 *  Logic:
 *  - Rejects macro names that conflict with reserved assembler words.
 *  - Traverses the linked list to ensure the macro name hasn't already been defined (prevents
 * redefinition).
 *  - Allocates memory for a new MacroNode and the string holding its name.
 *  - Prepends the newly created node to the head of the macro table.
 *
 *  @param table Pointer to the macro table.
 *  @param name The name of the macro to insert.
 *  @return 0 on success, 1 if the name is a reserved word, 2 if the macro already exists, 3 if
 * memory allocation fails.
 */
int insert_macro(MacroTable *table, const char *name) {
  MacroNode *current;
  MacroNode *new_node;

  if (table == NULL || name == NULL) {
    return 3;
  }

  /* 1. Check if the name is reserved */
  if (is_reserved_word(name)) {
    return 1; /* Error code 1: Name is reserved */
  }

  /* 2. Check if name already exists */
  current = table->head;
  while (current != NULL) {
    if (strcmp(current->name, name) == 0) {
      return 2; /* Error code 2: Duplicate macro definition */
    }
    current = current->next;
  }

  /* 3. Allocate the new node and check for NULL */
  new_node = (MacroNode *)malloc(sizeof(MacroNode));
  if (new_node == NULL) {
    return 3; /* Error code 3: Out of memory */
  }

  /* 4. Allocate memory for the name string and copy it */
  new_node->name = (char *)malloc(strlen(name) + 1);
  if (new_node->name == NULL) {
    free(new_node);
    return 3; /* Error code 3: Out of memory */
  }
  strcpy(new_node->name, name);

  /* 5. Initialize the fields of the node */
  new_node->lines_head = NULL;
  new_node->lines_tail = NULL;
  new_node->next = table->head;

  /* 6. Prepend to the table's list */
  table->head = new_node;

  return 0; /*Success*/
}

/** @brief Frees all memory associated with the macro table.
 *
 *  Logic:
 *  - Iterates through the main linked list of MacroNodes.
 *  - For each macro, traverses its internal linked list of MacroLineNodes, freeing the text strings
 * and the line nodes themselves.
 *  - Finally, frees the macro name strings, the MacroNodes, and the table container itself to
 * prevent memory leaks.
 *
 *  @param table Pointer to the macro table to free.
 */
void macro_table_free(MacroTable *table) {
  MacroNode *current;

  if (table == NULL) {
    return;
  }

  current = table->head;
  while (current != NULL) {
    MacroNode *next_macro = current->next;
    MacroLineNode *line_curr = current->lines_head;

    /* 1. Free the macro name string */
    if (current->name != NULL) {
      free(current->name);
    }

    /* 2. Free the nested list of lines */
    while (line_curr != NULL) {
      MacroLineNode *line_next = line_curr->next;
      if (line_curr->line != NULL) {
        free(line_curr->line);
      }
      free(line_curr);
      line_curr = line_next;
    }

    /* 3. Free the macro node itself */
    free(current);

    current = next_macro;
  }

  /* 4. Finally, free the table container */
  free(table);
}

/** @brief Looks up a macro by its name in the macro table.
 *  @param table Pointer to the macro table.
 *  @param name The name of the macro to find.
 *  @return A pointer to the MacroNode if found, or NULL if it doesn't exist.
 */
MacroNode *macro_table_lookup(MacroTable *table, const char *name) {
  MacroNode *current;

  /* safety check */
  if (table == NULL || name == NULL) {
    return NULL;
  }

  current = table->head;
  while (current != NULL) {
    if (strcmp(current->name, name) == 0) {
      return current;
    }
    current = current->next;
  }

  return NULL; /* macro not found */
}

/** @brief Adds a new line of text to the body of an existing macro.
 *
 *  Logic:
 *  - Looks up the target macro in the table by its name.
 *  - Allocates memory for a new MacroLineNode and copies the given line's text into it.
 *  - Appends the new line node to the tail of the macro's internal linked list.
 *
 *  @param table Pointer to the macro table.
 *  @param macro_name The name of the macro to add the line to.
 *  @param line The line of text to add.
 *  @return 0 on success, 1 if the macro doesn't exist, 2 if memory allocation fails.
 */
int macro_table_add_line(MacroTable *table, const char *macro_name, const char *line) {
  MacroNode *macro;
  MacroLineNode *new_line;

  if (table == NULL || macro_name == NULL || line == NULL) {
    return 2;
  }

  /* 1. Find the macro */
  macro = macro_table_lookup(table, macro_name);
  if (macro == NULL) {
    return 1;
  }

  /* 2. Allocate the line node struct */
  new_line = (MacroLineNode *)malloc(sizeof(MacroLineNode));
  if (new_line == NULL) {
    return 2;
  }

  /* 3. Allocate and copy the line text string */
  new_line->line = (char *)malloc(strlen(line) + 1);
  if (new_line->line == NULL) {
    free(new_line);
    return 2;
  }
  strcpy(new_line->line, line);
  new_line->next = NULL;

  /* 4. Append to the end of the line list */
  if (macro->lines_head == NULL) {
    macro->lines_head = new_line;
    macro->lines_tail = new_line;
  } else {
    macro->lines_tail->next = new_line;
    macro->lines_tail = new_line;
  }

  return 0;
}
