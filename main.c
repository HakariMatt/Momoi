#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
    size_t line, col;
    char* filename;
    string_view sv;
} token;

struct lex_ctx {
    char* source;
    char* filename;
    int curr_char;
    size_t pos;
    size_t source_size;
    size_t line, col; // 1 based
    bool had_error;
};

static void error(char* file, size_t line, size_t col, const char* msg) {
    printf("%s:%zu:%zu: error: %s\n", file, line, col, msg);
}

static void lex_advance(struct lex_ctx* self) {
    if (!self) return;
    if (self->pos >= self->source_size){ self->curr_char = EOF; return; }
    self->curr_char = self->source[self->pos++];
    if (self->curr_char == '\n') {
        self->line += 1;
        self->col = 1;
    } else {
        self->col += 1;
    }
}

static void lex_init(struct lex_ctx* self, char* filename, char* source, size_t source_size) {
    if (!self || !source || source_size <= 0) return;
    self->source = source;
    self->filename = filename;
    self->source_size = source_size;
    self->pos = 0;
    self->line = 1;
    self->col = 1;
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
    size_t line = self->line;
    size_t col = self->col;
    #define TOK(k) (token){                \
        .kind = (k),                       \
        .sv = (string_view) {              \
            .start = self->source + start, \
            .len = self->pos - start - 1   \
        },                                 \
        .line = line,                      \
        .col = col,                        \
        .filename = self->filename         \
    }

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
                    error(self->filename, line, col, "unterminated string.");
                    self->had_error = true;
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
            error(self->filename, line, col, "Unexpected character");
            self->had_error = true;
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
    int argc;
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
    size_t line, col;
    char* file;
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

    size_t line = self->lex_ctx.line;
    size_t col = self->lex_ctx.col;

    struct ast_expr* expr = arena_alloc(self->arena, sizeof(ast_expr));
    if (!expr) {
        // error("parse_primary: expr allocation failed");
        return NULL;
    }

    expr->line = line;
    expr->col = col;
    expr->file = self->lex_ctx.filename;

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
static struct ast_arg* parse_arg_list(struct parse_ctx* self, int* argc) {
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

        *argc += 1;
        if (!parse_match(self, T_COMMA)) break;
    }

    return first;
}

// call = "(" [arg_list] ")" ;
static struct ast_expr* parse_call(struct parse_ctx* self, struct ast_expr* callee) {
    size_t line = self->lex_ctx.line;
    size_t col = self->lex_ctx.col;

    struct ast_expr* expr = arena_alloc(self->arena, sizeof(struct ast_expr));
    if (!expr) {
        // error("parse_call: expr allocation failed");
        return NULL;
    }

    expr->type = E_CALL;
    expr->call.callee = callee;
    expr->line = line;
    expr->col = col;
    expr->file = self->lex_ctx.filename;

    parse_advance(self); // skip the '('

    if (self->curr_token.kind != T_RPAREN) {
        expr->call.args = parse_arg_list(self, &expr->call.argc);
    }

    if (!parse_expect(self, T_RPAREN)) {
        error(expr->file, self->curr_token.line, self->curr_token.col, "Expected `)`");
        return NULL;
    }
    return expr;
}

// postfix = primary { call } ;
static struct ast_expr* parse_postfix(struct parse_ctx* self) {
    size_t line = self->lex_ctx.line;
    size_t col = self->lex_ctx.col;

    struct ast_expr* expr = parse_primary(self);
    if (!expr) {
        // error("parse_postfix: parse_primary returned NULL");
        return NULL;
    }

    expr->line = line;
    expr->col = col;
    expr->file = self->lex_ctx.filename;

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
    size_t line = self->lex_ctx.line;
    size_t col = self->lex_ctx.col;

    struct ast_expr* expr = parse_postfix(self);
    if (!expr) {
        // error("parse_expr: parse_postfix returned NULL");
        return NULL;
    }

