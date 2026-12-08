/**
 * @file second_pass.c
 * @brief Resolves symbols and writes object, entry, and external output files.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "second_pass/second_pass.h"

#include "common/assembler_limits.h"
#include "common/label.h"
#include "common/text_utils.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DIAGNOSTIC_MESSAGE_BUFFER_SIZE 256
#define LINE_BUFFER_SIZE 512
#define INITIAL_CAPACITY 16
#define CAPACITY_GROWTH_FACTOR 2

#define J_ADDRESS_MASK 0x01FFFFFFUL

typedef struct ExternalRef {
  char *symbol_name;
  long address;
} ExternalRef;

typedef struct ExternalRefList {
  ExternalRef *items;
  size_t count;
  size_t capacity;
} ExternalRefList;

/** @brief Initialize an external reference list.
 *  @param list List to initialize.
 */
static void external_ref_list_init(ExternalRefList *list) {
  if (list == NULL)
    return;
  list->items = NULL;
  list->count = 0;
  list->capacity = 0;
}

/** @brief Add an external reference for the .ext file.
 *  @param list List to add to.
 *  @param symbol_name External label name.
 *  @param address Address of the instruction that uses the label.
 *  @return Non-zero on success, zero on allocation failure.
 */
static int external_ref_list_add(ExternalRefList *list, const char *symbol_name, long address) {
  ExternalRef *new_items;
  size_t new_capacity;
  char *name_copy;

  if (list->count == list->capacity) {
    new_capacity = list->capacity == 0 ? INITIAL_CAPACITY : list->capacity * CAPACITY_GROWTH_FACTOR;
    new_items = (ExternalRef *)realloc(list->items, new_capacity * sizeof(ExternalRef));
    if (new_items == NULL) {
      return 0; /* Out of memory. */
    }
    list->items = new_items;
    list->capacity = new_capacity;
  }

  name_copy = (char *)malloc(strlen(symbol_name) + 1);
  if (name_copy == NULL) {
    return 0; /* Out of memory. */
  }
  strcpy(name_copy, symbol_name);

  list->items[list->count].symbol_name = name_copy;
  list->items[list->count].address = address;
  list->count++;
  return 1;
}

/** @brief Free an external reference list.
 *  @param list List to free.
 */
static void external_ref_list_destroy(ExternalRefList *list) {
  size_t i;

  if (list == NULL)
    return;
  for (i = 0; i < list->count; i++) {
    free(list->items[i].symbol_name);
  }
  free(list->items);
  list->items = NULL;
  list->count = 0;
  list->capacity = 0;
}

/** @brief Mark one label as an entry.
 *  @param table Symbol table from the first pass.
 *  @param symbol_name Label name.
 *  @param diagnostics Where to report errors.
 *  @param path Source file path.
 *  @param line Source line number.
 *  @return ASSEMBLER_STATUS_OK on success, or ASSEMBLER_STATUS_ERROR when the
 *          label is undefined or external.
 */
static AssemblerStatus process_entry_symbol(SymbolTable *table, const char *symbol_name,
                                            Diagnostics *diagnostics, const char *path,
                                            long line) {
  Symbol *symbol;

  /* Look up the label in the symbol table from the first pass */
  symbol = symbol_table_find(table, symbol_name);
  if (symbol == NULL) { /* Symbol was never defined in the source file */
    char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
    sprintf(message, "undefined entry label %s", symbol_name);
    diagnostics_report(diagnostics, path, line, message);
    return ASSEMBLER_STATUS_ERROR;
  }

  /* An entry label cannot simultaneously be an external declaration */
  if ((symbol->attributes & SYMBOL_ATTRIBUTE_EXTERNAL) != 0) {
    char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
    sprintf(message, "entry label %s cannot be external", symbol_name);
    diagnostics_report(diagnostics, path, line, message);
    return ASSEMBLER_STATUS_ERROR;
  }

  /* Mark the symbol with the entry attribute so it is included in the .ent output file */
  symbol->attributes |= SYMBOL_ATTRIBUTE_ENTRY;
  return ASSEMBLER_STATUS_OK;
}

