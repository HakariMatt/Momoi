#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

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
    enum tokenkind kind;
    // size_t line, col;
    char* start;
    size_t len;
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
    #define TOK(k) (token){.kind = (k), .start = self->source + start, .len = self->pos - start - 1}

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



int main(int argc, char** argv) {
    if (argc < 2) return 1;
    FILE* f = fopen(argv[1], "r");
    if (!f) return 1;

    fseek(f, 0, SEEK_END);
    size_t size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* content = malloc(size);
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
        printf("%d; %.*s\n", t.kind, (int)t.len, t.start);
    }


    return 0;
}
