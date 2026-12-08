/**
 * @file preprocessor.c
 * @brief Validates macro definitions and expands macro calls into an intermediate file.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "preprocessor/preprocessor.h"
#include "common/reserved_words.h"
#include "common/macro_table.h"
#include "common/assembler_limits.h"
#include "common/label.h"
#include "common/symbol_table.h"
#include <stdio.h>
#include <string.h>

#define LINE_BUFFER_SIZE (ASSEMBLER_MAX_LINE_LENGTH + 3) /* 80 characters + CRLF + \0 */
#define MAX_MACRO_NAME_LEN ASSEMBLER_MAX_LABEL_LENGTH
#define MACRO_NAME_BUFFER_SIZE (MAX_MACRO_NAME_LEN + 1)

/** @brief Checks if there are any extra non-whitespace characters left on a line.
 *  @param line The line of text to check.
 *  @param index The starting index to check from.
 *  @return 1 if extra tokens are found, 0 otherwise.
 */
static int has_extra_tokens(const char *line, int index) {
  while (line[index] == ' ' || line[index] == '\t') {
    index++;
  }
  if (line[index] == '\0' || line[index] == '\n' || line[index] == '\r') {
    return 0;
  }
  return 1;
}

/** @brief Parses the next whitespace delimited word from a line into a destination buffer.
 *
 *  Logic:
 *  - Skips any leading whitespace.
 *  - Stops if it encounters the end of the string or a line ending.
 *  - Copies characters into the destination buffer until it hits whitespace, a line ending, or the
 * null terminator.
 *  - Prevents buffer overflows by halting the copy when the destination reaches its maximum
 * capacity, though it continues to advance the index to correctly skip the oversized word.
 *
 *  @param line The source line of text.
 *  @param start_index The index in the line to start parsing from.
 *  @param dest The destination buffer to store the parsed word.
 *  @param max_len The maximum number of characters the destination buffer can hold (including null
 * terminator).
 *  @return The index of the next character after the parsed word, or -1 at the end of the line.
 */
static int parse_next_word(const char *line, int start_index, char *dest, int max_len) {
  int i = start_index;
  int len = 0;

  while (line[i] == ' ' || line[i] == '\t') {
    i++;
  }

  if (line[i] == '\0' || line[i] == '\n' || line[i] == '\r') {
    return -1;
  }

  while (line[i] != '\0' && line[i] != '\n' && line[i] != '\r' && line[i] != ' ' &&
         line[i] != '\t') {
    if (len < max_len - 1) {
      dest[len++] = line[i];
    }
    i++;
  }
  dest[len] = '\0';
  return i;
}

/** @brief Write text to the preprocessor output stream.
 *  @param output Output stream.
 *  @param
 * text Text to write.
 *  @return Non-zero on success.
 */
static int write_text(FILE *output, const char *text) {
  return fputs(text, output) != EOF;
}

/** @brief Validates whether a given string is a valid macro identifier.
 *
 *  Logic:
 *  - Verifies that the identifier begins with an alphabetical character.
 *  - Iterates through the remaining characters ensuring they are alphabetic, numeric or
 * underscores.
 *  - Ensures the total length does not exceed the maximum allowed macro name length (31
 * characters).
 *
 *  @param name The string to validate.
 *  @return 1 if the identifier is valid, 0 otherwise.
 */
static int is_valid_identifier(const char *name) {
  int i = 0;
  if (name == NULL || name[0] == '\0') {
    return 0;
  }
  if (!((name[0] >= 'a' && name[0] <= 'z') || (name[0] >= 'A' && name[0] <= 'Z'))) {
    return 0;
  }
  for (i = 1; name[i] != '\0'; i++) {
    if (!((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= 'A' && name[i] <= 'Z') ||
          (name[i] >= '0' && name[i] <= '9') || (name[i] == '_'))) {
      return 0;
    }
  }
  if (i > MAX_MACRO_NAME_LEN) {
    return 0;
  }
  return 1;
}

/** @brief Record a source label and reject collisions with macro names.
 *  @param labels Symbol
 * table used to remember labels seen by the preprocessor.
 *  @param macros Macro table used to detect an already-defined macro.
 *  @param label Validated source label name.
 *  @param diagnostics Diagnostics accumulator.
 *  @param path Source file path.
 *  @param line Source line number.
 *  @return 1 when the label was recorded or ignored, 0 for a label/macro
 *          collision, and
 * -1 when recording failed due to allocation.
 */
