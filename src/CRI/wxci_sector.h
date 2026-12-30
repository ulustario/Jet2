#ifndef JET2_WXCI_SECTOR_H
#define JET2_WXCI_SECTOR_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// La lettura CRI e' in settori. Solo l'ultimo settore puo' essere corto.
// Il padding non appartiene al file: non lasciarvi dati precedenti.
static inline int jet2_wxci_complete(void *buf, int32_t fileBytes, int32_t offset,
                                    int32_t requested, uint32_t received) {
    if (!buf || fileBytes < 0 || offset < 0 || offset >= fileBytes || requested <= 0)
        return 0;
    uint32_t expected = (uint32_t)(fileBytes - offset);
    if (expected > (uint32_t)requested) expected = (uint32_t)requested;
    if (received != expected) return 0;
    memset((unsigned char*)buf + received, 0, (size_t)requested - received);
    return 1;
}
// Evita che percorsi da metadata o nomi esterni eccedano lo slot CRI.
static inline int jet2_wxci_path(char *out, size_t cap, const char *root, const char *name) {
    if (!out || !cap || !root || !name) return 0;
    size_t r = strlen(root), n = strlen(name);
    if (r >= cap || n >= cap - r) return 0;
    memcpy(out, root, r);
    memcpy(out + r, name, n + 1);
    return 1;
}
#endif
