#include <ctype.h>
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "arena.h"

struct diag {
    size_t errors;
};

enum tokenkind {
    T_TRUE,      T_FALSE,     T_NIL,       T_INT,       T_IDENT,
    T_LPAREN,    T_RPAREN,    T_STRING,    T_SEMICOLON, T_COMMA,
    T_PLUS,      T_MINUS,     T_STAR,      T_SLASH,     T_PERCENT,
    T_BANG,      T_TILDE,     T_LT,        T_LTLT,      T_GT,
    T_GTGT,      T_LTEQ,      T_GTEQ,      T_EQ,        T_EQEQ,
    T_BANGEQ,    T_AMPERSAND, T_CARET,     T_BAR,       T_AND,
    T_OR,        T_LBRACE,    T_RBRACE,    T_FN,        T_ARROW,
    T_IF,        T_ELSE,      T_WHILE,
    T_ERROR,     T_EOF,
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
    long long integer;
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


        size_t len = self->pos - start;
        char* buf = calloc(len, 1);
        if (!buf) return TOK(T_ERROR);

        strlcpy(buf, self->source + start, len);
        buf[len-1] = '\0';

        #define CMP(s) (strcmp(buf, (s)) == 0)

        if (CMP("true")) {
            free(buf);
            return TOK(T_TRUE);
        } else if (CMP("false")) {
            free(buf);
            return TOK(T_FALSE);
        } else if (CMP("nil")) {
            free(buf);
            return TOK(T_NIL);
        } else if (CMP("and")) {
            free(buf);
            return TOK(T_AND);
        } else if (CMP("or")) {
            free(buf);
            return TOK(T_OR);
        } else if (CMP("fn")) {
            free(buf);
            return TOK(T_FN);
        } else if (CMP("if")) {
            free(buf);
            return TOK(T_IF);
        } else if (CMP("else")) {
            free(buf);
            return TOK(T_ELSE);
        } else if (CMP("while")) {
            free(buf);
            return TOK(T_WHILE);
        } else {
            free(buf);
            return TOK(T_IDENT);
        }

        #undef CMP
    }

    if (isdigit(self->curr_char)) {
        long long result = 0;
        bool found_digit = false;

        while (isdigit(self->curr_char)) {
            int digit = self->curr_char - '0';
            result = result * 10 + digit;
            lex_advance(self);
            found_digit = true;
        }

        if (!found_digit) {
            error(self->diag, self->filename, line, col, "couldn't parse an integer");
            return TOK(T_ERROR);
        }

        token tok = TOK(T_INT);
        tok.integer = result;
        return tok;
    }

    switch (self->curr_char) {
        case '{':
            lex_advance(self);
            return TOK(T_LBRACE);
        case '}':
            lex_advance(self);
            return TOK(T_RBRACE);
        case '^':
            lex_advance(self);
            return TOK(T_CARET);
        case '|':
            lex_advance(self);
            return TOK(T_BAR);
        case '&':
            lex_advance(self);
            return TOK(T_AMPERSAND);
        case '=':
            lex_advance(self);
            if (self->curr_char == '=') {
                lex_advance(self);
                return TOK(T_EQEQ);
            } else {
                return TOK(T_EQ);
            }
        case '<':
            lex_advance(self);
            if (self->curr_char == '<') {
                lex_advance(self);
                return TOK(T_LTLT);
            } else if (self->curr_char == '=') {
                lex_advance(self);
                return TOK(T_LTEQ);
            } else {
                return TOK(T_LT);
            }
        case '>':
            lex_advance(self);
            if (self->curr_char == '>') {
                lex_advance(self);
                return TOK(T_GTGT);
            } else if (self->curr_char == '=') {
                lex_advance(self);
                return TOK(T_GTEQ);
            } else {
                return TOK(T_GT);
            }
        case '+':
            lex_advance(self);
            return TOK(T_PLUS);
        case '-':
            lex_advance(self);
            if (self->curr_char == '>') {
                lex_advance(self);
                return TOK(T_ARROW);
            } else {
                return TOK(T_MINUS);
            }
        case '*':
            lex_advance(self);
            return TOK(T_STAR);
        case '/':
            lex_advance(self);
            return TOK(T_SLASH);
        case '%':
            lex_advance(self);
            return TOK(T_PERCENT);
        case '!':
            lex_advance(self);
            if (self->curr_char == '=') {
                lex_advance(self);
                return TOK(T_BANGEQ);
            }
            return TOK(T_BANG);
        case '~':
            lex_advance(self);
            return TOK(T_TILDE);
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
    L_INT,
    L_BOOL,
    L_NIL,
};

struct ast_string {
    string_view string;
};

struct ast_literal_expr {
    enum literal_type type;
    union {
        struct ast_string string;
        long long integer;
        bool boolean;
    };
};

struct ast_ident_expr {
    string_view name;
};

enum binop {
    BOP_PLUS,    BOP_MINUS,   BOP_MUL,     BOP_DIV,
    BOP_MOD,     BOP_LSH,     BOP_RSH,     BOP_LT,
    BOP_GT,      BOP_LEQ,     BOP_GEQ,     BOP_EQ,
    BOP_NEQ,     BOP_BIT_AND, BOP_BIT_XOR, BOP_BIT_OR,
    BOP_LOG_AND, BOP_LOG_OR,  BOP_COUNT
};
struct ast_binary_expr {
    enum binop op;
    struct ast_expr* lhs;
    struct ast_expr* rhs;
};