static int remember_label(SymbolTable *labels, MacroTable *macros, const char *label,
                          Diagnostics *diagnostics, const char *path, long line) {
  char label_name[MACRO_NAME_BUFFER_SIZE];
  char message[256];

  if (!assembler_valid_label(label)) {
    return 1;
  }
  strcpy(label_name, label);

  if (macro_table_lookup(macros, label_name) != NULL) {
    sprintf(message, "macro name '%s' is also used as a label", label_name);
    diagnostics_report(diagnostics, path, line, message);
    return 0;
  }
  if (!symbol_table_put(labels, label_name, 0, 0)) {
    diagnostics_report(diagnostics, path, line, "Failed to allocate memory for label tracking");
    return -1;
  }
  return 1;
}

/** @brief Add one source line to a macro body, expanding a standalone call to
 *         an
 * already-defined macro while the outer macro is recorded.
 *  @param table Macro table containing
 * the active and previously defined macros.
 *  @param active_macro_name Name of the macro
 * currently being recorded.
 *  @param line Original source line.
 *  @param first_word First
 * non-label word parsed from the line.
 *  @param next_index Index immediately after first_word, or
 * -1 for no word.
 *  @param has_label Non-zero when the line starts with a label.
 *  @return 0 on
 * success, 1 when the active macro is missing, 2 on allocation
 *          failure, and 3 for a
 * recursive invocation of the active macro.
 */
static int add_macro_body_line(MacroTable *table, const char *active_macro_name, const char *line,
                               const char *first_word, int next_index, int has_label) {
  MacroNode *called_macro;
  MacroLineNode *current;
  int status;

  called_macro = NULL;
  if (!has_label && next_index != -1 && !has_extra_tokens(line, next_index)) {
    called_macro = macro_table_lookup(table, first_word);
  }
  if (called_macro == NULL) {
    return macro_table_add_line(table, active_macro_name, line);
  }
  if (strcmp(called_macro->name, active_macro_name) == 0) {
    return 3;
  }

  current = called_macro->lines_head;
  while (current != NULL) {
    status = macro_table_add_line(table, active_macro_name, current->line);
    if (status != 0) {
      return status;
    }
    current = current->next;
  }
  return 0;
}

/** @brief Expand macros from an .as file into an .am file.
 *
 *  Logic:
 *  - Reads the input file line-by-line using fgets.
 *  - Verifies the 80-character line limit.
 *  - Identifies macro definitions (`mcro`) and switches into recording mode, adding lines to the
 * macro table until `mcroend` is found.
 *  - Identifies standalone macro calls and expands them by substituting the recorded lines into the
 * output stream.
 *  - Handles memory exhaustion gracefully and propagates error states.
 *
 *  @param input_path Path to the source .as file.
 *  @param output_path Path to the generated .am file.
 *  @param diagnostics Diagnostics accumulator for errors.
 *  @return Stage status.
 */
