#ifndef TEST_SHIM_PICO_STDLIB_H
#define TEST_SHIM_PICO_STDLIB_H

/* Minimal shim — tune_server.c only needs strcasecmp + basic types,
 * which come from the host libc. Nothing more to do here. */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <strings.h>

#endif