/** @brief Find and process the .entry directives in an .am file.
 *  @param input_path Expanded source file path.
 *  @param table Symbol table from the first pass.
 *  @param diagnostics Where to report errors.
 *  @return ASSEMBLER_STATUS_OK on success, or ASSEMBLER_STATUS_ERROR after a
 *          source or file I/O error.
 */
static AssemblerStatus parse_entry_directives_from_file(const char *input_path,
                                                        SymbolTable *table,
                                                        Diagnostics *diagnostics) {
  FILE *file;
  char line[LINE_BUFFER_SIZE];
  long line_number;
  AssemblerStatus status;

  if (input_path == NULL || *input_path == '\0') {
    return ASSEMBLER_STATUS_ERROR;
  }

  file = fopen(input_path, "r");
  if (file == NULL) {
    diagnostics_report(diagnostics, input_path, 0,
                       "failed to open input file for entry processing");
    return ASSEMBLER_STATUS_ERROR;
  }

  line_number = 0;
  status = ASSEMBLER_STATUS_OK;
  while (fgets(line, sizeof(line), file) != NULL) {
    char *cursor;
    char label_buf[ASSEMBLER_TOKEN_BUFFER_SIZE];
    char token[ASSEMBLER_TOKEN_BUFFER_SIZE];

    line_number++;
    assembler_trim_right(line);
    cursor = assembler_skip_spaces(line);

    if (*cursor == '\0' || *cursor == ';') {
      continue; /* Skip blank lines and comments */
    }

    /* Skip optional line label */
    label_buf[0] = '\0';
    (void)assembler_parse_label(&cursor, label_buf, sizeof(label_buf));
    cursor = assembler_skip_spaces(cursor);

    /* Read statement directive or operation name */
    if (*cursor != '.') {
      continue;
    }

    if (!assembler_next_token(&cursor, token, sizeof(token))) {
      continue;
    }

    if (strcmp(token, ".entry") == 0) {
      char entry_name[ASSEMBLER_TOKEN_BUFFER_SIZE];
      if (assembler_next_token(&cursor, entry_name, sizeof(entry_name))) {
        if (process_entry_symbol(table, entry_name, diagnostics, input_path, line_number) !=
            ASSEMBLER_STATUS_OK) {
          status = ASSEMBLER_STATUS_ERROR;
        }
      } else {
        diagnostics_report(diagnostics, input_path, line_number, "missing entry label");
        status = ASSEMBLER_STATUS_ERROR;
      }
    }
  }

  if (ferror(file)) {
    diagnostics_report(diagnostics, input_path, 0,
                       "failed to read input file for entry processing");
    status = ASSEMBLER_STATUS_ERROR;
  }
  if (fclose(file) == EOF) {
    diagnostics_report(diagnostics, input_path, 0,
                       "failed to close input file for entry processing");
    status = ASSEMBLER_STATUS_ERROR;
  }
  return status;
}

/** @brief Replace selected bits in an instruction word.
 *  @param image Code image containing the instruction.
 *  @param address Instruction address.
 *  @param patch_value New bit values.
 *  @param mask Bits to replace.
 *  @return Non-zero when the word was patched, or zero for an invalid address.
 */
