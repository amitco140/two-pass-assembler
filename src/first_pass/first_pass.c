/**
 * @file first_pass.c
 * @brief Parses source lines, builds symbols, and encodes initial memory images.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "first_pass/first_pass.h"

#include "common/assembler_limits.h"
#include "common/label.h"
#include "common/text_utils.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FIRST_PASS_LINE_BUFFER 512
#define MAX_INSTRUCTION_OPERANDS 3
#define MAX_DATA_VALUES 256
#define FIRST_PASS_INITIAL_UNRESOLVED_CAPACITY 16
#define DIAGNOSTIC_MESSAGE_BUFFER_SIZE 256
#define CAPACITY_GROWTH_FACTOR 2

#define NO_FUNCT 0
#define J_REGISTER_FLAG_VALUE 1UL
#define NO_SOURCE_LINE 0L
#define DATA_IMAGE_INITIAL_BASE_ADDRESS 0L
#define EXTERNAL_SYMBOL_ADDRESS 0L

typedef enum OperandShape {
  SHAPE_NONE,
  SHAPE_R3,
  SHAPE_R2,
  SHAPE_I_ARITH,
  SHAPE_I_BRANCH,
  SHAPE_J_LABEL,
  SHAPE_J_JMP
} OperandShape;

typedef struct OperationInfo {
  const char *name;
  int opcode;
  int funct;
  OperandShape shape;
} OperationInfo;

static const OperationInfo OPERATIONS[] = {
    /* R-format: opcode, rs, rt, rd, funct. */
    {"add", ASSEMBLER_OPCODE_R_FORMAT, ASSEMBLER_FUNCT_ADD, SHAPE_R3},
    {"sub", ASSEMBLER_OPCODE_R_FORMAT, ASSEMBLER_FUNCT_SUB, SHAPE_R3},
    {"and", ASSEMBLER_OPCODE_R_FORMAT, ASSEMBLER_FUNCT_AND, SHAPE_R3},
    {"or", ASSEMBLER_OPCODE_R_FORMAT, ASSEMBLER_FUNCT_OR, SHAPE_R3},
    {"nor", ASSEMBLER_OPCODE_R_FORMAT, ASSEMBLER_FUNCT_NOR, SHAPE_R3},
    {"move", ASSEMBLER_OPCODE_MOVE_FORMAT, ASSEMBLER_FUNCT_MOVE, SHAPE_R2},
    {"mvhi", ASSEMBLER_OPCODE_MOVE_FORMAT, ASSEMBLER_FUNCT_MVHI, SHAPE_R2},
    {"mvlo", ASSEMBLER_OPCODE_MOVE_FORMAT, ASSEMBLER_FUNCT_MVLO, SHAPE_R2},
    /* I-format: opcode, rs, rt, signed immediate. */
    {"addi", ASSEMBLER_OPCODE_ADDI, NO_FUNCT, SHAPE_I_ARITH},
    {"subi", ASSEMBLER_OPCODE_SUBI, NO_FUNCT, SHAPE_I_ARITH},
    {"andi", ASSEMBLER_OPCODE_ANDI, NO_FUNCT, SHAPE_I_ARITH},
    {"ori", ASSEMBLER_OPCODE_ORI, NO_FUNCT, SHAPE_I_ARITH},
    {"nori", ASSEMBLER_OPCODE_NORI, NO_FUNCT, SHAPE_I_ARITH},
    {"bne", ASSEMBLER_OPCODE_BNE, NO_FUNCT, SHAPE_I_BRANCH},
    {"beq", ASSEMBLER_OPCODE_BEQ, NO_FUNCT, SHAPE_I_BRANCH},
    {"blt", ASSEMBLER_OPCODE_BLT, NO_FUNCT, SHAPE_I_BRANCH},
    {"bgt", ASSEMBLER_OPCODE_BGT, NO_FUNCT, SHAPE_I_BRANCH},
    {"lb", ASSEMBLER_OPCODE_LB, NO_FUNCT, SHAPE_I_ARITH},
    {"sb", ASSEMBLER_OPCODE_SB, NO_FUNCT, SHAPE_I_ARITH},
    {"lw", ASSEMBLER_OPCODE_LW, NO_FUNCT, SHAPE_I_ARITH},
    {"sw", ASSEMBLER_OPCODE_SW, NO_FUNCT, SHAPE_I_ARITH},
    {"lh", ASSEMBLER_OPCODE_LH, NO_FUNCT, SHAPE_I_ARITH},
    /* J-format: opcode, register flag, 25-bit address/register value. */
    {"sh", ASSEMBLER_OPCODE_SH, NO_FUNCT, SHAPE_I_ARITH},
    {"jmp", ASSEMBLER_OPCODE_JMP, NO_FUNCT, SHAPE_J_JMP},
    {"la", ASSEMBLER_OPCODE_LA, NO_FUNCT, SHAPE_J_LABEL},
    {"call", ASSEMBLER_OPCODE_CALL, NO_FUNCT, SHAPE_J_LABEL},
    {"hlt", ASSEMBLER_OPCODE_HLT, NO_FUNCT, SHAPE_NONE}};

