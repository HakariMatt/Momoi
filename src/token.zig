pub const TokenKind = enum {
    k_true,    k_false,   nil,       int,       ident,
    l_paren,   r_paren,   string,    semicolon, coma,
    plus,      minus,     star,      slash,     percent,
    bang,      tilde,     lt,        ltlt,      gt,
    gtgt,      lteq,      gteq,      eq,        eqeq,
    bangeq,    ampersand, caret,     pipe,      k_and,
    k_or,      brace_l,   brace_r,   k_fn,      arrow,
    k_if,      k_else,    k_while,   eof,       Error,
};

pub const Token = struct {
    kind: TokenKind,
    lexeme: []const u8,
    integer: i64,
    filename: []const u8,
    line: usize,
    col: usize,

    pub fn make(
        kind: TokenKind,
        lexeme: []const u8,
        integer: i64,
        filename: []const u8,
        line: usize,
        col: usize
    ) Token {
        return .{
            .kind = kind,
            .lexeme = lexeme,
            .integer = integer,
            .filename = filename,
            .line = line, .col = col
        };
    }
};