static int patch_instruction_word(MemoryImage *image, long address, unsigned long patch_value,
                                  unsigned long mask) {
  size_t byte_offset;
  unsigned long original_word;
  unsigned long patched_word;
  size_t i;

  if (image == NULL || address < image->base_address)
    return 0;
  byte_offset = (size_t)(address - image->base_address);
  if (byte_offset > image->length || image->length - byte_offset < ASSEMBLER_WORD_BYTES) {
    return 0;
  }

  /* Reconstruct the 32 bit word from little-endian bytes */
  original_word = (unsigned long)image->bytes[byte_offset] |
                  ((unsigned long)image->bytes[byte_offset + 1] << ASSEMBLER_BYTE_BITS) |
                  ((unsigned long)image->bytes[byte_offset + 2] << (2 * ASSEMBLER_BYTE_BITS)) |
                  ((unsigned long)image->bytes[byte_offset + 3] << (3 * ASSEMBLER_BYTE_BITS));

  /* Apply patch value according to bitmask */
  patched_word = (original_word & ~mask) | (patch_value & mask);

  /* Write back in little-endian order */
  for (i = 0; i < ASSEMBLER_WORD_BYTES; i++) {
    image->bytes[byte_offset + i] =
        (unsigned char)((patched_word >> (i * ASSEMBLER_BYTE_BITS)) & ASSEMBLER_BYTE_MASK);
  }
  return 1;
}

/** @brief Find the source line for an instruction address.
 *  @param input_path Expanded source file path.
 *  @param address Instruction address.
 *  @param code_base First code address.
 *  @return Source line number, or zero when it is not found.
 */
static long find_source_line_for_address(const char *input_path, long address, long code_base) {
  FILE *file;
  char line[LINE_BUFFER_SIZE];
  char label[ASSEMBLER_TOKEN_BUFFER_SIZE];
  char token[ASSEMBLER_TOKEN_BUFFER_SIZE];
  char *cursor;
  long line_number;
  long current_address;

  if (input_path == NULL || *input_path == '\0' || address < code_base) {
    return 0;
  }
  file = fopen(input_path, "r");
  if (file == NULL) {
    return 0;
  }

  line_number = 0;
  current_address = code_base;
  while (fgets(line, sizeof(line), file) != NULL) {
    line_number++;
    assembler_trim_right(line);
    cursor = assembler_skip_spaces(line);
    if (*cursor == '\0' || *cursor == ';') {
      continue;
    }
    label[0] = '\0';
    (void)assembler_parse_label(&cursor, label, sizeof(label));
    cursor = assembler_skip_spaces(cursor);
    if (*cursor == '.' || !assembler_next_token(&cursor, token, sizeof(token))) {
      continue;
    }
    if (current_address == address) {
      fclose(file);
      return line_number;
    }
    current_address += ASSEMBLER_WORD_BYTES;
  }
  fclose(file);
  return 0;
}

/** @brief Fill in label references left by the first pass.
 *  @param first_pass First-pass result.
 *  @param ext_refs External references found in the code.
 *  @param diagnostics Where to report errors.
 *  @param path Source file path.
 *  @return ASSEMBLER_STATUS_OK after successful resolution,
 *          ASSEMBLER_STATUS_ERROR after source errors, or
 *          ASSEMBLER_STATUS_FATAL after an allocation failure.
 */