enum unop { UOP_NEG, UOP_NOT, UOP_BIT_NEG };
struct ast_unary_expr {
    enum unop op;
    struct ast_expr* operand;
};

struct ast_ass_expr {
    struct ast_expr* target;
    struct ast_expr* value;
};

struct ast_block_expr {
    struct ast_expr* exprs;
};

struct ast_param {
    struct ast_ident_expr ident;
    struct ast_param* next;
};

struct ast_function_expr {
    struct ast_param* argv;
    size_t argc;
    struct ast_expr* body;
};

struct ast_if_expr {
    struct ast_expr* condition;
    struct ast_expr* truth_branch;
    struct ast_expr* false_branch;
};

struct ast_while_expr {
    struct ast_expr* condition;
    struct ast_expr* body;
};

enum ast_expr_type {
    E_CALL,    E_LITERAL, E_IDENT,   E_BINARY,
    E_UNARY,   E_ASS,     E_BLOCK,   E_FUNCTION,
    E_IF,      E_WHILE,
};

struct ast_expr {
    enum ast_expr_type type;
    union {
        struct ast_call_expr call;
        struct ast_literal_expr lit;
        struct ast_ident_expr ident;
        struct ast_binary_expr binary;
        struct ast_unary_expr unary;
        struct ast_ass_expr ass;
        struct ast_block_expr block;
        struct ast_function_expr func;
        struct ast_if_expr if_expr;
        struct ast_while_expr while_expr;
    };
    struct ast_expr* next;
    size_t line, col;
    char* file;
};

struct ast_module {
    struct ast_expr* exprs;
};

struct parse_ctx {
    struct lex_ctx lex_ctx;
    token curr_token;
    arena_t* arena;
    struct diag* diag;
};

static bool parse_expr(struct parse_ctx* self, struct ast_expr** out);
static bool parse_statement(struct parse_ctx* self, struct ast_expr** out);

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

static bool parse_block(struct parse_ctx* self, struct ast_expr** out) {
    size_t line = self->curr_token.line;
    size_t col = self->curr_token.col;
    parse_advance(self);

    *out = arena_alloc(self->arena, sizeof(struct ast_expr));
    if (!(*out)) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "parse_block: allocation failed."
        );
        return false;
    }

    struct ast_expr* last = NULL;

    while (self->curr_token.kind != T_RBRACE) {
        if (self->diag->errors) return false;
        if (self->curr_token.kind == T_EOF) {
            error(
                self->diag,
                self->lex_ctx.filename,
                self->curr_token.line,
                self->curr_token.col,
                "expected `}`."
            );
            return false;
        }

        struct ast_expr* expr = NULL;
        if (!parse_statement(self, &expr)) {
            // error("parse_module: expr allocation failed");
            return false;
        }

        if (!(*out)->block.exprs)
            (*out)->block.exprs = expr;
        else
            last->next = expr;

        last = expr;
    }

    (*out)->file = self->lex_ctx.filename;
    (*out)->line = line;
    (*out)->col = col;
    (*out)->type = E_BLOCK;

    parse_advance(self);

    return true;
}

static bool parse_param_list(struct parse_ctx* self, struct ast_param** out, size_t* argc) {
    if (!self || !argc) return false;

    struct ast_param* first = NULL;
    struct ast_param* last = NULL;
    *argc = 0;

    while (self->curr_token.kind != T_RPAREN) {
        struct ast_param* param = arena_alloc(self->arena, sizeof(struct ast_param));
        if (!param) {
            error(
                self->diag,
                self->lex_ctx.filename,
                self->curr_token.line,
                self->curr_token.col,
                "parse_param_list: allocation failed"
            );
            return false;
        }

        if (self->curr_token.kind != T_IDENT) {
            error(
                self->diag,
                self->lex_ctx.filename,
                self->curr_token.line,
                self->curr_token.col,
                "expected an identifier."
            );
            return false;
        }

        param->ident = (struct ast_ident_expr) {.name = self->curr_token.sv};
        parse_advance(self);

        if (!first)
            first = param;
        else
            last->next = param;

        last = param;

        *argc += 1;
        if (!parse_match(self, T_COMMA)) break;
    }

    *out = first;
    return true;
}

static bool parse_function(struct parse_ctx* self, struct ast_expr** out) {
    if (!self) return false;

    parse_advance(self); // fn
    if (!parse_match(self, T_LPAREN)) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "expected `(`."
        );
        return false;
    }

    (*out)->type = E_FUNCTION;

    if (!parse_param_list(self, &(*out)->func.argv, &(*out)->func.argc)) {
        return false;
    }

    if (!parse_match(self, T_RPAREN)) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "expected `)`."
        );
        return false;
    }
    if (!parse_match(self, T_ARROW)) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "expected `->`."
        );
        return false;
    }

    if (!parse_expr(self, &(*out)->func.body)) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "expected expression."
        );
        return false;
    }

    return true;
}

