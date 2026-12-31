const std = @import("std");
const tok = @import("token.zig");
const Token = tok.Token;
const TokenKind = tok.TokenKind;

pub const Lexer = struct {
    text: []u8,
    curr_char: ?u8,
    pos: usize,
    filename: []const u8,
    line: usize,
    col: usize,

    pub fn init(text: []u8, filename: []const u8) Lexer {
        var l = Lexer{
            .text = text,
            .filename = filename,
            .pos = 0,
            .line = 1,
            .col = 0,
            .curr_char = null
        };
        l.advance();
        return l;
    }

    fn makeToken(
        self: *Lexer,
        kind: TokenKind,
        int: i64,
        start: usize,
        line: usize,
        col: usize
    ) Token {
        return Token.make(
            kind,
            self.text[start .. self.pos - 1],
            int, self.filename, line, col
        );
    }

    fn advance(self: *Lexer) void {
        if (self.pos >= self.text.len) {
            self.curr_char = null;
            self.pos += 1;
            return;
        }

        if (self.curr_char == '\n') {
            self.line += 1;
            self.col = 1;
        } else {
            self.col += 1;
        }

        self.curr_char = self.text[self.pos];
        self.pos += 1;
    }

    fn skipWhitespace(self: *Lexer) void {
        while (self.curr_char) |c| {
            if (!std.ascii.isWhitespace(c)) break;
            self.advance();
        }
    }

    pub fn nextToken(self: *Lexer) Token {
        self.skipWhitespace();

        const line = self.line;
        const col = self.col;
        const start = self.pos - 1;

        if (self.curr_char == null) {
            return .make(
                .eof, self.text[start .. self.pos - 1],
                0, self.filename, line, col
            );
        }

        if (std.ascii.isAlphabetic(self.curr_char.?) or self.curr_char == '_') {
            while (self.curr_char != null and std.ascii.isAlphanumeric(self.curr_char.?) or self.curr_char == '_') {
                self.advance();
            }

            const lexeme = self.text[start .. self.pos - 1];
            if (std.mem.eql(u8, "and", lexeme)) {
                return self.makeToken(.k_and, 0, start, line, col);
            } else if (std.mem.eql(u8, "or", lexeme)) {
                return self.makeToken(.k_or, 0, start, line, col);
            } else if (std.mem.eql(u8, "false", lexeme)) {
                return self.makeToken(.k_false, 0, start, line, col);
            } else if (std.mem.eql(u8, "true", lexeme)) {
                return self.makeToken(.k_true, 0, start, line, col);
            } else if (std.mem.eql(u8, "nil", lexeme)) {
                return self.makeToken(.nil, 0, start, line, col);
            } else if (std.mem.eql(u8, "fn", lexeme)) {
                return self.makeToken(.k_fn, 0, start, line, col);
            } else if (std.mem.eql(u8, "if", lexeme)) {
                return self.makeToken(.k_if, 0, start, line, col);
            } else if (std.mem.eql(u8, "else", lexeme)) {
                return self.makeToken(.k_else, 0, start, line, col);
            } else if (std.mem.eql(u8, "while", lexeme)) {
                return self.makeToken(.k_while, 0, start, line, col);
            } else {
                return self.makeToken(.ident, 0, start, line, col);
            }
        }

        if (std.ascii.isDigit(self.curr_char.?)) {
            while (std.ascii.isDigit(self.curr_char.?)) {
                self.advance();
            }

            const buf = self.text[start .. self.pos - 1];
            const integer = std.fmt.parseInt(i64, buf, 0) catch |err| {
                std.log.err("nextToken->isDigit: {}", .{err});
                return self.makeToken(.Error, 0, start, line, col);
            };
            return self.makeToken(.int, integer, start, line, col);
        }

        switch (self.curr_char.?) {
            '{' => {
                self.advance();
                return self.makeToken(.brace_l, 0, start, line, col);
            },
            '}' => {
                self.advance();
                return self.makeToken(.brace_r, 0, start, line, col);
            },
            '^' => {
                self.advance();
                return self.makeToken(.caret, 0, start, line, col);
            },
            '|' => {
                self.advance();
                return self.makeToken(.pipe, 0, start, line, col);
            },
            '&' => {
                self.advance();
                return self.makeToken(.ampersand, 0, start, line, col);
            },
            '=' => {
                self.advance();
                if (self.curr_char == '=') {
                    self.advance();
                    return self.makeToken(.eqeq, 0, start, line, col);
                }
                return self.makeToken(.eq, 0, start, line, col);
            },
            '<' => {
                self.advance();
                if (self.curr_char == '<') {
                    self.advance();
                    return self.makeToken(.ltlt, 0, start, line, col);
                }
                if (self.curr_char == '=') {
                    self.advance();
                    return self.makeToken(.lteq, 0, start, line, col);
                }
                return self.makeToken(.lt, 0, start, line, col);
            },
            '>' => {
                self.advance();
                if (self.curr_char == '>') {
                    self.advance();
                    return self.makeToken(.gtgt, 0, start, line, col);
                }
                if (self.curr_char == '=') {
                    self.advance();
                    return self.makeToken(.gteq, 0, start, line, col);
                }
                return self.makeToken(.gt, 0, start, line, col);
            },
            '+' => {
                self.advance();
                return self.makeToken(.plus, 0, start, line, col);
            },
            '-' => {
                self.advance();
                if (self.curr_char == '>') {
                    self.advance();
                    return self.makeToken(.arrow, 0, start, line, col);
                }
                return self.makeToken(.minus, 0, start, line, col);
            },
            '*' => {
                self.advance();
                return self.makeToken(.star, 0, start, line, col);
            },
            '/' => {
                self.advance();
                return self.makeToken(.slash, 0, start, line, col);
            },
            '%' => {
                self.advance();
                return self.makeToken(.percent, 0, start, line, col);
            },
            '!' => {
                self.advance();
                if (self.curr_char == '=') {
                    self.advance();
                    return self.makeToken(.bangeq, 0, start, line, col);
                }
                return self.makeToken(.bang, 0, start, line, col);
            },
            '~' => {
                self.advance();
                return self.makeToken(.tilde, 0, start, line, col);
            },
            '(' => {
                self.advance();
                return self.makeToken(.l_paren, 0, start, line, col);
            },
            ')' => {
                self.advance();
                return self.makeToken(.r_paren, 0, start, line, col);
            },
            '"' => {
                self.advance();
                while (self.curr_char != '"') {
                    if (self.curr_char == null) {
                        std.log.err(
                            "{s}:{d}:{d}: unterminated string",
                            .{ self.filename, line, col }
                        );
                        return self.makeToken(.Error, 0, start, line, col);
                    }
                    self.advance();
                }
                const t: Token = .make(
                    .string,
                    self.text[start + 1 .. self.pos - 1],
                    0, self.filename, line, col
                );
                self.advance();
                return t;
            },
            ';' => {
                self.advance();
                return self.makeToken(.semicolon, 0, start, line, col);
            },
            ',' => {
                self.advance();
                return self.makeToken(.coma, 0, start, line, col);
            },
            else => {
                self.advance();
                return self.makeToken(.Error, 0, start, line, col);
            },
        }
    }
};