static AssemblerStatus resolve_references(FirstPassResult *first_pass, ExternalRefList *ext_refs,
                                          Diagnostics *diagnostics, const char *path) {
  unsigned long i;
  int success;

  success = 1;
  for (i = 0; i < first_pass->unresolved_count; i++) {
    UnresolvedReference *ref;
    Symbol *symbol;
    long diagnostic_line;

    ref = &first_pass->unresolved_items[i];
    symbol = symbol_table_find(&first_pass->symbols, ref->symbol_name);
    diagnostic_line = ref->source_line;
    if (diagnostic_line == 0) {
      diagnostic_line = find_source_line_for_address(path, ref->instruction_address,
                                                     first_pass->code_image.base_address);
    }

    if (ref->kind == REFERENCE_BRANCH_OFFSET) {
      long offset;

      if (symbol == NULL) {
        char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
        sprintf(message, "undefined symbol %s used in branch", ref->symbol_name);
        diagnostics_report(diagnostics, path, diagnostic_line, message);
        success = 0;
        continue;
      }

      if ((symbol->attributes & SYMBOL_ATTRIBUTE_EXTERNAL) != 0) {
        char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
        sprintf(message, "cannot use external symbol %s for relative branch", ref->symbol_name);
        diagnostics_report(diagnostics, path, diagnostic_line, message);
        success = 0;
        continue;
      }

      /* The assignment defines the branch displacement from the
       * branch instruction address to the target label address. */
      offset = symbol->value - ref->instruction_address;
      if (offset < ASSEMBLER_IMMEDIATE_MINIMUM || offset > ASSEMBLER_IMMEDIATE_MAXIMUM) {
        char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
        sprintf(message, "branch offset out of range for symbol %s", ref->symbol_name);
        diagnostics_report(diagnostics, path, diagnostic_line, message);
        success = 0;
        continue;
      }

      /* Patch low 16 bits of the branch instruction */
      if (!patch_instruction_word(&first_pass->code_image, ref->instruction_address,
                                  (unsigned long)offset & ASSEMBLER_IMMEDIATE_MASK,
                                  ASSEMBLER_IMMEDIATE_MASK)) {
        diagnostics_report(diagnostics, path, diagnostic_line,
                           "invalid instruction reference address");
        success = 0;
      }
    } else if (ref->kind == REFERENCE_J_ADDRESS) {
      long target_address;

      if (symbol == NULL) {
        char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
        sprintf(message, "undefined symbol %s", ref->symbol_name);
        diagnostics_report(diagnostics, path, diagnostic_line, message);
        success = 0;
        continue;
      }

      if ((symbol->attributes & SYMBOL_ATTRIBUTE_EXTERNAL) != 0) {
        target_address = 0; /* External labels encode address 0 in the binary */
        if (!external_ref_list_add(ext_refs, ref->symbol_name, ref->instruction_address)) {
          diagnostics_report(diagnostics, path, diagnostic_line,
                             "out of memory while recording external reference");
          return ASSEMBLER_STATUS_FATAL;
        }
      } else {
        target_address = symbol->value;
      }

      /* Patch low 25 bits of jump/la/call instruction */
      if (!patch_instruction_word(&first_pass->code_image, ref->instruction_address,
                                  (unsigned long)target_address & J_ADDRESS_MASK, J_ADDRESS_MASK)) {
        diagnostics_report(diagnostics, path, diagnostic_line,
                           "invalid instruction reference address");
        success = 0;
      }
    } else {
      diagnostics_report(diagnostics, path, diagnostic_line, "invalid unresolved reference kind");
      success = 0;
    }
  }

  return success ? ASSEMBLER_STATUS_OK : ASSEMBLER_STATUS_ERROR;
}

/** @brief Write the .ob file.
 *  @param first_pass First-pass code and data images.
 *  @param output_path Output file path.
 *  @return ASSEMBLER_STATUS_OK on success, ASSEMBLER_STATUS_ERROR after a file
 *          I/O error, or ASSEMBLER_STATUS_FATAL after an allocation failure.
 */
