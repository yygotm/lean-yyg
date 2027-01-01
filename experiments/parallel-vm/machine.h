#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef uint32_t Word;
typedef struct {
    void *host;
    const unsigned char *terms;
    unsigned char *cache;
    const Word *values;
    Word n, stamp, floor, *fuel;
    uint64_t *hits;
    Word (*construct)(void *,Word,Word,Word,Word);
    Word (*variable)(void *,Word,Word,Word);
    void (*slow_step)(void *,Word);
} Machine;
typedef struct {
    Word id,cut,p[4],slot;
    unsigned char pc;
} Frame;
Word execute_tape(Machine *,Frame *,Word,Word);
#ifdef __cplusplus
}
#endif
