#include "../../../../tailrtc/include/tailrtc.h"
#include "../../../../shared/transfer_pacer.h"
#include "../../../../shared/viewer_access.h"

// Expose the fixed-size C arrays to Swift without tuple indexing.
static inline tr_viewer tr_access_entry(const tr_access *access, int index) {
    return access->entries[index];
}
static inline const char *tr_viewer_address(const tr_viewer *viewer) {
    return viewer->address;
}
static inline const char *tr_blocked_address(const tr_access *access, int index) {
    return access->blocked[index].address;
}
static inline const char *tr_blocked_alias(const tr_access *access, int index) {
    return access->blocked[index].alias;
}