/** @brief Look up an instruction's encoding and expected operand shape.
 *  @param name Instruction name.
 *  @return Matching operation information, or NULL if not found.
 */
static const OperationInfo *get_operation_info(const char *name) {
  size_t index;

  for (index = 0; index < sizeof(OPERATIONS) / sizeof(OPERATIONS[0]); index++) {
    if (strcmp(name, OPERATIONS[index].name) == 0) {
      return &OPERATIONS[index];
    }
  }
  return NULL;
}

/** @brief Parse a signed decimal number from a string.
 *  @param text String to parse.
 *  @param value Destination for the parsed value.
 *  @return Non-zero on success.
 */
static int parse_number(const char *text, long *value) {
  char *end;
  long parsed;

  if (text == NULL || value == NULL || *text == '\0') {
    return 0;
  }

  errno = 0;
  parsed = strtol(text, &end, 10);
  if (end == text || *end != '\0' || errno == ERANGE) { /* Invalid number or out of range. */
    return 0;
  }
  *value = parsed;
  return 1;
}

/** @brief Parse and number check a register operand.
 *  @param text Register text in the form $number.
 *  @param value Destination for the register number.
 *  @return Non-zero on success, or 0 when the register is invalid.
 */
static int parse_register(const char *text, long *value) {
  const char *digit;

  if (text == NULL || value == NULL || *text != '$' || text[1] == '\0') {
    return 0;
  }
  if (text[1] == '0' && text[2] != '\0') {
    /* Register numbers must be written without leading zeroes. */
    return 0;
  }
  for (digit = text + 1; *digit != '\0'; digit++) {
    if (!isdigit((unsigned char)*digit)) {
      return 0;
    }
  }
  if (!parse_number(text + 1, value)) {
    return 0;
  }
  return *value >= 0 && *value < ASSEMBLER_REGISTER_COUNT;
}

/** @brief Split a text separated by commas into individual operands.
 *  @param text List to parse - will be modified while splitting.
 *  @param parts Destination array for individual operands.
 *  @param maximum Maximum number of operands.
 *  @return Operand count, or -1 for an invalid comma layout.
 */
static int split_operands(char *text, char parts[][ASSEMBLER_TOKEN_BUFFER_SIZE], int maximum) {
  char *start;
  char *end;
  int count;

  count = 0;
  start = assembler_skip_spaces(text);
  if (*start == '\0') {
    return 0;
  }
  while (*start != '\0') {
    end = strchr(start, ','); /* Find the next comma. */
    if (end != NULL) {        /* Terminate the string to isolate the operand. */
      *end = '\0';
    }
    assembler_trim_right(start);          /* Remove trailing whitespace from the operand. */
    start = assembler_skip_spaces(start); /* Remove leading whitespace from the operand. */

    /* The substring ends at the next comma, so whitespace here is inside
     * the operand and indicates a missing comma. */
    if (strpbrk(start, " \t") != NULL) {
      return -1;
    }
    /* Empty fields catch leading, repeated, and trailing commas. */
    if (*start == '\0' || count == maximum || strlen(start) >= ASSEMBLER_TOKEN_BUFFER_SIZE) {
      return -1;
    }
    strcpy(parts[count++], start); /* Copy the operand into the destination array. */
    if (end == NULL) {             /* No more commas, so the last operand is done. */
      break;
    }
    start = assembler_skip_spaces(end + 1); /* Advance past the comma to the next operand. */
    if (*start == '\0') { /* That means the last comma was trailing, which is invalid. */
      return -1;
    }
  }
  return count;
}
/** @brief Check whether an additional image allocation stays within the assignment's total memory limit.
 *  @param result First-pass state containing code and data images.
 *  @param additional Number of bytes that would be appended.
 *  @return Non-zero when the combined images can hold the additional bytes, or 0 if the limit is exceeded.
 */
static int has_memory_room(const FirstPassResult *result, size_t additional) {
  unsigned long current_bytes;

  if (result == NULL) {
    return 0;
  }

  current_bytes =
      (unsigned long)result->code_image.length + (unsigned long)result->data_image.length;
  if (current_bytes > (unsigned long)ASSEMBLER_PROGRAM_BYTES) {
    return 0;
  }
  return additional <= (size_t)((unsigned long)ASSEMBLER_PROGRAM_BYTES - current_bytes);
}

