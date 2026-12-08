/**
 * @file memory_image.h
 * @brief Declares the byte-oriented code and data memory image interface.
 *
 * Course: 20465 - Systems Programming Laboratory
 */

#ifndef MEMORY_IMAGE_H
#define MEMORY_IMAGE_H

#include <stddef.h>

typedef struct MemoryImage {
  unsigned char *bytes;
  size_t length;
  size_t capacity;
  long base_address;
} MemoryImage;

/** @brief Initialize an empty memory image.
 *  @param image Memory image to initialize.
 *  @param base_address Address represented by bytes[0].
 */
void memory_image_init(MemoryImage *image, long base_address);

/** @brief Release memory owned by a memory image.
 *  @param image Memory image to destroy.
 */
void memory_image_destroy(MemoryImage *image);

/** @brief Append one byte to a memory image.
 *  @param image Memory image to modify.
 *  @param value Byte value to append.
 *  @return Non-zero on success.
 */
int memory_image_append_byte(MemoryImage *image, unsigned char value);

#endif
