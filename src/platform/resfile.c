#include "resfile.h"
#include "be.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t type;
    int16_t id;
    uint32_t offset; /* of the 4-byte length word, from the file start */
    uint32_t name;   /* of the Pascal-string name, or 0 for none */
} ResEntry;

typedef struct ResFile {
    uint8_t *bytes;
    uint32_t size;
    ResEntry *entries;
    int count;
    struct ResFile *next;
} ResFile;

static ResFile *chain;

static int parse(ResFile *f)
{
    const uint8_t *b = f->bytes;
    if (f->size < 16) return -1;
    uint32_t data_off = be32(b), map_off = be32(b + 4), map_len = be32(b + 12);
    if (map_off > f->size || map_len > f->size - map_off || map_len < 30) return -1;
    const uint8_t *m = b + map_off;
    uint16_t types_off = be16(m + 24), names_off = be16(m + 26);
    if (types_off + 2u > map_len) return -1;
    const uint8_t *tl = m + types_off;
    int ntypes = be16(tl) + 1;
    if (be16(tl) == 0xFFFF) ntypes = 0;

    int total = 0;
    for (int i = 0; i < ntypes; i++) {
        if (types_off + 2u + 8u * (i + 1) > map_len) return -1;
        total += be16(tl + 2 + 8 * i + 4) + 1;
    }
    f->entries = calloc(total ? total : 1, sizeof *f->entries);
    if (!f->entries) return -1;

    for (int i = 0; i < ntypes; i++) {
        const uint8_t *t = tl + 2 + 8 * i;
        uint32_t type = be32(t);
        int n = be16(t + 4) + 1;
        uint32_t ref_off = types_off + be16(t + 6);
        for (int j = 0; j < n; j++) {
            if (ref_off + 12u * (j + 1) > map_len) return -1;
            const uint8_t *r = m + ref_off + 12 * j;
            uint32_t off = data_off + (be32(r + 4) & 0xFFFFFF);
            if (off + 4u > f->size || be32(b + off) > f->size - off - 4) return -1;
            uint32_t name = 0;
            if (be16(r + 2) != 0xFFFF) {
                uint32_t n_off = names_off + (uint32_t)be16(r + 2);
                if (n_off < map_len && n_off + 1u + m[n_off] <= map_len) name = map_off + n_off;
            }
            f->entries[f->count++] = (ResEntry){type, be16s(r), off, name};
        }
    }
    return 0;
}

int res_open(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    ResFile *f = calloc(1, sizeof *f);
    if (!f || size <= 0) { free(f); fclose(fp); return -1; }
    f->bytes = malloc((size_t)size);
    f->size = (uint32_t)size;
    int ok = f->bytes && fread(f->bytes, 1, (size_t)size, fp) == (size_t)size;
    fclose(fp);
    if (!ok || parse(f) != 0) {
        free(f->entries);
        free(f->bytes);
        free(f);
        return -1;
    }
    f->next = chain;
    chain = f;
    return 0;
}

void res_close_all(void)
{
    while (chain) {
        ResFile *n = chain->next;
        free(chain->entries);
        free(chain->bytes);
        free(chain);
        chain = n;
    }
}

int res_get(uint32_t type, int16_t id, ResData *out)
{
    for (ResFile *f = chain; f; f = f->next)
        for (int i = 0; i < f->count; i++)
            if (f->entries[i].type == type && f->entries[i].id == id) {
                const uint8_t *p = f->bytes + f->entries[i].offset;
                out->size = be32(p);
                out->data = p + 4;
                return 0;
            }
    return -1;
}

int res_count(uint32_t type)
{
    int n = 0;
    for (ResFile *f = chain; f; f = f->next)
        for (int i = 0; i < f->count; i++)
            if (f->entries[i].type == type) n++;
    return n;
}

int res_id_at(uint32_t type, int index, int16_t *id)
{
    for (ResFile *f = chain; f; f = f->next)
        for (int i = 0; i < f->count; i++)
            if (f->entries[i].type == type && index-- == 0) {
                *id = f->entries[i].id;
                return 0;
            }
    return -1;
}

int res_get_named(uint32_t type, const char *name, ResData *out, int16_t *id)
{
    size_t len = strlen(name);
    for (ResFile *f = chain; f; f = f->next)
        for (int i = 0; i < f->count; i++) {
            const ResEntry *e = &f->entries[i];
            if (e->type != type || !e->name) continue;
            const uint8_t *n = f->bytes + e->name;
            if (n[0] != len || memcmp(n + 1, name, len) != 0) continue;
            const uint8_t *p = f->bytes + e->offset;
            out->size = be32(p);
            out->data = p + 4;
            if (id) *id = e->id;
            return 0;
        }
    return -1;
}