/** @brief Append the low-order bytes of a signed data value.
 *  @param result First-pass state container.
 *  @param image Data image to append into.
 *  @param value Validated signed value to encode.
 *  @param bytes Number of bytes required by the directive.
 *  @return Non-zero on success, or 0 on failure.
 */
static int append_data(FirstPassResult *result, MemoryImage *image, long value, int bytes) {
  int index;
  unsigned long bits;

  if (result == NULL || image == NULL || bytes < 0) {
    return 0;
  }
  if (!has_memory_room(result, (size_t)bytes)) {
    result->memory_limit_exceeded = 1;
    return 0;
  }

  bits = (unsigned long)value;
  for (index = 0; index < bytes; index++) {
    /*
     * We shift the bits right by 8 times the index and mask it with 0xff (255) to get the lowest 8
     * bits of the value. This is done for each byte we want to append, effectively breaking the
     * value into its bytes in little-endian order.
     */
    if (!memory_image_append_byte(image, (unsigned char)((bits >> (index * ASSEMBLER_BYTE_BITS)) &
                                                         ASSEMBLER_BYTE_MASK))) {
      result->allocation_failed = 1;
      return 0;
    }
  }
  return 1;
}

/** @brief Report why appending to a memory image failed.
 *  @param result First-pass state containing the failure flags.
 *  @param diagnostics Destination for the diagnostic.
 *  @param path Source file path.
 *  @param line Source line number.
 *  @param allocation_message Context-specific heap-allocation message.
 */
static void report_image_append_failure(const FirstPassResult *result, Diagnostics *diagnostics,
                                        const char *path, long line,
                                        const char *allocation_message) {
  if (result != NULL && result->memory_limit_exceeded) {
    diagnostics_report(diagnostics, path, line, "program exceeds available memory");
  } else {
    diagnostics_report(diagnostics, path, line, allocation_message);
  }
}

/** @brief Append a 32-bit machine word in little-endian byte order.
 *  @param result First-pass state container.
 *  @param image Image to append into.
 *  @param word Encoded instruction word.
 *  @return Non-zero on success, or 0 on failure.
 */
static int append_word(FirstPassResult *result, MemoryImage *image, unsigned long word) {
  /*
   * Cast the unsigned word to a signed long so it matches append_data's signature.
   * append_data immediately casts it back to unsigned internally, so the raw
   * bit pattern remains perfectly intact.
   */
  return append_data(result, image, (long)word, ASSEMBLER_WORD_BYTES);
}

/** @brief Reserve one instruction-sized placeholder after an instruction failed validation, keeping later addresses consistent.
 *  @param result First-pass state to update.
 *  @return Non-zero on success, or 0 on failure.
 */
static int append_instruction_placeholder(FirstPassResult *result) {
  return append_word(result, &result->code_image, 0UL);
}

/** @brief Store a label reference that cannot be encoded until the second pass.
 *  @param result Where to store the unresolved reference.
 *  @param kind J address or relative offset.
 *  @param symbol Referenced label name.
 *  @param address Address of the incomplete instruction.
 *  @param source_line Source line number of the instruction.
 *  @return Non-zero on success, or 0 on memory allocation failure.
 */
static int add_unresolved(FirstPassResult *result, ReferenceKind kind, const char *symbol,
                          long address, long source_line) {
  UnresolvedReference *items;
  unsigned long capacity;
  char *name;

  /* The second pass needs the original symbol and instruction address. */
  if (result->unresolved_count == result->unresolved_capacity) {
    /* Grow the unresolved reference array when it is full. */
    capacity = result->unresolved_capacity == 0
                   ? FIRST_PASS_INITIAL_UNRESOLVED_CAPACITY
                   : result->unresolved_capacity * CAPACITY_GROWTH_FACTOR;
    items = (UnresolvedReference *)realloc(result->unresolved_items,
                                           capacity * sizeof(UnresolvedReference));
    if (items == NULL) {
      result->allocation_failed = 1;
      return 0; /* Out of memory. */
    }
    result->unresolved_items = items;
    result->unresolved_capacity = capacity;
  }
  /* Copy the symbol name to a new buffer so it is not overwritten by the next line */
  name = (char *)malloc(strlen(symbol) + 1);
  if (name == NULL) {
    result->allocation_failed = 1;
    return 0; /* Out of memory. */
  }
  /* Store in the array */
  strcpy(name, symbol);
  result->unresolved_items[result->unresolved_count].kind = kind;
  result->unresolved_items[result->unresolved_count].symbol_name = name;
  result->unresolved_items[result->unresolved_count].instruction_address = address;
  result->unresolved_items[result->unresolved_count].source_line = source_line;
  result->unresolved_count++;

  return 1;
}