// if_expr = "if" expr expr [ "else" expr ] ;
static bool parse_if(struct parse_ctx* self, struct ast_expr** out) {
    if (!self) return false;

    parse_advance(self); // T_IF

    struct ast_expr* condition = arena_alloc(self->arena, sizeof(struct ast_expr));
    if (!condition) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "parse_if: allocation failed"
        );
        return false;
    }
    if (!parse_expr(self, &condition)) return false;
    (*out)->if_expr.condition = condition;

    struct ast_expr* truth_branch = arena_alloc(self->arena, sizeof(struct ast_expr));
    if (!truth_branch) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "parse_if: allocation failed"
        );
        return false;
    }
    if (!parse_expr(self, &truth_branch)) return false;
    (*out)->if_expr.truth_branch = truth_branch;

    if (self->curr_token.kind == T_ELSE) {
        parse_advance(self);
        struct ast_expr* false_branch = arena_alloc(self->arena, sizeof(struct ast_expr));
        if (!false_branch) {
            error(
                self->diag,
                self->lex_ctx.filename,
                self->curr_token.line,
                self->curr_token.col,
                "parse_if: allocation failed"
            );
            return false;
        }
        if (!parse_expr(self, &false_branch)) return false;
        (*out)->if_expr.false_branch = false_branch;
    }

    (*out)->type = E_IF;
    return true;
}

