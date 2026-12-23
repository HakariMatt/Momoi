#ifndef ARENA_H
#define ARENA_H

#include <stdlib.h>
#include <stddef.h>
// #include <stdbool.h>
#include <string.h>
#include <stdio.h>

typedef enum {
	ARENA_ERR_OK,
	ARENA_ERR_ALLOC,
} arena_err_e;

typedef struct {
    arena_err_e err;
    size_t cap;  // current capacity
    size_t len;  // used bytes

    unsigned char* pos;
    unsigned char* backer;
} arena_t;

static inline void arena_pinit(arena_t* const arena, const size_t n) {
    arena->cap = n;
    arena->backer = (unsigned char*)malloc(arena->cap * sizeof(unsigned char));

    if (!arena->backer) {
        arena->err = ARENA_ERR_ALLOC;
        return;
    }

    arena->pos = arena->backer;
    arena->err = ARENA_ERR_OK;
}

static inline arena_t *arena_init(const size_t n) {
    arena_t* arena = (arena_t*)malloc(sizeof(arena_t));
    if (!arena) {
        return NULL;
    }
    arena_pinit(arena , n);
    return arena;
}

static inline void arena_reset(arena_t *const arena) {
    arena->pos = arena->backer;
    arena->len = 0;
    arena->err = ARENA_ERR_OK;
}

static inline void arena_destroy(arena_t *const arena, const bool free_self) {
    if (!arena) return;

    free(arena->backer);
    *arena = (arena_t){0};

    if (free_self) {
        free(arena);
    }
}

static inline void* arena_alloc(arena_t* const arena, const size_t len) {
    if (len > arena->cap - arena->len) {
        size_t new_cap = arena->cap ? arena->cap : 1;

        while (new_cap - arena->len < len) {
            if (new_cap > SIZE_MAX / 2) {
                new_cap = arena->len + len;
                break;
            }

            new_cap *= 2;
        }

        unsigned char* new_backer =
            (unsigned char*)realloc(arena->backer, new_cap);

        if (!new_backer) {
            arena->err = ARENA_ERR_ALLOC;
            printf("Error: arena_alloc: realloc failed.");
            return NULL;
        }

        arena->backer = new_backer;
        arena->cap = new_cap;
        arena->pos = arena->backer + arena->len;
    }

    void* ret = arena->pos;

    arena->pos += len;
    arena->len += len;

    memset(ret, 0, len);

    arena->err = ARENA_ERR_OK;
    return ret;
}

#endif