/** @brief Insert a new symbol after validation.
 *  @param result First-pass state to update.
 *  @param label Symbol name.
 *  @param value Current code or data address.
 *  @param attributes Code, data, or external symbol attributes.
 *  @param diagnostics Destination for any error.
 *  @param path Source file path.
 *  @param line Source line number.
 *  @return Non-zero on success, or 0 on failure (invalid, duplicate, or out of memory).
 */
static int add_label(FirstPassResult *result, const char *label, long value,
                     unsigned int attributes, Diagnostics *diagnostics, const char *path,
                     long line) {
  /* Every defining occurrence must be unique, including externals. */
  if (!assembler_valid_label(label)) {
    diagnostics_report(diagnostics, path, line, "invalid label");
    return 0;
  }
  if (symbol_table_find(&result->symbols, label) != NULL) {
    char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
    sprintf(message, "duplicate label %s", label);
    diagnostics_report(diagnostics, path, line, message);
    return 0;
  }
  if (!symbol_table_put(&result->symbols, label, value, attributes)) {
    result->allocation_failed = 1;
    diagnostics_report(diagnostics, path, line, "out of memory while adding label");
    return 0;
  }
  return 1;
}

/** @brief Validate and encode one instruction into the code image.
 *  @param operation Instruction metadata from the operation table.
 *  @param text Remaining source text containing operands.
 *  @param result First-pass state to update.
 *  @param address Address of the instruction being encoded.
 *  @param diagnostics Destination for any error.
 *  @param path Source file path.
 *  @param line Source line number.
 *  @return Non-zero on success, or 0 on failure.
 */
