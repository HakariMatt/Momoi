#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arena.h"

struct diag {
    size_t errors;
};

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
    struct diag* diag;
};

static void error(struct diag* diag, char* file, size_t line, size_t col, const char* msg) {
    printf("%s:%zu:%zu: error: %s\n", file, line, col, msg);
    diag->errors += 1;
}

static void lex_advance(struct lex_ctx* self) {
    if (!self) return;
    if (self->pos >= self->source_size){ self->curr_char = EOF; self->pos++; return; }
    if (self->curr_char == '\n') {
        self->line += 1;
        self->col = 1;
    } else {
        self->col += 1;
    }
    self->curr_char = self->source[self->pos++];
}

static void lex_init(struct lex_ctx* self, char* filename, char* source, size_t source_size, struct diag* diag) {
    if (!self || !source || source_size <= 0) return;
    self->source = source;
    self->filename = filename;
    self->source_size = source_size;
    self->pos = 0;
    self->line = 1;
    lex_advance(self);
    self->col = 1;
    self->diag = diag;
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
                    error(self->diag, self->filename, line, col, "unterminated string.");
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
            error(self->diag, self->filename, line, col, "Unexpected character");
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
    struct diag* diag;
};

static bool parse_expr(struct parse_ctx* self, struct ast_expr** out);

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

// primary = IDENT | LITERAL ;
static bool parse_primary(struct parse_ctx* self, struct ast_expr** out) {
    if (!self) return false;
    if (self->diag->errors) return false;

    size_t line = self->curr_token.line;
    size_t col = self->curr_token.col;

    *out = arena_alloc(self->arena, sizeof(ast_expr));
    if (!out) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "parse_primary: expr allocation failed"
        );
        return false;
    }

    (*out)->line = line;
    (*out)->col = col;
    (*out)->file = self->lex_ctx.filename;

    switch (self->curr_token.kind) {
        case T_IDENT: {
            (*out)->type = E_IDENT;
            (*out)->ident.name = self->curr_token.sv;
            parse_advance(self);
            return true;
        }
        case T_STRING: {
            (*out)->type = E_LITERAL;
            (*out)->lit.type = L_STRING;
            (*out)->lit.string.string = self->curr_token.sv;
            parse_advance(self);
            return true;
        }
        default: {
            error(
                self->diag,
                self->lex_ctx.filename,
                self->curr_token.line,
                self->curr_token.col,
                "unexpected token"
            );
            return false;
        } break;
    }
}

// arg_list = arg {"," arg} ;
// arg = expr ;
static bool parse_arg_list(struct parse_ctx* self, int* argc, struct ast_arg** out) {
    if (!self || self->diag->errors) return false;
    struct ast_arg* first = NULL;
    struct ast_arg* last = NULL;

    while (!self->diag->errors) {
        struct ast_arg* expr = arena_alloc(self->arena, sizeof(struct ast_arg));
        if (!expr) {
            error(
                self->diag,
                self->lex_ctx.filename,
                self->curr_token.line,
                self->curr_token.col,
                "parse_arg_list: arg allocation failed"
            );
            return false;
        }

        if (!parse_expr(self, &expr->arg)) {
            // error("parse_arg_list: parse_expr returned NULL");
            return false;
        }

        if (!first)
            first = expr;
        else
            last->next = expr;

        last = expr;

        *argc += 1;
        if (!parse_match(self, T_COMMA)) break;
    }

    *out = first;
    return true;
}

// call = "(" [arg_list] ")" ;
static bool parse_call(struct parse_ctx* self, struct ast_expr* callee, struct ast_expr** out) {
    if (!self || self->diag->errors) return false;
    size_t line = self->curr_token.line;
    size_t col = self->curr_token.col;
    struct ast_expr* callee_ = callee;
    *out = arena_alloc(self->arena, sizeof(struct ast_expr));
    if (!*out) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "parse_call: expr allocation failed"
        );
        return false;
    }

    (*out)->type = E_CALL;
    (*out)->call.callee = callee_;
    (*out)->line = line;
    (*out)->col = col;
    (*out)->file = self->lex_ctx.filename;

    parse_advance(self); // skip the '('

    if (self->curr_token.kind != T_RPAREN) {
         if(!parse_arg_list(self, &(*out)->call.argc, &(*out)->call.args)) {
             return false;
         }
    }

    if (!parse_match(self, T_RPAREN)) {
        error(
            self->diag,
            (*out)->file,
            self->curr_token.line,
            self->curr_token.col,
            "Expected `)`"
        );
        return false;
    }
    return true;
}

// postfix = primary { call } ;
static bool parse_postfix(struct parse_ctx* self, struct ast_expr** out) {
    if (!self || self->diag->errors) return false;
    if (!parse_primary(self, out)) {
        // error("parse_postfix: parse_primary returned NULL");
        return false;
    }

    while (self->curr_token.kind == T_LPAREN) {
        if (!parse_call(self, *out, out)) {
            // error("parse_postfix: parse_call returned NULL");
            return false;
        }
    }
    return true;
}

// expr = postfix ;
static bool parse_expr(struct parse_ctx* self, struct ast_expr** out) {
    if (!self || self->diag->errors) return false;

    if (!parse_postfix(self, out)) {
        // error("parse_expr: parse_postfix returned NULL");
        return false;
    }

    return true;
}

