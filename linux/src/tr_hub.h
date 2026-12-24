#pragma once

#include <stddef.h>
#include <stdint.h>

typedef enum { TR_HUB_OPENED, TR_HUB_MISSING, TR_HUB_FAILED } tr_hub_result_t;

/*
 * Opens the TailRemote Hub, or raises the one that is already open.
 * port 0 keeps the Hub's default host port. path receives the Hub's file, unless it is missing.
 * TR_HUB_FAILED means that it could not run or quit with an error right away.
 */
tr_hub_result_t tr_hub_open(uint16_t port, char *path, size_t cap);