static int encode_instruction(const OperationInfo *operation, char *text, FirstPassResult *result,
                              long address, Diagnostics *diagnostics, const char *path, long line) {
  char operands[MAX_INSTRUCTION_OPERANDS][ASSEMBLER_TOKEN_BUFFER_SIZE];
  int count;
  long first;
  long second;
  long third;
  unsigned long word;

  count = 0;
  word = 0UL;

  if (operation->shape == SHAPE_NONE) {
    if (*assembler_skip_spaces(text) != '\0') {
      /* HLT has no operand list, so any remaining text is invalid. */
      diagnostics_report(diagnostics, path, line, "hlt takes no operands");
      return 0;
    }
    word = (unsigned long)operation->opcode << ASSEMBLER_OPCODE_SHIFT;
  } else {
    count = split_operands(text, operands, MAX_INSTRUCTION_OPERANDS);
    if (count == -1) { /* Invalid comma layout. */
      diagnostics_report(diagnostics, path, line, "invalid comma-separated operands");
      return 0;
    }
  }

  if (operation->shape == SHAPE_R3) {
    if (count != 3 || !parse_register(operands[0], &first) ||
        !parse_register(operands[1], &second) || !parse_register(operands[2], &third)) {
      char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
      if (count == 3) {
        sprintf(message, "invalid register operands: %s, %s, %s", operands[0], operands[1],
                operands[2]);
      } else {
        sprintf(message, "invalid register operands");
      }
      diagnostics_report(diagnostics, path, line, message);
      return 0;
    }
    /* Encode the operation. */
    /* rs, rt, rd and funct occupy the low 26 bits of an R instruction. */
    word = ((unsigned long)operation->opcode << ASSEMBLER_OPCODE_SHIFT) |
           ((unsigned long)first << ASSEMBLER_RS_SHIFT) |
           ((unsigned long)second << ASSEMBLER_RT_SHIFT) |
           ((unsigned long)third << ASSEMBLER_RD_SHIFT) |
           ((unsigned long)operation->funct << ASSEMBLER_FUNCT_SHIFT);
  } else if (operation->shape == SHAPE_R2) {
    if (count != 2 || !parse_register(operands[0], &first) ||
        !parse_register(operands[1], &second)) {
      char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
      if (count == 2) {
        sprintf(message, "invalid register operands: %s, %s", operands[0], operands[1]);
      } else {
        sprintf(message, "invalid register operands");
      }
      diagnostics_report(diagnostics, path, line, message);
      return 0;
    }
    /* move/mvhi/mvlo leave rt as zero and place the target in rd. */
    word = ((unsigned long)operation->opcode << ASSEMBLER_OPCODE_SHIFT) |
           ((unsigned long)first << ASSEMBLER_RS_SHIFT) |
           ((unsigned long)second << ASSEMBLER_RD_SHIFT) |
           ((unsigned long)operation->funct << ASSEMBLER_FUNCT_SHIFT);
  } else if (operation->shape == SHAPE_I_ARITH) {
    if (count != 3 || !parse_register(operands[0], &first) || !parse_number(operands[1], &third) ||
        !parse_register(operands[2], &second)) {
      diagnostics_report(diagnostics, path, line, "invalid instruction operands");
      return 0;
    }
    if (third < ASSEMBLER_IMMEDIATE_MINIMUM || third > ASSEMBLER_IMMEDIATE_MAXIMUM) {
      diagnostics_report(diagnostics, path, line, "immediate value out of range");
      return 0;
    }
    /* Masking preserves the two's-complement 16-bit immediate. */
    word = ((unsigned long)operation->opcode << ASSEMBLER_OPCODE_SHIFT) |
           ((unsigned long)first << ASSEMBLER_RS_SHIFT) |
           ((unsigned long)second << ASSEMBLER_RT_SHIFT) |
           ((unsigned long)third & ASSEMBLER_IMMEDIATE_MASK);
  } else if (operation->shape == SHAPE_I_BRANCH) {
    if (count != 3 || !parse_register(operands[0], &first) ||
        !parse_register(operands[1], &second) || !assembler_valid_label(operands[2])) {
      diagnostics_report(diagnostics, path, line, "invalid branch operands");
      return 0;
    }
    word = ((unsigned long)operation->opcode << ASSEMBLER_OPCODE_SHIFT) |
           ((unsigned long)first << ASSEMBLER_RS_SHIFT) |
           ((unsigned long)second << ASSEMBLER_RT_SHIFT);
    /* Branch offset depends on the final address of its label.
     * The second pass will patch the low-order 16 bits of the instruction with the signed offset.
     */
    if (!add_unresolved(result, REFERENCE_BRANCH_OFFSET, operands[2], address, line)) {
      diagnostics_report(diagnostics, path, line, "out of memory while recording reference");
      return 0;
    }
  } else if (operation->shape == SHAPE_J_LABEL) {
    /* Jump expects one label operand */
    if (count != 1 || !assembler_valid_label(operands[0])) {
      diagnostics_report(diagnostics, path, line, "invalid jump label");
      return 0;
    }
    word = (unsigned long)operation->opcode << ASSEMBLER_OPCODE_SHIFT;
    /* J labels are patched with an absolute address in the second pass. */
    if (!add_unresolved(result, REFERENCE_J_ADDRESS, operands[0], address, line)) {
      diagnostics_report(diagnostics, path, line, "out of memory while recording reference");
      return 0;
    }
  } else if (operation->shape == SHAPE_J_JMP) {
    if (count != 1) {
      diagnostics_report(diagnostics, path, line, "jmp takes one operand");
      return 0;
    }
    if (parse_register(operands[0], &first)) {
      word = ((unsigned long)operation->opcode << ASSEMBLER_OPCODE_SHIFT) |
             (J_REGISTER_FLAG_VALUE << ASSEMBLER_J_REGISTER_FLAG_SHIFT) | (unsigned long)first;
    } else if (assembler_valid_label(operands[0])) {
      word = (unsigned long)operation->opcode << ASSEMBLER_OPCODE_SHIFT;
      if (!add_unresolved(result, REFERENCE_J_ADDRESS, operands[0], address, line)) {
        diagnostics_report(diagnostics, path, line, "out of memory while recording reference");
        return 0;
      }
    } else {
      diagnostics_report(diagnostics, path, line, "invalid jmp operand");
      return 0;
    }
  }
  if (!append_word(result, &result->code_image, word)) {
    report_image_append_failure(result, diagnostics, path, line,
                                "out of memory while encoding instruction");
    return 0;
  }
  return 1;
}

/** @brief Encode one .db, .dh, or .dw operand list.
 *  @param text Remaining directive text containing comma-separated values.
 *  @param bytes Width of each value in bytes.
 *  @param directive Directive name for diagnostics.
 *  @param result First-pass state to update.
 *  @param diagnostics Destination for any error.
 *  @param path Source file path.
 *  @param line Source line number.
 *  @return Non-zero on success, or 0 on failure.
 */