    expr->line = line;
    expr->col = col;
    expr->file = self->lex_ctx.filename;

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

static void parse_init(struct parse_ctx* self, char* filename, char* source, size_t source_size, arena_t* arena) {
    if (!self || !source) return;
    self->lex_ctx = (struct lex_ctx) {0};
    lex_init(&self->lex_ctx, filename, source, source_size);
    self->curr_token = lex_next_token(&self->lex_ctx);
    self->arena = arena;
}


// Printer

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
            print_indent(depth + 1);
            printf("argc: %d\n", expr->call.argc);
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


// Interpreter

struct eval_env {
    struct binding* bindings;
    struct eval_env* parent;
};

struct eval_ctx {
    arena_t* arena;
    struct eval_env* global_env;
};

typedef struct value value;
typedef value (*builtin)(struct eval_ctx* ctx, int argc, value* argv);

struct binding {
    string_view name;
    value* value;
    struct binding* next;
};

enum valuetype {
    V_NIL,
    V_STRING,
    V_BUILTIN,
};

struct value {
    enum valuetype type;
    union {
        string_view string;
        builtin builtin;
    };
    // ref count in future
};

static value* env_search( struct eval_env* env, string_view name) {
    if (!env) return NULL;

    for (struct binding* bind = env->bindings; bind; bind = bind->next) {
        if (name.len != bind->name.len) continue;
        if (strncmp(bind->name.start, name.start, name.len) == 0) {
            return bind->value;
        }
    }

    return NULL;
}

static bool env_add(struct eval_ctx* ctx, struct eval_env* env, string_view name, value* value) {
    if (!env || !ctx) return false;

    struct binding* bind = arena_alloc(ctx->arena, sizeof(struct binding));
    if (!bind) return false;

    *bind = (struct binding) {
        .name = name,
        .value = value,
        .next = NULL,
    };

    if (!env->bindings) {
        env->bindings = bind;
        return true;
    }

    struct binding* last = env->bindings;
    while (last->next) {
        last = last->next;
    }

    last->next = bind;
    return true;
}

static value evaluate_expr(struct eval_ctx* ctx, struct ast_expr* expr) {
    if (!ctx || !expr) return (value) {.type = V_NIL};

    switch (expr->type) {
        case E_LITERAL: {
            switch (expr->lit.type) {
                case L_STRING: {
                    return (value){
                        .type = V_STRING,
                        .string = expr->lit.string.string,
                    };
                } break;
                default:
                    return (value) {.type = V_NIL};
            }
        } break;
        case E_IDENT: {
            value* val = env_search(ctx->global_env, expr->ident.name);
            if (!val) {
                error(expr->file, expr->line, expr->col, "Undefined identifier");
                return (value) {.type = V_NIL};
            }
            return *val;
        } break;
        case E_CALL: {
            value callee = evaluate_expr(ctx, expr->call.callee);
            if (callee.type != V_BUILTIN) {
                error(expr->file, expr->line, expr->col, "Cannot call");
                return (value) {.type = V_NIL};
            }
            int argc = expr->call.argc;
            value* argv = arena_alloc(ctx->arena, sizeof(struct value) * argc);
            if (!argv) {
                error(expr->file, expr->line, expr->col, "evaluate_expr, case E_CALL: allocation failed");
                return (value) {.type = V_NIL};
            }
            int i = 0;
            for (struct ast_arg* arg = expr->call.args; arg && i < argc; arg = arg->next, i++) {
                argv[i] = evaluate_expr(ctx, arg->arg);
            }
            return callee.builtin(ctx, argc, argv);
        } break;
        default:
            // UNREACHABLE
            break;
    }
}

static void evaluate_module(struct eval_ctx* ctx, struct ast_module* mod) {
    if (!ctx || !mod) return;

    for (struct ast_expr* expr = mod->exprs; expr; expr = expr->next) {
        evaluate_expr(ctx, expr);
    }
}


// Built-in functions

static char* builtins[] = {
    "println",
};

value println(struct eval_ctx* ctx, int argc, value* argv) {
    if (!ctx || argc == 0) return (value) {.type = V_NIL};

    for (int i = 0; i < argc; i++) {
        switch (argv[i].type) {
            case V_STRING: {
                printf("%.*s", (int)argv[i].string.len, argv[i].string.start);
            } break;
            default:
                break;
        }
    }

    printf("\n");

    return (value) {.type = V_NIL};
}

// Main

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
    parse_init(&parse, argv[1], text, size, arena);
    struct ast_module* module = parse_module(&parse);
    if (!module) {
        arena_destroy(arena, true);
        return 1;
    }

    if (parse.had_error) {
        arena_destroy(arena, true);
        return 1;
    }

    // print_module(module);

    struct eval_env env = {0};
    struct eval_ctx ctx = {
        .arena = arena,
        .global_env = &env,
    };

    value* value = arena_alloc(arena, sizeof(struct value));
    if (!value) {
        arena_destroy(arena, true);
        return 1;
    }
    value->type = V_BUILTIN;
    value->builtin = println;
    env_add(&ctx, &env,
        (string_view){
            .start = builtins[0],
            .len = strlen(builtins[0])
        },
        value
    );

    // for (struct binding* bind = env.bindings; bind; bind = bind->next) {
    //     printf("%.*s | %d\n", (int)bind->name.len, bind->name.start, bind->value->type);
    // }

    evaluate_module(&ctx, module);

    arena_destroy(arena, true);
    return 0;
}
