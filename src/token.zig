pub const TokenKind = enum {
    int,       ident,     l_paren,   r_paren,   string,
    semicolon, coma,      plus,      minus,     bang,
    tilde,     star,      slash,     percent,   lt,
    ltlt,      lteq,      gt,        gtgt,      gteq,
    ampersand, caret,     pipe,      k_and,     k_or,
    eq,        eqeq,      bangeq,    eof,       Error,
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
