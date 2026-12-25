/* Classic Mac resource forks, read from plain files on the host.
 *
 * Open files form a search chain like the Resource Manager's: the most
 * recently opened file is searched first.
 */
#ifndef RESFILE_H
#define RESFILE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const uint8_t *data;
    uint32_t size;
} ResData;

/* Opens path and adds it to the front of the search chain. Returns 0 on success. */
int res_open(const char *path);

/* Closes every open file. */
void res_close_all(void);

/* Finds a resource by type and ID anywhere in the chain. Returns 0 on success. */
int res_get(uint32_t type, int16_t id, ResData *out);

/* Finds a resource by type and name (exact, Mac Roman). Returns 0 on success. */
int res_get_named(uint32_t type, const char *name, ResData *out, int16_t *id);
/* Number of resources of a type across the chain, and the i-th one's ID. */
int res_count(uint32_t type);
int res_id_at(uint32_t type, int index, int16_t *id);

#endif