static int encode_numbers(char *text, int bytes, const char *directive, FirstPassResult *result,
                          Diagnostics *diagnostics, const char *path, long line) {
  char values[MAX_DATA_VALUES][ASSEMBLER_TOKEN_BUFFER_SIZE];
  int count;
  int index;
  long value;
  long minimum;
  long maximum;

  count = split_operands(text, values, MAX_DATA_VALUES);
  if (count <= 0) { /* Invalid comma layout or no values. */
    diagnostics_report(diagnostics, path, line, "invalid comma-separated data values");
    return 0;
  }
  /* Directives accept signed values constrained by their storage width. */
  minimum = bytes == ASSEMBLER_BYTE_BYTES
                ? ASSEMBLER_BYTE_MINIMUM
                : (bytes == ASSEMBLER_HALF_WORD_BYTES ? ASSEMBLER_HALF_WORD_MINIMUM
                                                      : ASSEMBLER_WORD_MINIMUM);
  maximum = bytes == ASSEMBLER_BYTE_BYTES
                ? ASSEMBLER_BYTE_MAXIMUM
                : (bytes == ASSEMBLER_HALF_WORD_BYTES ? ASSEMBLER_HALF_WORD_MAXIMUM
                                                      : ASSEMBLER_WORD_MAXIMUM);
  for (index = 0; index < count; index++) {
    if (!parse_number(values[index], &value) || value < minimum || value > maximum) {
      char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
      if (strchr(values[index], ' ') != NULL || strchr(values[index], '\t') != NULL) {
        diagnostics_report(diagnostics, path, line, "invalid comma-separated data values");
        return 0;
      }
      sprintf(message, "%s value out of range", directive);
      diagnostics_report(diagnostics, path, line, message);
      return 0;
    }
    if (!append_data(result, &result->data_image, value, bytes)) {
      report_image_append_failure(result, diagnostics, path, line,
                                  "out of memory while encoding data");
      return 0;
    }
  }
  return 1;
}

/** @brief Encode a quoted .asciz string including its null terminator.
 *  @param text Remaining directive text.
 *  @param result First-pass state to update.
 *  @param diagnostics Destination for any error.
 *  @param path Source file path.
 *  @param line Source line number.
 *  @return Non-zero on success, or 0 on failure.
 */
static int encode_asciz(char *text, FirstPassResult *result, Diagnostics *diagnostics,
                        const char *path, long line) {
  char *end;

  text = assembler_skip_spaces(text);
  if (*text != '"') { /* Must start with a quote. */
    diagnostics_report(diagnostics, path, line, "asciz requires a quoted string");
    return 0;
  }
  end = strchr(text + 1, '"');
  if (end == NULL ||
      *assembler_skip_spaces(end + 1) != '\0') { /* Must end with a quote and nothing else. */
    diagnostics_report(diagnostics, path, line, "invalid asciz string");
    return 0;
  }
  /* Store the bytes between quotes followed by the required null byte. */
  *end = '\0';
  while (*++text != '\0') {
    if (*text < ' ' || *text > '~') { /* Only printable ASCII characters are allowed. */
      diagnostics_report(diagnostics, path, line, "invalid asciz string");
      return 0;
    }
    if (!append_data(result, &result->data_image, (long)(unsigned char)*text,
                     ASSEMBLER_BYTE_BYTES)) {
      report_image_append_failure(result, diagnostics, path, line,
                                  "out of memory while encoding asciz");
      return 0;
    }
  }
  /* Append the "\0" at the end of the string. */
  if (!append_data(result, &result->data_image, 0L, ASSEMBLER_BYTE_BYTES)) {
    report_image_append_failure(result, diagnostics, path, line,
                                "out of memory while encoding asciz");
    return 0;
  }
  return 1;
}

/** @brief Validate and process one assembler directive.
 *  @param token Directive name.
 *  @param text Remaining directive text.
 *  @param has_label 1 if a label was defined on this line, 0 otherwise.
 *  @param label Label defined on this line when present.
 *  @param result First-pass state to update.
 *  @param dc Current data offset used by a data label.
 *  @param diagnostics Destination for any error.
 *  @param path Source file path.
 *  @param line Source line number.
 *  @return Non-zero on success, or 0 on failure.
 */