static AssemblerStatus write_object_file(const FirstPassResult *first_pass,
                                         const char *output_path) {
  FILE *out;
  long code_len;
  long data_len;
  size_t total_bytes;
  size_t i;
  unsigned char *combined;

  if (output_path == NULL)
    return ASSEMBLER_STATUS_ERROR;

  out = fopen(output_path, "w");
  if (out == NULL)
    return ASSEMBLER_STATUS_ERROR;

  code_len = (long)first_pass->code_image.length;
  data_len = (long)first_pass->data_image.length;

  /* Write header line: code byte count and data byte count in decimal */
  if (fprintf(out, "%ld %ld\n", code_len, data_len) < 0) {
    fclose(out);
    return ASSEMBLER_STATUS_ERROR;
  }

  total_bytes = (size_t)(code_len + data_len);
  if (total_bytes == 0) {
    return fclose(out) != EOF ? ASSEMBLER_STATUS_OK : ASSEMBLER_STATUS_ERROR;
  }

  combined = (unsigned char *)malloc(total_bytes);
  if (combined == NULL) {
    fclose(out);
    return ASSEMBLER_STATUS_FATAL;
  }

  if (code_len > 0) {
    memcpy(combined, first_pass->code_image.bytes, (size_t)code_len);
  }
  if (data_len > 0) {
    memcpy(combined + code_len, first_pass->data_image.bytes, (size_t)data_len);
  }

  /* Print memory contents formatted in 4 byte chunks per line */
  for (i = 0; i < total_bytes; i += ASSEMBLER_WORD_BYTES) {
    long current_address;
    size_t chunk_size;
    size_t j;

    current_address = first_pass->code_image.base_address + (long)i;
    if (fprintf(out, "%04ld", current_address) < 0) {
      free(combined);
      fclose(out);
      return ASSEMBLER_STATUS_ERROR;
    }

    chunk_size =
        (i + ASSEMBLER_WORD_BYTES <= total_bytes) ? ASSEMBLER_WORD_BYTES : (total_bytes - i);
    for (j = 0; j < chunk_size; j++) {
      if (fprintf(out, " %02X", combined[i + j]) < 0) {
        free(combined);
        fclose(out);
        return ASSEMBLER_STATUS_ERROR;
      }
    }
    if (fprintf(out, "\n") < 0) {
      free(combined);
      fclose(out);
      return ASSEMBLER_STATUS_ERROR;
    }
  }

  free(combined);
  return fclose(out) != EOF ? ASSEMBLER_STATUS_OK : ASSEMBLER_STATUS_ERROR;
}

/** @brief Remove an output file if it exists.
 *  @param output_path File path.
 *  @return ASSEMBLER_STATUS_OK when the path is optional, the file was removed,
 *          or it did not exist; otherwise ASSEMBLER_STATUS_ERROR.
 */
static AssemblerStatus remove_optional_output(const char *output_path) {
  if (output_path == NULL || remove(output_path) == 0 || errno == ENOENT) {
    return ASSEMBLER_STATUS_OK;
  }
  return ASSEMBLER_STATUS_ERROR;
}

/** @brief Write the .ent file when entries exist.
 *  @param table Symbol table.
 *  @param output_path Output file path.
 *  @return ASSEMBLER_STATUS_OK on success, or ASSEMBLER_STATUS_ERROR after a
 *          file I/O error.
 */
static AssemblerStatus write_entries_file(const SymbolTable *table, const char *output_path) {
  FILE *out;
  size_t i;
  size_t entry_count;

  if (output_path == NULL)
    return ASSEMBLER_STATUS_OK;

  entry_count = 0;
  for (i = 0; i < table->count; i++) {
    if ((table->items[i].attributes & SYMBOL_ATTRIBUTE_ENTRY) != 0) {
      entry_count++;
    }
  }

  if (entry_count == 0) {
    return remove_optional_output(output_path);
  }

  out = fopen(output_path, "w");
  if (out == NULL)
    return ASSEMBLER_STATUS_ERROR;

  for (i = 0; i < table->count; i++) {
    if ((table->items[i].attributes & SYMBOL_ATTRIBUTE_ENTRY) != 0) {
      if (fprintf(out, "%s %04ld\n", table->items[i].name, table->items[i].value) < 0) {
        fclose(out);
        return ASSEMBLER_STATUS_ERROR;
      }
    }
  }

  return fclose(out) != EOF ? ASSEMBLER_STATUS_OK : ASSEMBLER_STATUS_ERROR;
}

/** @brief Write the .ext file when external references exist.
 *  @param ext_refs External references.
 *  @param output_path Output file path.
 *  @return ASSEMBLER_STATUS_OK on success, or ASSEMBLER_STATUS_ERROR after a
 *          file I/O error.
 */