static bool parse_while(struct parse_ctx* self, struct ast_expr** out) {
    if (!self) return false;

    parse_advance(self); // T_IF

    struct ast_expr* condition = arena_alloc(self->arena, sizeof(struct ast_expr));
    if (!condition) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "parse_while: allocation failed"
        );
        return false;
    }
    if (!parse_expr(self, &condition)) return false;
    (*out)->while_expr.condition = condition;

    struct ast_expr* body = arena_alloc(self->arena, sizeof(struct ast_expr));
    if (!body) {
        error(
            self->diag,
            self->lex_ctx.filename,
            self->curr_token.line,
            self->curr_token.col,
            "parse_while: allocation failed"
        );
        return false;
    }
    if (!parse_expr(self, &body)) return false;
    (*out)->while_expr.body = body;

    (*out)->type = E_WHILE;
    return true;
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
        case T_WHILE: {
            if (!parse_while(self, out)) return false;
            return true;
        }
        case T_IF: {
            if (!parse_if(self, out)) return false;
            return true;
        }
        case T_FN: {
            if (!parse_function(self, out)) return false;
            return true;
        }
        case T_LBRACE: {
            if (!parse_block(self, out)) return false;
            return true;
        } break;
        case T_FALSE:
        case T_TRUE: {
            (*out)->type = E_LITERAL;
            (*out)->lit.type = L_BOOL;
            (*out)->lit.boolean = self->curr_token.kind == T_TRUE;
            parse_advance(self);
            return true;
        }
        case T_NIL: {
            (*out)->type = E_LITERAL;
            (*out)->lit.type = L_NIL;
            parse_advance(self);
            return true;
        }
        case T_INT: {
            (*out)->type = E_LITERAL;
            (*out)->lit.type = L_INT;
            (*out)->lit.integer = self->curr_token.integer;
            parse_advance(self);
            return true;
        }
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
        case T_LPAREN: {
            parse_advance(self); // skip '('
            if (!parse_expr(self, out)) {
                return false;
            }
            if (!parse_match(self, T_RPAREN)) {
                error(
                    self->diag,
                    self->lex_ctx.filename,
                    self->curr_token.line,
                    self->curr_token.col,
                    "expected `)`."
                );
                return false;
            }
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

// unary = ("-" | "!" | "~") unary | postfix ;
static bool parse_unary(struct parse_ctx* self, struct ast_expr** out) {
    if (!self || self->diag->errors) return false;
    size_t line = self->curr_token.line;
    size_t col = self->curr_token.col;

    if (   self->curr_token.kind == T_MINUS
        || self->curr_token.kind == T_BANG
        || self->curr_token.kind == T_TILDE
    ) {
        enum unop op = UOP_NEG;
        switch (self->curr_token.kind) {
            case T_MINUS: op = UOP_NEG; break;
            case T_BANG:  op = UOP_NOT;   break;
            case T_TILDE: op = UOP_BIT_NEG;   break;
            default: {
                error(
                    self->diag,
                    self->lex_ctx.filename,
                    self->curr_token.line,
                    self->curr_token.col,
                    "unexpected token"
                );
                return false;
            }
        }
        parse_advance(self);

        struct ast_expr* operand = NULL;
        struct ast_expr* expr = arena_alloc(self->arena, sizeof(struct ast_expr));
        if (!expr) {
            error(
                self->diag,
                self->lex_ctx.filename,
                self->curr_token.line,
                self->curr_token.col,
                "parse_unary: allocation failed"
            );
            return false;
        }

        if (!parse_unary(self, &operand))
            return false;

        expr->type = E_UNARY;
        expr->unary.operand = operand;
        expr->unary.op = op;
        expr->line = line;
        expr->col = col;

        *out = expr;
        return true;
    }

    if (!parse_postfix(self, out))
        return false;
    else
        return true;
}

typedef bool (subexpr)(struct parse_ctx*, struct ast_expr**);
typedef struct { enum tokenkind t; enum binop b; } token_op_map;

static bool op_lookup(enum tokenkind kind, token_op_map map[], size_t map_len, enum binop* op) {
    for (size_t i = 0; i < map_len; i++) {
        if (map[i].t == kind) {
            if (op) *op = map[i].b;
            return true;
        }
    }
    return false;
}

static bool parse_binary(struct parse_ctx* self, subexpr parser, token_op_map map[], size_t map_len, struct ast_expr** out) {
    if (!self || self->diag->errors) return false;
    size_t line = self->curr_token.line;
    size_t col = self->curr_token.col;

    struct ast_expr* lhs = NULL;
    enum binop op = BOP_LSH;

    if (!parser(self, &lhs)) return false;

    while (op_lookup(self->curr_token.kind, map, map_len, &op)) {
        parse_advance(self);

        struct ast_expr* rhs = NULL;
        if (!parser(self, &rhs)) return false;

        struct ast_expr* bin = arena_alloc(self->arena, sizeof(struct ast_expr));
        if (!bin) {
            error(
                self->diag,
                self->lex_ctx.filename,
                self->curr_token.line,
                self->curr_token.col,
                "parse_binary: allocation failed"
            );
            return false;
        }

        bin->line = line;
        bin->col = col;
        bin->type = E_BINARY;
        bin->binary.op = op;
        bin->binary.lhs = lhs;
        bin->binary.rhs = rhs;

        lhs = bin;
    }

    *out = lhs;
    return true;
}


// factor = unary {("*" | "/" | "%") unary } ;
static bool parse_factor(struct parse_ctx* self, struct ast_expr** out) {

    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_STAR, BOP_MUL}, {T_SLASH, BOP_DIV}, {T_PERCENT, BOP_MOD}};
    if (!parse_binary(self, parse_unary, ops, 3, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}


// term = factor { ("+" | "-") factor } ;
static bool parse_term(struct parse_ctx* self, struct ast_expr** out) {
    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_PLUS, BOP_PLUS}, {T_MINUS, BOP_MINUS}};
    if (!parse_binary(self, parse_factor, ops, 2, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}

// shift = term { ("<<" | ">>")  term } ;
static bool parse_shift(struct parse_ctx* self, struct ast_expr** out) {
    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_LTLT, BOP_LSH}, {T_GTGT, BOP_RSH}};
    if (!parse_binary(self, parse_term, ops, 2, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}

// relational = shift { ( "<" | ">" | "<=" | ">=" ) shift } ;
static bool parse_relational(struct parse_ctx* self, struct ast_expr** out) {
    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_LT, BOP_LT}, {T_GT, BOP_GT}, {T_LTEQ, BOP_LEQ}, {T_GTEQ, BOP_GEQ}};
    if (!parse_binary(self, parse_shift, ops, 4, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}

// equality = relational { ("==" | "!=") relational } ;
static bool parse_equality(struct parse_ctx* self, struct ast_expr** out) {
    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_EQEQ, BOP_EQ}, {T_BANGEQ, BOP_NEQ}};
    if (!parse_binary(self, parse_relational, ops, 2, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}

// bit_and = equality { "&" equality } ;
static bool parse_bit_and(struct parse_ctx* self, struct ast_expr** out) {
    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_AMPERSAND, BOP_BIT_AND}};
    if (!parse_binary(self, parse_equality, ops, 1, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}

// bit_xor = bit_and { "^" bit_and } ;
static bool parse_bit_xor(struct parse_ctx* self, struct ast_expr** out) {
    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_CARET, BOP_BIT_XOR}};
    if (!parse_binary(self, parse_bit_and, ops, 1, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}

// bit_or = bit_xor { "|" bit_xor } ;
static bool parse_bit_or(struct parse_ctx* self, struct ast_expr** out) {
    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_BAR, BOP_BIT_OR}};
    if (!parse_binary(self, parse_bit_xor, ops, 1, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}

// logical_and = bit_or { "and" bit_or } ;
static bool parse_log_and(struct parse_ctx* self, struct ast_expr** out) {
    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_AND, BOP_LOG_AND}};
    if (!parse_binary(self, parse_bit_or, ops, 1, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}

// logical_or = logical_and { "or" logical_and } ;
static bool parse_log_or(struct parse_ctx* self, struct ast_expr** out) {
    struct ast_expr* expr = NULL;
    token_op_map ops[] = {{T_OR, BOP_LOG_OR}};
    if (!parse_binary(self, parse_log_and, ops, 1, &expr)) {
        return false;
    }
    *out = expr;
    return true;
}

// assignment = logical_or ["=" assignment] ;
static bool parse_assignment(struct parse_ctx* self, struct ast_expr** out) {
    if (!self || self->diag->errors) return false;
    size_t line = self->curr_token.line;
    size_t col = self->curr_token.col;

    struct ast_expr* target = NULL;
    if (!parse_log_or(self, &target)) return false;

    if (self->curr_token.kind == T_EQ) {
        parse_advance(self);

        struct ast_expr* ass = arena_alloc(self->arena, sizeof(struct ast_expr));
        if (!ass) {
            error(
                self->diag,
                self->lex_ctx.filename,
                self->curr_token.line,
                self->curr_token.col,
                "parse_assignment: allocation failed"
            );
            return false;
        }

        struct ast_expr* value = NULL;
        if (!parse_assignment(self, &value)) return false;

        ass->file = self->lex_ctx.filename;
        ass->line = line;
        ass->col = col;
        ass->type = E_ASS;
        ass->ass.target = target;
        ass->ass.value = value;
        *out = ass;
        return true;
    }

    *out = target;
    return true;
}

// expr = logical_or ;
static bool parse_expr(struct parse_ctx* self, struct ast_expr** out) {
    if (!self || self->diag->errors) return false;

    if (!parse_assignment(self, out)) {
        // error("parse_expr: parse_postfix returned NULL");
        return false;
    }

    return true;
}

// statement = expr ";" ;
static bool parse_statement(struct parse_ctx* self, struct ast_expr** out) {
    if (!self || self->diag->errors) return false;

    if (!parse_expr(self, out)) return false;

    if (!parse_match(self, T_SEMICOLON)) {
        error(
            self->diag,
            self->curr_token.filename,
            self->curr_token.line,
            self->curr_token.col,
            "expected `;`"
        );
        return false;
    }
    return true;
}

// module = { statement } ;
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
        if (!parse_statement(self, &expr)) {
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
        printf("\033[38;2;64;64;64m|   \033[0m");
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
        case E_WHILE: {
            print_indent(depth);
            printf("While (\n");
            print_indent(depth+1);
            printf("condition:\n");
            print_expr(expr->while_expr.condition, depth+2);
            print_indent(depth+1);
            printf("body:\n");
            print_expr(expr->while_expr.body, depth+2);
            print_indent(depth);
            printf(")\n");
        } break;
        case E_IF: {
            print_indent(depth);
            printf("If (\n");
            print_indent(depth+1);
            printf("condition:\n");
            print_expr(expr->if_expr.condition, depth+2);

            print_indent(depth+1);
            printf("truth:\n");
            print_expr(expr->if_expr.truth_branch, depth+2);

            if (expr->if_expr.false_branch) {
                print_indent(depth+1);
                printf("false:\n");
                print_expr(expr->if_expr.false_branch, depth+2);
            }

            print_indent(depth);
            printf(")\n");
        } break;
        case E_FUNCTION: {
            print_indent(depth);
            printf("Function (\n");

            print_indent(depth+1);
            printf("parameters:\n");
            size_t i = 0;
            for (struct ast_param* e = expr->func.argv; e && i < expr->func.argc; e = e->next) {
                print_indent(depth+2);
                printf("%.*s\n", (int)e->ident.name.len, e->ident.name.start);
            }
            print_indent(depth+1);
            printf("body:\n");
            print_expr(expr->func.body, depth+2);
            print_indent(depth);
            printf(")\n");
        } break;
        case E_BLOCK: {
            print_indent(depth);
            printf("Block {\n");
            for (struct ast_expr* e = expr->block.exprs; e; e = e->next) {
                print_expr(e, depth+1);
            }
            print_indent(depth);
            printf("}\n");
        } break;
        case E_ASS: {
            print_indent(depth);
            printf("Assignment(\n");
            print_indent(depth+1);
            printf("target:\n");
            print_expr(expr->ass.target, depth + 2);
            print_indent(depth+1);
            printf("value:\n");
            print_expr(expr->ass.value, depth + 2);
            print_indent(depth);
            printf(")\n");
        } break;
        case E_UNARY: {
            print_indent(depth);
            printf("Unary(\n");
            print_indent(depth+1);
            printf("op: %d\n", expr->unary.op);
            print_indent(depth+1);
            printf("operand:\n");
            print_expr(expr->unary.operand, depth + 2);
            print_indent(depth);
            printf(")\n");
        } break;
        case E_BINARY: {
            print_indent(depth);
            printf("Binary(\n");
            print_indent(depth+1);
            printf("op: %d\n", expr->binary.op);
            print_indent(depth+1);
            printf("lhs:\n");
            print_expr(expr->binary.lhs, depth + 2);
            if (expr->binary.rhs) {
                print_indent(depth+1);
                printf("rhs:\n");
                print_expr(expr->binary.rhs, depth + 2);
            }
            print_indent(depth);
            printf(")\n");
        } break;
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
            } else if (expr->lit.type == L_INT) {
                printf("Int(%lld)\n", expr->lit.integer);
            } else if (expr->lit.type == L_BOOL) {
                printf("Bool(%s)\n", expr->lit.boolean ? "true" : "false");
            } else if (expr->lit.type == L_NIL) {
                printf("Nil()\n");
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
    struct eval_env* env;
    struct diag diag;
    size_t curr_line;
    size_t curr_col;
    char* curr_file;
};

typedef struct value value;
typedef bool (*builtin)(struct eval_ctx* ctx, int argc, value* argv, value* out);

struct binding {
    string_view name;
    value* value;
    struct binding* next;
};

struct func_param {
    string_view name;
    struct func_param* next;
};

struct function {
    size_t argc;
    struct func_param* argv;
    struct ast_expr* body;
    struct eval_env* env;
};

enum valuetype {
    V_NIL,
    V_STRING,
    V_BUILTIN,
    V_INT,
    V_BOOL,
    V_FN,
    V_COUNT,
};

struct value {
    enum valuetype  type;
    union {
        string_view string;
        builtin     builtin;
        long long   integer;
        bool        boolean;
        struct function func;
    };
    // ref count in future
};

static bool env_create(struct eval_ctx* ctx) {
    if (!ctx) return false;

    struct eval_env* env = arena_alloc(ctx->arena, sizeof(struct eval_env));
    if (!env) {
        error(
            &ctx->diag,
            ctx->curr_file,
            ctx->curr_line,
            ctx->curr_col,
            "env_create: allocation failed"
        );
        return false;
    }

    env->parent = ctx->env;
    ctx->env = env;
    return true;
}

static bool env_pop(struct eval_ctx* ctx) {
    if (!ctx) return false;

    // because environments live in one arena
    // and this arena lives during the whole
    // evaluation, it is gonna stretch the arena like crazy....

    struct eval_env* env = ctx->env->parent;
    ctx->env = env;
    return true;
}

static bool env_search(struct eval_ctx* ctx, string_view name, value** out) {
    if (!ctx) return false;

    for (struct eval_env* env = ctx->env; env; env = env->parent) {
        for (struct binding* bind = env->bindings; bind; bind = bind->next) {
            if (name.len != bind->name.len) continue;
            if (strncmp(bind->name.start, name.start, name.len) == 0) {
                *out = bind->value;
                return true;
            }
        }
    }

    return false;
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


static bool value_to_boolean(value v, value* out) {
    if (!out) return false;

    #define TRUE  (value) {.type = V_BOOL, .boolean = true}
    #define FALSE (value) {.type = V_BOOL, .boolean = false}

    switch (v.type) {
        case V_BOOL: *out = v; return true;
        case V_BUILTIN: *out = TRUE; return true;
        case V_INT: *out = v.integer == 0 ? FALSE : TRUE; return true;
        case V_NIL: *out = FALSE; return true;
        case V_STRING: *out = v.string.len == 0 ? FALSE : TRUE; return true;
        case V_FN: *out = TRUE; return true;
        default: return false;
    }

    #undef TRUE
    #undef FALSE
}

static bool value_to_number(value v, value* out) {
    if (!out) return false;

    switch (v.type) {
        case V_BOOL: *out = (value){.type = V_INT, .integer = v.boolean}; return true;
        case V_INT: *out = v; return true;
        default: return false;
    }
}

static bool common_numeric_type(value a, value b, enum valuetype* out) {
    if (!out) return false;

    value va, vb;
    if (!value_to_number(a, &va) || !value_to_number(b, &vb)) return false;

    *out = V_INT;   // when adding float, gonna need to add a check if any one of them is float
                    // and if yes then return float, else return int
    return true;
}


typedef bool (*f_binop)(struct eval_ctx* ctx, value* a, value* b, value* out);
typedef bool  (*f_unop)(struct eval_ctx* ctx, value* a, value* out);

static bool unop_neg(struct eval_ctx* ctx, value* a, value* out) {
    value v;
    if (!value_to_number(*a, &v)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "not a numeric value");
        return false;
    }
    if (v.type == V_INT) *out = (value) { .type = V_INT, .integer = -v.integer };
    else{ *out = (value) { .type = V_NIL }; return false; }
    return true;
}

static bool unop_not(struct eval_ctx* ctx, value* a, value* out) {
    value v = {0};
    if (!value_to_boolean(*a, &v)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type");
        return false;
    }
    v.boolean = !v.boolean;
    *out = v;
    return true;
}

static bool unop_bit_neg(struct eval_ctx* ctx, value* a, value* out) {
    value v;
    if (!value_to_number(*a, &v)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "not a numeric value");
        return false;
    }
    if (v.type == V_INT) *out = (value) { .type = V_INT, .integer = ~v.integer };
    else return false;
    return true;
}

