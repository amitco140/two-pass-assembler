/**
 * @file memory_image.c
 * @brief Implements dynamic byte-oriented code and data memory images.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#include "common/memory_image.h"

#include "common/assembler_limits.h"

#include <stdlib.h>

void memory_image_init(MemoryImage *image, long base_address) {
  if (image == NULL) {
    return;
  }

  image->bytes = NULL;
  image->length = 0;
  image->capacity = 0;
  image->base_address = base_address;
}

void memory_image_destroy(MemoryImage *image) {
  if (image == NULL) {
    return;
  }

  free(image->bytes);
  image->bytes = NULL;
  image->length = 0;
  image->capacity = 0;
  image->base_address = 0;
}

int memory_image_append_byte(MemoryImage *image, unsigned char value) {
  unsigned char *new_bytes;
  size_t new_capacity;

  if (image == NULL) {
    return 0;
  }

  if (image->length >= (size_t)ASSEMBLER_PROGRAM_BYTES) {
    return 0;
  }

  if (image->length == image->capacity) {
    new_capacity = image->capacity == 0 ? 16 : image->capacity * 2;
    new_bytes = (unsigned char *)realloc(image->bytes, new_capacity);
    if (new_bytes == NULL) {
      return 0;
    }
    image->bytes = new_bytes;
    image->capacity = new_capacity;
  }

  image->bytes[image->length] = value;
  image->length++;
  return 1;
}
