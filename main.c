#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/_types/_mode_t.h>
#include "arena.h"

enum tokenkind {
    T_IDENT,
    T_LPAREN,
    T_RPAREN,
    T_STRING,
    T_SEMICOLON,
    T_COMMA,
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
        case ',':
            lex_advance(self);
            return TOK(T_COMMA);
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
    bool had_error;
};

static struct ast_expr* parse_expr(struct parse_ctx* self);

static void parse_advance(struct parse_ctx* self) {
    if (!self) return;
    self->curr_token = lex_next_token(&self->lex_ctx);
}

static bool parse_match(struct parse_ctx* self, enum tokenkind kind) {
    if (!self) return false;
    if (self->curr_token.kind == kind) {
        parse_advance(self);
        return true;
    }
    return false;
}

static bool parse_expect(struct parse_ctx* self, enum tokenkind kind) {
    if (!self) return false;
    if (parse_match(self, kind)) {
        return true;
    }
    self->had_error = true;
    return false;
}

// primary = IDENT | LITERAL ;
static struct ast_expr* parse_primary(struct parse_ctx* self) {
    if (!self) return NULL;

    struct ast_expr* expr = arena_alloc(self->arena, sizeof(ast_expr));
    if (!expr) {
        // error("parse_primary: expr allocation failed");
        return NULL;
    }

    switch (self->curr_token.kind) {
        case T_IDENT: {
            expr->type = E_IDENT;
            expr->ident.name = self->curr_token.sv;
            parse_advance(self);
            return expr;
        }
        case T_STRING: {
            expr->type = E_LITERAL;
            expr->lit.type = L_STRING;
            expr->lit.string.string = self->curr_token.sv;
            parse_advance(self);
            return expr;
        }
        default: break;
    }

    self->had_error = true;
    // error("parse_primary: unexpected token");
    return NULL;
}

// arg_list = arg {"," arg} ;
// arg = expr ;
static struct ast_arg* parse_arg_list(struct parse_ctx* self) {
    struct ast_arg* first = NULL;
    struct ast_arg* last = NULL;

    while (!self->had_error) {
        struct ast_arg* arg = arena_alloc(self->arena, sizeof(struct ast_arg));
        if (!arg) {
            self->had_error = true;
            // error("parse_arg_list: arg allocation failed");
            return NULL;
        }

        arg->arg = parse_expr(self);
        if (!arg->arg) {
            // error("parse_arg_list: parse_expr returned NULL");
            return NULL;
        }

        if (!first)
            first = arg;
        else
            last->next = arg;

        last = arg;

        if (!parse_match(self, T_COMMA)) break;
    }

    return first;
}

// call = "(" [arg_list] ")" ;
static struct ast_expr* parse_call(struct parse_ctx* self, struct ast_expr* callee) {
    struct ast_expr* expr = arena_alloc(self->arena, sizeof(struct ast_expr));
    if (!expr) {
        // error("parse_call: expr allocation failed");
        return NULL;
    }

    expr->type = E_CALL;
    expr->call.callee = callee;

    parse_advance(self); // skip the '('

    if (self->curr_token.kind != T_RPAREN) {
        expr->call.args = parse_arg_list(self);
    }

    if (!parse_expect(self, T_RPAREN)) {
        error("Expected `)`");
        return NULL;
    }
    return expr;
}

// postfix = primary { call } ;
static struct ast_expr* parse_postfix(struct parse_ctx* self) {
    struct ast_expr* expr = parse_primary(self);
    if (!expr) {
        // error("parse_postfix: parse_primary returned NULL");
        return NULL;
    }

    while (self->curr_token.kind == T_LPAREN) {
        expr = parse_call(self, expr);
        if (!expr) {
            // error("parse_postfix: parse_call returned NULL");
            return NULL;
        }
    }
    return expr;
}

// expr = postfix ;
static struct ast_expr* parse_expr(struct parse_ctx* self) {
    struct ast_expr* expr = parse_postfix(self);
    if (!expr) {
        // error("parse_expr: parse_postfix returned NULL");
        return NULL;
    }
    return expr;
}

// module = { expr } ;
static struct ast_module* parse_module(struct parse_ctx* self) {
    struct ast_module* module = arena_alloc(self->arena, sizeof(struct ast_module));
    if (!module) {
        // error("parse_module: module allocation failed");
        return NULL;
    }

    struct ast_expr* last = NULL;

    while (self->curr_token.kind != T_EOF) {
        struct ast_expr* expr = parse_expr(self);
        if (!expr) {
            // error("parse_module: expr allocation failed");
            return NULL;
        }

        if (!module->exprs)
            module->exprs = expr;
        else
            last->next = expr;

        last = expr;
    }

    return module;
}

static void parse_init(struct parse_ctx* self, char* source, size_t source_size, arena_t* arena) {
    if (!self || !source) return;
    self->lex_ctx = (struct lex_ctx) {0};
    lex_init(&self->lex_ctx, source, source_size);
    self->curr_token = lex_next_token(&self->lex_ctx);
    self->arena = arena;
}



static void print_indent(int depth) {
    for (int i = 0; i < depth; i++)
        printf("  ");
}

static void print_sv(string_view sv) {
    printf("%.*s", (int)sv.len, sv.start);
}

static void print_expr(struct ast_expr* expr, int depth) {
    if (!expr) {
        print_indent(depth);
        printf("(null)\n");
        return;
    }

    switch (expr->type) {
        case E_IDENT: {
            print_indent(depth);
            printf("Ident(");
            print_sv(expr->ident.name);
            printf(")\n");
            break;
        }
        case E_LITERAL: {
            print_indent(depth);
            if (expr->lit.type == L_STRING) {
                printf("String(\"");
                print_sv(expr->lit.string.string);
                printf("\")\n");
            } else {
                printf("Literal(?)\n");
            }
            break;
        }
        case E_CALL: {
            print_indent(depth);
            printf("Call(\n");
            print_indent(depth + 1);
            printf("callee:\n");
            print_expr(expr->call.callee, depth + 2);

            print_indent(depth + 1);
            printf("args:\n");
            for (struct ast_arg* a = expr->call.args; a; a = a->next) {
                print_expr(a->arg, depth + 2);
            }
            print_indent(depth);
            printf(")\n");
            break;
        }
        default:
            print_indent(depth);
            printf("UnknownExpr(%d)\n", expr->type);
            break;
    }
}

static void print_module(struct ast_module* module) {
    if (!module) {
        printf("(null module)\n");
        return;
    }

    printf("Module {\n");
    for (struct ast_expr* e = module->exprs; e; e = e->next) {
        print_expr(e, 1);
    }
    printf("}\n");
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

    char* text = arena_alloc(arena, size);
    if (!text) {
        fclose(f);
        return 1;
    }

    if (fread(text, 1, size, f) != size) {
        free(text); fclose(f); return 1;
    }
    fclose(f);

    // printf("%s\n", content);
    // printf("--------------------\n");

    // struct lex_ctx lex = {0};
    // lex_init(&lex, content, size);
    // token t = {0};
    // while ((t = lex_next_token(&lex)).kind != T_EOF) {
    //     if (t.kind == T_ERROR) {
    //         break;
    //     }
    //     printf("%d; %.*s\n", t.kind, (int)t.sv.len, t.sv.start);
    // }

    struct parse_ctx parse = {0};
    parse_init(&parse, text, size, arena);
    struct ast_module* module = parse_module(&parse);
    if (!module) {
        arena_destroy(arena, true);
        return 1;
    }

    print_module(module);

    arena_destroy(arena, true);
    return 0;
}