// module = { expr } ;
static bool parse_module(struct parse_ctx* self, struct ast_module** out) {
    if (!self || self->diag->errors) return false;
    *out = arena_alloc(self->arena, sizeof(struct ast_module));
    if (!*out) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "parse_module: module allocation failed"
        );
        return false;
    }

    struct ast_expr* last = NULL;

    while (self->curr_token.kind != T_EOF) {
        if (self->diag->errors) {
            break;
        }
        struct ast_expr* expr = NULL;
        if (!parse_expr(self, &expr)) {
            // error("parse_module: expr allocation failed");
            return false;
        }

        if (!(*out)->exprs)
            (*out)->exprs = expr;
        else
            last->next = expr;

        last = expr;
    }

    return true;
}

static void parse_init(struct parse_ctx* self, char* filename, char* source, size_t source_size, arena_t* arena, struct diag* diag) {
    if (!self || !source) return;
    self->lex_ctx = (struct lex_ctx) {0};
    lex_init(&self->lex_ctx, filename, source, source_size, diag);
    self->curr_token = lex_next_token(&self->lex_ctx);
    self->arena = arena;
    self->diag = diag;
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
    struct diag diag;
};

typedef struct value value;
typedef bool (*builtin)(struct eval_ctx* ctx, int argc, value* argv, value* out);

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

static bool evaluate_expr(struct eval_ctx* ctx, struct ast_expr* expr, value* out) {
    if (!ctx || !expr) {
        *out = (value) {.type = V_NIL};
        return false;
    }

    switch (expr->type) {
        case E_LITERAL: {
            switch (expr->lit.type) {
                case L_STRING: {
                    *out = (value){
                        .type = V_STRING,
                        .string = expr->lit.string.string,
                    };
                    return true;
                }
                default: {
                    *out = (value) {.type = V_NIL};
                    return false;
                }
            }
        }
        case E_IDENT: {
            value* val = env_search(ctx->global_env, expr->ident.name);
            if (!val) {
                error(
                    &ctx->diag,
                    expr->file,
                    expr->line,
                    expr->col,
                    "Undefined identifier"
                );
                *out = (value) {.type = V_NIL};
                return false;
            }
            *out = *val;
            return true;
        }
        case E_CALL: {
            value callee;
            evaluate_expr(ctx, expr->call.callee, &callee);
            if (callee.type != V_BUILTIN) {
                error(
                    &ctx->diag,
                    expr->file,
                    expr->line,
                    expr->col,
                    "the value produced cannot be called"
                );
                *out = (value) {.type = V_NIL};
                return false;
            }
            int argc = expr->call.argc;
            value* argv = arena_alloc(ctx->arena, sizeof(struct value) * argc);
            if (!argv) {
                error(
                    &ctx->diag,
                    expr->file,
                    expr->line,
                    expr->col,
                    "evaluate_expr, case E_CALL: allocation failed"
                );
                *out = (value) {.type = V_NIL};
                return false;
            }
            int i = 0;
            for (struct ast_arg* arg = expr->call.args; arg && i < argc; arg = arg->next, i++) {
                if(!evaluate_expr(ctx, arg->arg, &argv[i])) {
                    return false;
                }
            }
            if (!callee.builtin(ctx, argc, argv, out)) {
                return false;
            }
            return true;
        } break;
        default:
            // UNREACHABLE
            *out = (struct value) {.type = V_NIL};
            return false;
    }
}

static bool evaluate_module(struct eval_ctx* ctx, struct ast_module* mod) {
    if (!ctx || !mod) return false;

    for (struct ast_expr* expr = mod->exprs; expr; expr = expr->next) {
        value val;
        if (!evaluate_expr(ctx, expr, &val)) {
            return false;
        }
    }

    return true;
}


// Built-in functions

static char* builtins[] = {
    "println",
};

bool println(struct eval_ctx* ctx, int argc, value* argv, value* out) {
    if (!ctx || argc == 0) {
        *out = (value) {.type = V_NIL};
        return false;
    }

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

    *out = (value) {.type = V_NIL};
    return true;
}

// Main

int main(int argc, char** argv) {

    #define CLEANUP_RET(f, e) do { fclose((f)); return (e); } while(0)
    #define CLEANUP_ARENA_RET(a, f, e) do { arena_destroy((a), true); fclose((f)); return (e); } while(0)

    if (argc < 2) return 1;
    FILE* f = fopen(argv[1], "r");
    if (!f) return 1;

    if (fseek(f, 0, SEEK_END) != 0) CLEANUP_RET(f, 1);
    ssize_t size = ftell(f);
    if (size == -1) CLEANUP_RET(f, 1);
    if (fseek(f, 0, SEEK_SET) != 0) CLEANUP_RET(f, 1);

    arena_t* arena = arena_init(64*1024*1024);
    if (!arena) CLEANUP_RET(f, 1);

    char* text = arena_alloc(arena, size);
    if (!text) CLEANUP_ARENA_RET(arena, f, 1);

    if (fread(text, 1, size, f) != (size_t)size) CLEANUP_ARENA_RET(arena, f, 1);
    fclose(f);


    struct diag diag = {0};

    struct parse_ctx parse = {0};
    parse_init(&parse, argv[1], text, size, arena, &diag);
    struct ast_module* module = NULL;
    parse_module(&parse, &module);
    if(diag.errors > 0) {
        printf("%zu %s produced\n", diag.errors, diag.errors == 1 ? "error" : "errors");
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