AssemblerStatus preprocessor_expand_file(const char *input_path, const char *output_path,
                                         Diagnostics *diagnostics) {
  FILE *in;
  FILE *out;
  MacroTable *table;
  SymbolTable labels;
  char line[LINE_BUFFER_SIZE];
  long line_number = 0;
  int is_recording = 0;
  int ignore_macro_body = 0; /* a flag that indicates if we have a problem with a macro*/
  int output_error = 0;
  int allocation_failure = 0;
  char active_macro_name[MACRO_NAME_BUFFER_SIZE];

  if (input_path == NULL || output_path == NULL || diagnostics == NULL) {
    return ASSEMBLER_STATUS_ERROR;
  }

  /* checks if the files and macro table are valid*/
  in = fopen(input_path, "r");
  if (in == NULL) {
    remove(output_path);
    diagnostics_report(diagnostics, input_path, 0, "Failed to open input file");
    return ASSEMBLER_STATUS_ERROR;
  }

  out = fopen(output_path, "w");
  if (out == NULL) {
    fclose(in);
    remove(output_path);
    diagnostics_report(diagnostics, output_path, 0, "Failed to open output file");
    return ASSEMBLER_STATUS_ERROR;
  }

  table = create_macro_table();
  if (table == NULL) {
    fclose(in);
    fclose(out);
    remove(output_path);
    diagnostics_report(diagnostics, input_path, 0, "Failed to create macro table (out of memory)");
    return ASSEMBLER_STATUS_FATAL;
  }
  symbol_table_init(&labels);

  /* reads lines one by one with fgets */
  while (fgets(line, sizeof(line), in) != NULL) {
    size_t len;
    char first_word[LINE_BUFFER_SIZE];
    char macro_name[LINE_BUFFER_SIZE];
    char err_msg[256];
    int idx = 0;             /* Index of the next character after the parsed word */
    int first_non_space = 0; /* Index of the first non-whitespace character in the line */
    int c;                   /* For discarding remaining characters if line is too long */
    MacroNode *macro;
    MacroLineNode *curr;
    int has_label = 0;
    char label[ASSEMBLER_MAX_LABEL_LENGTH + 1];
    char *cursor;

    line_number++;

    /* Check the physical line length, excluding either LF or CRLF. */
    len = strlen(line);
    if (len > 0 && line[len - 1] == '\n') {
      len--;
    }
    if (len > 0 && line[len - 1] == '\r') {
      len--;
    }
    if (len > ASSEMBLER_MAX_LINE_LENGTH) {
      sprintf(err_msg, "Line length exceeds the maximum of %d characters",
              ASSEMBLER_MAX_LINE_LENGTH);
      diagnostics_report(diagnostics, input_path, line_number, err_msg);

      /* If fgets stopped before the newline, discard the remaining bytes. */
      if (strchr(line, '\n') == NULL && !feof(in)) {
        while ((c = fgetc(in)) != '\n' && c != EOF) {
        }
      }
      continue;
    }

    /* Check if it is a comment line */
    while (line[first_non_space] == ' ' || line[first_non_space] == '\t') {
      first_non_space++;
    }
    if (line[first_non_space] == ';') {
      if (!is_recording && !ignore_macro_body) {
        if (!write_text(out, line)) {
          output_error = 1;
        }
      } else if (is_recording && !ignore_macro_body) {
        int add_line_status;

        add_line_status = macro_table_add_line(table, active_macro_name, line);
        if (add_line_status != 0) {
          diagnostics_report(diagnostics, input_path, line_number,
                             "Failed to allocate memory for macro line");
          if (add_line_status == 2) {
            allocation_failure = 1;
            break;
          }
          ignore_macro_body = 1;
        }
      }
      continue;
    }

    /* Parse the optional label using the same grammar as the first pass. */
    cursor = line;
    has_label = assembler_parse_label(&cursor, label, sizeof(label));
    if (has_label < 0) {
      /* Keep the label visible for macro/label collision diagnostics;
             * first pass
       * will report the whitespace syntax error. */
      has_label = 1;
    }
    idx =
        parse_next_word(line, has_label ? (int)(cursor - line) : 0, first_word, sizeof(first_word));

    if (has_label &&
        (idx == -1 || (strcmp(first_word, ".entry") != 0 && strcmp(first_word, ".extern") != 0))) {
      if (remember_label(&labels, table, label, diagnostics, input_path, line_number) < 0) {
        allocation_failure = 1;
        break;
      }
    }

    if (is_recording || ignore_macro_body) {
      /* We are in macro definition mode */
      if (!has_label && idx != -1 && strcmp(first_word, "mcroend") == 0) {
        /* End of macro definition */
        if (has_extra_tokens(line, idx)) {
          diagnostics_report(diagnostics, input_path, line_number,
                             "Extra characters after mcroend keyword");
        }
        is_recording = 0;
        ignore_macro_body = 0;
      } else if (idx != -1 && strcmp(first_word, "mcro") == 0) {
        sprintf(err_msg, "Nested macro definition is not allowed on line %ld", line_number);
        diagnostics_report(diagnostics, input_path, line_number, err_msg);
        ignore_macro_body = 1;
      } else {
        /* Regular line inside macro definition */
        if (!ignore_macro_body) {
          int add_line_status;

          add_line_status =
              add_macro_body_line(table, active_macro_name, line, first_word, idx, has_label);
          if (add_line_status != 0) {
            if (add_line_status == 2) {
              diagnostics_report(diagnostics, input_path, line_number,
                                 "Failed to allocate memory for macro line");
              allocation_failure = 1;
              break;
            } else if (add_line_status == 3) {
              diagnostics_report(diagnostics, input_path, line_number,
                                 "Recursive macro invocation is not allowed");
            } else {
              diagnostics_report(diagnostics, input_path, line_number,
                                 "Failed to record macro line");
            }
            ignore_macro_body = 1;
          }
        }
      }
    } else {
      /* Normal mode */
      if (has_label) {
        macro = idx == -1 ? NULL : macro_table_lookup(table, first_word);
        if (macro != NULL) {
          diagnostics_report(
              diagnostics, input_path, line_number,
              "macro invocation must appear alone on its line and cannot follow a label");
        } else {
          /* Macro calls are recognized only when they are the first field. */
          if (!write_text(out, line)) {
            output_error = 1;
          }
        }
      } else {
        if (idx != -1 && strcmp(first_word, "mcroend") == 0) {
          diagnostics_report(diagnostics, input_path, line_number, "mcroend without matching mcro");
        } else if (idx != -1 && strcmp(first_word, "mcro") == 0) {

          /* Start of macro definition */
          idx = parse_next_word(line, idx, macro_name, sizeof(macro_name));

          if (idx == -1) {
            diagnostics_report(diagnostics, input_path, line_number,
                               "Missing name in macro definition");
            ignore_macro_body = 1;
          } else if (!is_valid_identifier(macro_name)) {
            sprintf(err_msg, "Invalid macro name '%s' (must be a valid identifier up to %d chars)",
                    macro_name, MAX_MACRO_NAME_LEN);
            diagnostics_report(diagnostics, input_path, line_number, err_msg);
            ignore_macro_body = 1;
          } else if (has_extra_tokens(line, idx)) {
            diagnostics_report(diagnostics, input_path, line_number,
                               "Extra characters after macro name in definition");
            ignore_macro_body = 1;
          } else {
            int res;

            if (symbol_table_find(&labels, macro_name) != NULL) {
              sprintf(err_msg, "macro name '%s' is also used as a label", macro_name);
              diagnostics_report(diagnostics, input_path, line_number, err_msg);
              ignore_macro_body = 1;
            } else {
              res = insert_macro(table, macro_name);
              if (res == 1) {
                sprintf(err_msg, "Macro name '%s' is a reserved assembler word", macro_name);
                diagnostics_report(diagnostics, input_path, line_number, err_msg);
                ignore_macro_body = 1;
              } else if (res == 2) {
                sprintf(err_msg, "Redefinition of macro name '%s'", macro_name);
                diagnostics_report(diagnostics, input_path, line_number, err_msg);
                ignore_macro_body = 1;
              } else if (res == 3) {
                diagnostics_report(diagnostics, input_path, line_number,
                                   "Failed to allocate memory for macro");
                allocation_failure = 1;
                break;
              } else {
                /* Start recording the successfully inserted macro. */
                is_recording = 1;
                strcpy(active_macro_name, macro_name);
              }
            }
          }
        } else if (idx != -1) {
          /* Check if it is a macro call */
          macro = macro_table_lookup(table, first_word);

          if (macro != NULL) {
            /* A macro call must be the only field on its line. */
            if (has_extra_tokens(line, idx)) {
              diagnostics_report(diagnostics, input_path, line_number,
                                 "macro invocation must appear alone on its line");
            } else {
              /* Expand macro */
              curr = macro->lines_head;
              while (curr != NULL) {
                if (!write_text(out, curr->line)) {
                  output_error = 1;
                }
                curr = curr->next;
              }
            }
          } else {
            /* Regular line, write as-is */
            if (!write_text(out, line)) {
              output_error = 1;
            }
          }
        } else {
          /* Empty or whitespace-only line, write as-is */
          if (!write_text(out, line)) {
            output_error = 1;
          }
        }
      }
    }
  }

  if (!allocation_failure && (is_recording || ignore_macro_body)) {
    diagnostics_report(diagnostics, input_path, line_number,
                       "unterminated macro definition (missing mcroend)");
  }

  if (ferror(in)) {
    diagnostics_report(diagnostics, input_path, 0, "Failed to read input file");
  }
  if (fclose(in) == EOF) {
    diagnostics_report(diagnostics, input_path, 0, "Failed to close input file");
  }
  if (fclose(out) == EOF) {
    output_error = 1;
  }
  if (output_error) {
    diagnostics_report(diagnostics, output_path, 0, "Failed to write output file");
  }
  symbol_table_destroy(&labels);
  macro_table_free(table);

  if (allocation_failure) {
    remove(output_path);
    return ASSEMBLER_STATUS_FATAL;
  }
  if (diagnostics_has_errors(diagnostics)) {
    remove(output_path); /* Do not produce output file if there were errors */
    return ASSEMBLER_STATUS_ERROR;
  }

  return ASSEMBLER_STATUS_OK;
}