static bool binop_add(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `+`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer + b->integer };
    else return false;
    return true;
}

static bool binop_sub(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `-`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer - b->integer };
    else return false;
    return true;
}

static bool binop_mul(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `*`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer * b->integer };
    else return false;
    return true;
}

static bool binop_div(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `/`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer / b->integer };
    else return false;
    return true;
}

static bool binop_mod(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `/`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer % b->integer };
    else return false;
    return true;
}

static bool binop_rsh(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `>>`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer >> b->integer };
    else return false;
    return true;
}

static bool binop_lsh(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `<<`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer << b->integer };
    else return false;
    return true;
}

static bool binop_lt(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `<`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_BOOL, .boolean = a->integer < b->integer };
    else return false;
    return true;
}

static bool binop_gt(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `>`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_BOOL, .boolean = a->integer > b->integer };
    else return false;
    return true;
}

static bool binop_geq(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `>=`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_BOOL, .boolean = a->integer >= b->integer };
    else return false;
    return true;
}

static bool binop_leq(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `<=`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_BOOL, .boolean = a->integer <= b->integer };
    else return false;
    return true;
}

static bool binop_eq(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `==`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_BOOL, .boolean = a->integer == b->integer };
    else return false;
    return true;
}

static bool binop_neq(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `!=`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_BOOL, .boolean = a->integer != b->integer };
    else return false;
    return true;
}

