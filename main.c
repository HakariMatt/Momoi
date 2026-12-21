#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include "arena.h"

enum tokenkind {
    T_IDENT,
    T_LPAREN,
    T_RPAREN,
    T_STRING,
    T_SEMICOLON,
    T_ERROR,
    T_EOF,
};

typedef struct {
    char* start;
    size_t len;
} string_view;

typedef struct {
    enum tokenkind kind;
    // size_t line, col;
    string_view sv;
} token;

struct lex_ctx {
    char* source;
    int curr_char;
    size_t pos;
    size_t source_size;
    // size_t line, col;
};

static void error(const char* msg) {
    printf("Error: %s\n", msg);
}

static void lex_advance(struct lex_ctx* self) {
    if (!self) return;
    if (self->pos >= self->source_size){ self->curr_char = EOF; return; }
    self->curr_char = self->source[self->pos++];
}

static void lex_init(struct lex_ctx* self, char* source, size_t source_size) {
    if (!self || !source || source_size <= 0) return;
    self->source = source;
    self->source_size = source_size;
    self->pos = 0;
    lex_advance(self);
}

static void lex_skip_whitespace(struct lex_ctx* self) {
    if (!self) return;
    while(isspace(self->curr_char)) {
        lex_advance(self);
    }
}

static token lex_next_token(struct lex_ctx* self) {
    lex_skip_whitespace(self);

    size_t start = self->pos-1;
    #define TOK(k) (token){.kind = (k), .sv = (string_view) { .start = self->source + start, .len = self->pos - start - 1}}

    if (self->curr_char == EOF) return TOK(T_EOF);

    if (isalpha(self->curr_char) || self->curr_char == '_') {
        // parse IDENT or keyword
        while (isalnum(self->curr_char) || self->curr_char == '_') {
            lex_advance(self);
        }
        return TOK(T_IDENT);
    }

    switch (self->curr_char) {
        case '(':
            lex_advance(self);
            return TOK(T_LPAREN);
        case ')':
            lex_advance(self);
            return TOK(T_RPAREN);
        case '"':
            lex_advance(self);
            while (self->curr_char != '"') {
                if (self->curr_char == EOF) {
                    error("unterminated string.");
                    return TOK(T_ERROR);
                }
                lex_advance(self);
            }
            start += 1;
            token t = TOK(T_STRING);
            lex_advance(self); // last '"'
            return t;
        case ';':
            lex_advance(self);
            return TOK(T_SEMICOLON);
        default:
            lex_advance(self);
            error("Unexpected character");
            return TOK(T_ERROR);
    }

    #undef TOK
}

// struct ast_decl {
//     struct ast_decl* decl;
// };

typedef struct ast_expr ast_expr;

struct ast_arg {
    ast_expr* arg;
    struct ast_arg* next;
};

struct ast_call_expr {
    ast_expr* callee;
    struct ast_arg* args;
};

enum literal_type {
    L_STRING,
};

struct ast_string {
    string_view string;
};

struct ast_literal_expr {
    enum literal_type type;
    union {
        struct ast_string string;
    };
};

struct ast_ident_expr {
    string_view name;
};

enum ast_expr_type {
    E_CALL,
    E_LITERAL,
    E_IDENT,
};

struct ast_expr {
    enum ast_expr_type type;
    union {
        struct ast_call_expr call;
        struct ast_literal_expr lit;
        struct ast_ident_expr ident;
    };
    struct ast_expr* next;
};

struct ast_module {
    // struct ast_decl* decls;
    struct ast_expr* exprs;
};

struct parse_ctx {
    struct lex_ctx lex_ctx;
    token curr_token;
    arena_t* arena;
};

static void parse_module(struct parse_ctx* self) {
    // uuhhh... ehhhhhh
}

static void parse_init(struct parse_ctx* self, char* source, size_t source_size, arena_t* arena) {
    if (!self || !source) return;
    self->lex_ctx = (struct lex_ctx) {0};
    lex_init(&self->lex_ctx, source, source_size);
    self->curr_token = lex_next_token(&self->lex_ctx);
    self->arena = arena;
}

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    FILE* f = fopen(argv[1], "r");
    if (!f) return 1;

    fseek(f, 0, SEEK_END);
    size_t size = ftell(f);
    fseek(f, 0, SEEK_SET);

    arena_t* arena = arena_init(64*1024*1024);
    if (!arena) {
        fclose(f);
        return 1;
    }

    char* content = arena_alloc(arena, size);
    if (!content) {
        fclose(f);
        return 1;
    }

    if (fread(content, 1, size, f) != size) {
        free(content); fclose(f); return 1;
    }
    fclose(f);

    printf("%s\n", content);
    printf("--------------------\n");

    struct lex_ctx lex = {0};
    lex_init(&lex, content, size);
    token t = {0};
    while ((t = lex_next_token(&lex)).kind != T_EOF) {
        if (t.kind == T_ERROR) {
            break;
        }
        printf("%d; %.*s\n", t.kind, (int)t.sv.len, t.sv.start);
    }


    return 0;
}