static int process_directive(const char *token, char *text, int has_label, const char *label,
                             FirstPassResult *result, long dc, Diagnostics *diagnostics,
                             const char *path, long line) {
  char name[ASSEMBLER_TOKEN_BUFFER_SIZE];
  char *cursor;

  if (strcmp(token, ".db") != 0 && strcmp(token, ".dh") != 0 && strcmp(token, ".dw") != 0 &&
      strcmp(token, ".asciz") != 0 && strcmp(token, ".entry") != 0 &&
      strcmp(token, ".extern") != 0) {
    /* Keep the label visible for duplicate-label diagnostics even though
     * this directive cannot contribute an image value. */
    if (has_label) {
      (void)add_label(result, label, dc, SYMBOL_ATTRIBUTE_DATA, diagnostics, path, line);
    }
    diagnostics_report(diagnostics, path, line, "unknown directive");
    return 0;
  }

  if (strcmp(token, ".db") == 0 || strcmp(token, ".dh") == 0 || strcmp(token, ".dw") == 0 ||
      strcmp(token, ".asciz") == 0) {
    if (has_label &&
        !add_label(result, label, dc, SYMBOL_ATTRIBUTE_DATA, diagnostics, path, line)) {
      /* Label is invalid or duplicate or out of memory. */
      return 0;
    }
    /* .db = 1 byte, .dh = 2 bytes, .dw = 4 bytes. */
    if (strcmp(token, ".db") == 0) {
      return encode_numbers(text, ASSEMBLER_BYTE_BYTES, ".db", result, diagnostics, path, line);
    }
    if (strcmp(token, ".dh") == 0) {
      return encode_numbers(text, ASSEMBLER_HALF_WORD_BYTES, ".dh", result, diagnostics, path,
                            line);
    }
    if (strcmp(token, ".dw") == 0) {
      return encode_numbers(text, ASSEMBLER_WORD_BYTES, ".dw", result, diagnostics, path, line);
    }
    return encode_asciz(text, result, diagnostics, path, line);
  }
  /* A label before .entry or .extern is meaningless and is intentionally ignored. */
  cursor = text;
  if (!assembler_next_token(&cursor, name, sizeof(name)) ||
      *assembler_skip_spaces(cursor) != '\0' || !assembler_valid_label(name)) {
    diagnostics_report(diagnostics, path, line, "invalid directive label");
    return 0;
  }
  if (strcmp(token, ".entry") == 0) {
    /* Handling .entry should be done in the second pass, so we just validate the label here. */
    return 1;
  }
  if (strcmp(token, ".extern") == 0) {
    Symbol *existing;

    existing = symbol_table_find(&result->symbols, name);
    if (existing != NULL && (existing->attributes & SYMBOL_ATTRIBUTE_EXTERNAL) == 0) {
      diagnostics_report(diagnostics, path, line, "duplicate extern label");
      return 0;
    }
    if (existing != NULL) {
      return 1; /* Repeated .extern declarations are allowed and have no effect. */
    }
    return add_label(result, name, EXTERNAL_SYMBOL_ADDRESS, SYMBOL_ATTRIBUTE_EXTERNAL, diagnostics,
                     path, line);
  }

  return 0;
}

void first_pass_result_init(FirstPassResult *result) {
  if (result == NULL)
    return;
  symbol_table_init(&result->symbols);
  memory_image_init(&result->code_image, ASSEMBLER_START_ADDRESS);
  memory_image_init(&result->data_image, DATA_IMAGE_INITIAL_BASE_ADDRESS);
  result->unresolved_items = NULL;
  result->unresolved_count = 0;
  result->unresolved_capacity = 0;
  result->allocation_failed = 0;
  result->memory_limit_exceeded = 0;
  result->icf = ASSEMBLER_START_ADDRESS;
  result->dcf = 0;
}

void first_pass_result_destroy(FirstPassResult *result) {
  unsigned long index;

  if (result == NULL)
    return;
  for (index = 0; index < result->unresolved_count; index++) {
    free((char *)result->unresolved_items[index].symbol_name);
  }
  symbol_table_destroy(&result->symbols);
  memory_image_destroy(&result->code_image);
  memory_image_destroy(&result->data_image);
  free(result->unresolved_items);
  result->unresolved_items = NULL;
  result->unresolved_count = 0;
  result->unresolved_capacity = 0;
  result->allocation_failed = 0;
  result->memory_limit_exceeded = 0;
  result->icf = 0;
  result->dcf = 0;
}