static AssemblerStatus write_externals_file(const ExternalRefList *ext_refs,
                                            const char *output_path) {
  FILE *out;
  size_t i;

  if (output_path == NULL)
    return ASSEMBLER_STATUS_OK;

  if (ext_refs->count == 0) {
    return remove_optional_output(output_path);
  }

  out = fopen(output_path, "w");
  if (out == NULL)
    return ASSEMBLER_STATUS_ERROR;

  for (i = 0; i < ext_refs->count; i++) {
    if (fprintf(out, "%s %04ld\n", ext_refs->items[i].symbol_name, ext_refs->items[i].address) <
        0) {
      fclose(out);
      return ASSEMBLER_STATUS_ERROR;
    }
  }

  return fclose(out) != EOF ? ASSEMBLER_STATUS_OK : ASSEMBLER_STATUS_ERROR;
}

AssemblerStatus second_pass_run_file(const char *input_path, FirstPassResult *first_pass,
                                     const SecondPassOptions *options, Diagnostics *diagnostics) {
  ExternalRefList ext_refs;
  AssemblerStatus entries_status;
  AssemblerStatus references_status;
  AssemblerStatus object_status;
  AssemblerStatus entries_output_status;
  AssemblerStatus externals_output_status;

  if (input_path == NULL || *input_path == '\0' || first_pass == NULL || options == NULL ||
      diagnostics == NULL) {
    return ASSEMBLER_STATUS_ERROR;
  }

  external_ref_list_init(&ext_refs);

  /* Run both checks so one error does not hide another. */
  entries_status =
      parse_entry_directives_from_file(input_path, &first_pass->symbols, diagnostics);
  references_status = resolve_references(first_pass, &ext_refs, diagnostics, input_path);
  if (references_status == ASSEMBLER_STATUS_FATAL) {
    external_ref_list_destroy(&ext_refs);
    return ASSEMBLER_STATUS_FATAL;
  }
  if (entries_status != ASSEMBLER_STATUS_OK || references_status != ASSEMBLER_STATUS_OK ||
      diagnostics_has_errors(diagnostics)) {
    external_ref_list_destroy(&ext_refs);
    return ASSEMBLER_STATUS_ERROR;
  }

  /* Write all required output files. */
  object_status = write_object_file(first_pass, options->object_path);
  if (object_status == ASSEMBLER_STATUS_FATAL) {
    diagnostics_report(diagnostics, options->object_path, 0,
                       "out of memory while preparing object file");
    external_ref_list_destroy(&ext_refs);
    return ASSEMBLER_STATUS_FATAL;
  }
  if (object_status != ASSEMBLER_STATUS_OK) {
    diagnostics_report(diagnostics, options->object_path, 0, "failed to write object file");
  }
  entries_output_status = write_entries_file(&first_pass->symbols, options->entries_path);
  if (entries_output_status != ASSEMBLER_STATUS_OK) {
    diagnostics_report(diagnostics, options->entries_path, 0, "failed to write entries file");
  }
  externals_output_status = write_externals_file(&ext_refs, options->externals_path);
  if (externals_output_status != ASSEMBLER_STATUS_OK) {
    diagnostics_report(diagnostics, options->externals_path, 0, "failed to write externals file");
  }
  if (object_status != ASSEMBLER_STATUS_OK || entries_output_status != ASSEMBLER_STATUS_OK ||
      externals_output_status != ASSEMBLER_STATUS_OK) {
    if (options->object_path != NULL)
      remove(options->object_path);
    if (options->entries_path != NULL)
      remove(options->entries_path);
    if (options->externals_path != NULL)
      remove(options->externals_path);
    external_ref_list_destroy(&ext_refs);
    return ASSEMBLER_STATUS_ERROR;
  }

  external_ref_list_destroy(&ext_refs);
  return ASSEMBLER_STATUS_OK;
}