static bool binop_bit_and(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `&`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer & b->integer };
    else return false;
    return true;
}

static bool binop_bit_xor(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `&`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer ^ b->integer };
    else return false;
    return true;
}

static bool binop_bit_or(struct eval_ctx* ctx, value* a, value* b, value* out) {
    enum valuetype t;
    if (!common_numeric_type(*a, *b, &t)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported type combination for `&`");
        return false;
    }
    if (t == V_INT) *out = (value) { .type = V_INT, .integer = a->integer | b->integer };
    else return false;
    return true;
}

static bool binop_log_and(struct eval_ctx* ctx, value* a, value* b, value* out) {
    value va, vb;
    if (!value_to_boolean(*a, &va) || !value_to_boolean(*b, &vb)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported types for `and`");
        return false;
    }
    *out = (value){.type = V_BOOL, .boolean = va.boolean && vb.boolean};
    return true;
}

static bool binop_log_or(struct eval_ctx* ctx, value* a, value* b, value* out) {
    value va, vb;
    if (!value_to_boolean(*a, &va) || !value_to_boolean(*b, &vb)) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "unsupported types for `or`");
        return false;
    }
    *out = (value){.type = V_BOOL, .boolean = va.boolean || vb.boolean};
    return true;
}


static bool resolve_place(struct eval_ctx* ctx, struct ast_expr* target, value** out) {
    if (!ctx || !target || !out) return false;

    if (target->type == E_IDENT) {
        value* v;
        if (!env_search(ctx, target->ident.name, &v)) {
            v = arena_alloc(ctx->arena, sizeof(struct value));
            if (!v) {
                error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "resolve_place: allocation failed");
                return false;
            }
            if (!env_add(ctx, ctx->env, target->ident.name, v)) {
                return false;
            }
        }
        *out = v;
        return true;
    } else {
        return false;
    }
}