AssemblerStatus first_pass_run_file(const char *input_path, FirstPassResult *result,
                                    Diagnostics *diagnostics) {
  FILE *input;
  char line[FIRST_PASS_LINE_BUFFER];
  long line_number;
  size_t index;

  if (input_path == NULL || result == NULL || diagnostics == NULL) {
    return ASSEMBLER_STATUS_ERROR;
  }

  /* Read and validate each line. */
  input = fopen(input_path, "r");
  if (input == NULL) {
    diagnostics_report(diagnostics, input_path, NO_SOURCE_LINE, "failed to open input file");
    return ASSEMBLER_STATUS_ERROR;
  }
  line_number = 0;

  while (fgets(line, sizeof(line), input) !=
         NULL) { /* Read one line of text from the input file. */
    char *cursor;
    char label[ASSEMBLER_MAX_LABEL_LENGTH + 1];
    char token[ASSEMBLER_TOKEN_BUFFER_SIZE];
    int has_label;
    const OperationInfo *operation;
    size_t length;
    long address;
    int label_added;
    int encoded;
    char length_message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];

    line_number++;
    result->memory_limit_exceeded = 0;

    /* Detect a long physical line before stripping comments or whitespace. */
    length = strlen(line);
    if (length > 0 && line[length - 1] == '\n') {
      length--;
    }
    if (length > 0 && line[length - 1] == '\r') {
      length--;
    }
    if (length > ASSEMBLER_MAX_LINE_LENGTH) {
      int character;

      if (strchr(line, '\n') == NULL && !feof(input)) {
        while ((character = fgetc(input)) != '\n' && character != EOF) {
        }
      }
      sprintf(length_message, "line exceeds maximum length of %d", ASSEMBLER_MAX_LINE_LENGTH);
      diagnostics_report(diagnostics, input_path, line_number, length_message);
      continue;
    }
    assembler_trim_right(line);
    cursor = assembler_skip_spaces(line);
    if (*cursor == '\0' || *cursor == ';') {
      continue; /* Comments are whole lines whose first field is ';'. */
    }

    /* Parse the optional label before processing the statement itself. */
    label[0] = '\0';
    has_label = assembler_parse_label(&cursor, label, sizeof(label));
    if (has_label < 0) {
      diagnostics_report(diagnostics, input_path, line_number,
                         "label must be followed by whitespace");
      continue;
    }
    if (has_label && !assembler_valid_label(label)) {
      diagnostics_report(diagnostics, input_path, line_number, "invalid label");
      continue;
    }
    if (!assembler_next_token(&cursor, token,
                              sizeof(token))) { /* No instruction or directive after a label. */
      diagnostics_report(diagnostics, input_path, line_number,
                         "label defined without instruction or directive");
      continue;
    }
    cursor = assembler_skip_spaces(cursor);

    /* Directives grow the data image; instructions grow the code image. */
    if (token[0] == '.') { /* A directive starts with a dot. */
      (void)process_directive(token, cursor, has_label, label, result,
                              (long)result->data_image.length, diagnostics, input_path,
                              line_number);
      if (result->allocation_failed) {
        break;
      }
      continue;
    }
    /* Define the code label before looking up the operation. This preserves
     * duplicate-label diagnostics even when the operation name is invalid. */
    address = result->code_image.base_address + (long)result->code_image.length;
    label_added = 1;
    if (has_label) {
      label_added = add_label(result, label, address, SYMBOL_ATTRIBUTE_CODE, diagnostics,
                              input_path, line_number);
      if (result->allocation_failed) {
        break;
      }
    }
    operation = get_operation_info(token);
    if (operation == NULL) {
      char message[DIAGNOSTIC_MESSAGE_BUFFER_SIZE];
      sprintf(message, "unknown operation %s", token);
      diagnostics_report(diagnostics, input_path, line_number, message);
      if (!append_instruction_placeholder(result)) {
        report_image_append_failure(result, diagnostics, input_path, line_number,
                                    "out of memory while reserving instruction");
        if (result->allocation_failed) {
          break;
        }
      }
      continue;
    }
    /* Continue accounting for the instruction even when its label was
     * duplicated; the file is already erroneous, but later addresses
     * must remain consistent while collecting further diagnostics. */
    (void)label_added;
    encoded = encode_instruction(operation, cursor, result, address, diagnostics, input_path,
                                 line_number);
    if (result->allocation_failed) {
      break;
    }
    if (!encoded && !result->memory_limit_exceeded && !append_instruction_placeholder(result)) {
      report_image_append_failure(result, diagnostics, input_path, line_number,
                                  "out of memory while reserving instruction");
      if (result->allocation_failed) {
        break;
      }
    }
  }
  if (ferror(input)) {
    diagnostics_report(diagnostics, input_path, NO_SOURCE_LINE, "failed to read input file");
  }
  if (fclose(input) == EOF) {
    diagnostics_report(diagnostics, input_path, NO_SOURCE_LINE, "failed to close input file");
  }

  if (result->allocation_failed) {
    return ASSEMBLER_STATUS_FATAL;
  }

  /* Code size is now final, so relocate every data symbol after it. */
  /* Data follows code, so data labels receive their final addresses only now. */
  result->icf = result->code_image.base_address + (long)result->code_image.length;
  result->dcf = (long)result->data_image.length;
  result->data_image.base_address = result->icf;
  for (index = 0; index < result->symbols.count; index++) {
    if ((result->symbols.items[index].attributes & SYMBOL_ATTRIBUTE_DATA) != 0) {
      result->symbols.items[index].value += result->icf;
    }
  }
  /* Validate the complete image size. */
  if (result->icf + result->dcf > ASSEMBLER_MEMORY_BYTES) {
    diagnostics_report(diagnostics, input_path, NO_SOURCE_LINE, "program exceeds available memory");
  }

  return diagnostics_has_errors(diagnostics) ? ASSEMBLER_STATUS_ERROR : ASSEMBLER_STATUS_OK;
}
