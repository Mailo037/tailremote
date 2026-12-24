#pragma once

#include <stdbool.h>
#include <stdint.h>

/*
 * Opens the TailRemote Hub, or raises the one that is already open.
 * port 0 keeps the Hub's default host port.
 * Returns false if the Hub is not installed or quits with an error right away.
 */
bool tr_hub_open(uint16_t port);