f_binop binop_functions[] = {
    [BOP_PLUS]    = binop_add,
    [BOP_MINUS]   = binop_sub,
    [BOP_MUL]     = binop_mul,
    [BOP_DIV]     = binop_div,
    [BOP_MOD]     = binop_mod,
    [BOP_RSH]     = binop_rsh,
    [BOP_LSH]     = binop_lsh,
    [BOP_LT]      = binop_lt,
    [BOP_LEQ]     = binop_leq,
    [BOP_GT]      = binop_gt,
    [BOP_GEQ]     = binop_geq,
    [BOP_EQ]      = binop_eq,
    [BOP_NEQ]     = binop_neq,
    [BOP_BIT_AND] = binop_bit_and,
    [BOP_BIT_XOR] = binop_bit_xor,
    [BOP_BIT_OR]  = binop_bit_or,
    [BOP_LOG_AND] = binop_log_and,
    [BOP_LOG_OR]  = binop_log_or,
};

f_unop unop_functions[] = {
    [UOP_NEG]     = unop_neg,
    [UOP_NOT]     = unop_not,
    [UOP_BIT_NEG] = unop_bit_neg,
};

static bool evaluate_expr(struct eval_ctx* ctx, struct ast_expr* expr, value* out);

static bool evaluate_block(struct eval_ctx* ctx, bool new_env, struct ast_expr* expr, value* out) {
    if (!ctx || !expr || !out) return false;

    if (!expr->block.exprs) {
        *out = (value) {
            .type = V_NIL
        };
        return true;
    }

    if (new_env)
        if (!env_create(ctx)) return false;

    value ret;
    for (struct ast_expr* stmt = expr->block.exprs; stmt; stmt = stmt->next) {
        if (!evaluate_expr(ctx, stmt, &ret)) {
            return false;
        }
    }

    if (new_env)
        if (!env_pop(ctx)) return false;

    *out = ret;
    return true;
}

static bool evaluate_function(struct eval_ctx* ctx, value* func, size_t argc, value* argv, value* out) {
    if (!ctx) {
        *out = (value) {.type = V_NIL};
        return false;
    }
    if (func->func.argc != argc) {
        error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "argument count mismatch.");
        *out = (value) {.type = V_NIL};
        return false;
    }

    struct eval_env* caller = ctx->env;
    ctx->env = func->func.env;
    if (!env_create(ctx)) { ctx->env = caller; return false; }

    size_t i = 0;
    for (struct func_param* p = func->func.argv; p && i < argc; p = p->next) {
        if (!env_add(ctx, ctx->env, p->name, &argv[i])) { ctx->env = caller; return false; }
        i++;
    }

    if (func->func.body->type == E_BLOCK) {
        if (!evaluate_block(ctx, false, func->func.body, out)) { ctx->env = caller; return false; }
    } else {
        if (!evaluate_expr(ctx, func->func.body, out)) { ctx->env = caller; return false; }
    }

    if (!env_pop(ctx)) { ctx->env = caller; return false; }
    ctx->env = caller;


    return true;
}

