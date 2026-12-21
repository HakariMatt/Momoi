#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

enum tokenkind {
    T_ERROR,
    T_EOF,
    T_IDENT,
    T_LPAREN,
    T_RPAREN,
    T_STRING,
    T_SEMICOLON,
};

typedef struct {
    enum tokenkind kind;
    // size_t line, col;
    size_t start, len;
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

static enum tokenkind lex_next_token(struct lex_ctx* self) {
    if (self->curr_char == EOF) return T_EOF;

    if (isalpha(self->curr_char) || self->curr_char == '_') {
        // parse IDENT or keyword
        while (isalnum(self->curr_char) || self->curr_char == '_') {
            lex_advance(self);
        }
        return T_IDENT;
    }

    switch (self->curr_char) {
        case '(':
            lex_advance(self);
            return T_LPAREN;
        case ')':
            lex_advance(self);
            return T_RPAREN;
        case '"':
            lex_advance(self);
            while (self->curr_char != '"') {
                if (self->curr_char == EOF) {
                    error("unterminated string.");
                    return T_ERROR;
                }
                lex_advance(self);
            }
            lex_advance(self); // last '"'
            return T_STRING;
        case ';':
            lex_advance(self);
            return T_SEMICOLON;
        default:
            lex_advance(self);
            return T_ERROR;
    }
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
    enum tokenkind k;
    while ((k = lex_next_token(&lex)) != T_EOF) {
        if (k == T_ERROR) {
            break;
        }
        printf("%d\n", k);
    }


    return 0;
}