static bool evaluate_expr(struct eval_ctx* ctx, struct ast_expr* expr, value* out) {
    if (!ctx || !expr) {
        *out = (value) {.type = V_NIL};
        return false;
    }

    ctx->curr_file = expr->file;
    ctx->curr_line = expr->line;
    ctx->curr_col = expr->col;

    switch (expr->type) {
        case E_WHILE: {
            value cond;
            if (!evaluate_expr(ctx, expr->while_expr.condition, &cond)) return false;
            if (!value_to_boolean(cond, &cond)) return false;

            value res;
            while (cond.boolean) {
                if (!evaluate_expr(ctx, expr->while_expr.body, &res)) return false;
                if (!evaluate_expr(ctx, expr->while_expr.condition, &cond)) return false;
                if (!value_to_boolean(cond, &cond)) return false;
            }
            *out = res;
            return true;
        }
        case E_IF: {
            value cond;
            if (!evaluate_expr(ctx, expr->if_expr.condition, &cond)) return false;
            if (!value_to_boolean(cond, &cond)) return false;

            value res;
            if (cond.boolean) {
                if (!evaluate_expr(ctx, expr->if_expr.truth_branch, &res)) return false;
            } else {
                if (!evaluate_expr(ctx, expr->if_expr.false_branch, &res)) return false;
            }
            *out = res;
            return true;
        }
        case E_FUNCTION: {
            value func;
            func.type = V_FN;
            func.func.argc = expr->func.argc;

            struct func_param* first = NULL;
            struct func_param* last = NULL;

            for (struct ast_param* p = expr->func.argv; p; p = p->next) {
                struct func_param* param = arena_alloc(ctx->arena, sizeof(struct func_param));
                if (!param) {
                    error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "evaluate_expr->function: allocation failed.");
                    return false;
                }

                param->name = p->ident.name;

                if (!first)
                    first = param;
                else
                    last->next = param;
                last = param;
            }

            func.func.argv = first;
            func.func.body = expr->func.body;
            func.func.env = ctx->env;
            *out = func;
            return true;
        }
        case E_BLOCK: {
            value ret;
            if (!evaluate_block(ctx, true, expr, &ret)) return false;
            *out = ret;
            return true;
        }
        case E_ASS: {
            value* target = NULL;
            value value;
            if (!evaluate_expr(ctx, expr->ass.value, &value)) return false;
            if (!resolve_place(ctx, expr->ass.target, &target)) {
                error(&ctx->diag, ctx->curr_file, ctx->curr_line, ctx->curr_col, "expression is not assignable");
                return false;
            }
            *target = value;
            *out = value;
            return true;
        }
        case E_UNARY: {
            value operand;
            if (!evaluate_expr(ctx, expr->unary.operand, &operand)) {
                return false;
            }
            if (!unop_functions[expr->unary.op](ctx, &operand, out)) {
                return false;
            }
            return true;
        }
        case E_BINARY: {
            value lhs;
            value rhs;
            if (!evaluate_expr(ctx, expr->binary.lhs, &lhs) || !evaluate_expr(ctx, expr->binary.rhs, &rhs)) {
                return false;
            }
            if (!binop_functions[expr->binary.op](ctx, &lhs, &rhs, out)) {
                return false;
            }
            return true;
        }
        case E_LITERAL: {
            switch (expr->lit.type) {
                case L_STRING: {
                    *out = (value){
                        .type = V_STRING,
                        .string = expr->lit.string.string,
                    };
                    return true;
                }
                case L_INT: {
                    *out = (value){
                        .type = V_INT,
                        .integer = expr->lit.integer,
                    };
                    return true;
                }
                case L_BOOL: {
                    *out = (value){
                        .type = V_BOOL,
                        .boolean = expr->lit.boolean,
                    };
                    return true;
                }
                case L_NIL: {
                    *out = (value){
                        .type = V_NIL,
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
            value* val;
            if (!env_search(ctx, expr->ident.name, &val)) {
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
            int argc = expr->call.argc;
            value* argv = arena_alloc(ctx->arena, sizeof(struct value) * argc);
            if (!argv) {
                error(
                    &ctx->diag, expr->file,
                    expr->line, expr->col,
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

            value callee;
            if (!evaluate_expr(ctx, expr->call.callee, &callee)) return false;
            switch (callee.type) {
                case V_BUILTIN: {
                    if (!callee.builtin(ctx, argc, argv, out)) return false;
                    else return true;
                }
                case V_FN: {
                    if (!evaluate_function(ctx, &callee, argc, argv, out)) return false;
                    else return true;
                }
                default: {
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
            }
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
            case V_INT: {
                printf("%lld", argv[i].integer);
            } break;
            case V_BOOL: {
                printf("%s", argv[i].boolean ? "true" : "false");
            } break;
            case V_NIL: {
                printf("(nil)");
            } break;
            case V_FN: {
                printf("(func, argc=%zu, argv=%p)", argv[i].func.argc, argv[i].func.argv);
            } break;
            default:
                break;
        }
    }

    printf("\n");

    *out = (value) {.type = V_NIL};
    return true;
}

struct builtin_def {
    char* name;
    builtin fn;
};

static struct builtin_def builtins[] = {
    {"println", println},
};

static bool register_builtins(struct eval_ctx* ctx, struct eval_env* env) {
    size_t builtins_count = sizeof(builtins) / sizeof(builtins[0]);

    for (size_t i = 0; i < builtins_count; i++) {
        value* value = arena_alloc(ctx->arena, sizeof(struct value));
        if (!value) {
            arena_destroy(ctx->arena, true);
            return false;
        }
        value->type = V_BUILTIN;
        value->builtin = builtins[i].fn;
        if (!env_add(ctx, env,
            (string_view){
                .start = builtins[i].name,
                .len = strlen(builtins[i].name)
            },
            value
        )) return false;
    }
    return true;
}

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

    // struct lex_ctx lexer = {0};
    // lex_init(&lexer, argv[1], text, size, &diag);
    // token tok = {0};
    // while ((tok = lex_next_token(&lexer)).kind != T_EOF && tok.kind != T_ERROR) {
    //     printf("%d |    %.*s\n", tok.kind, tok.sv.len, tok.sv.start);
    // }

    struct parse_ctx parse = {0};
    parse_init(&parse, argv[1], text, size, arena, &diag);
    struct ast_module* module = NULL;
    if (!parse_module(&parse, &module)) {
        arena_destroy(arena, true);
        return 1;
    }
    if (diag.errors > 0) {
        printf("%zu %s produced\n", diag.errors, diag.errors == 1 ? "error" : "errors");
        arena_destroy(arena, true);
        return 1;
    }

    // print_module(module);
    // arena_destroy(arena, true);
    // return 0;

    struct eval_env env = {0};
    struct eval_ctx ctx = {
        .arena = arena,
        .env = &env,
    };
    if (!register_builtins(&ctx, &env)) {
        arena_destroy(arena, true);
        return 1;
    }


    bool res = evaluate_module(&ctx, module);

    arena_destroy(arena, true);
    return res ? 0 : 1;
}
