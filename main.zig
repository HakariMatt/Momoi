const std = @import("std");

const TokenKind = enum {
    ident,
    l_paren,
    r_paren,
    string,
    semicolon,
    coma,
    eof,
    Error,
};

const Token = struct {
    kind: TokenKind,
    lexeme: []const u8,
    filename: []const u8,
    line: usize,
    col: usize,

    pub fn make(kind: TokenKind, lexeme: []const u8, filename: []const u8, line: usize, col: usize) Token {
        return .{ .kind = kind, .lexeme = lexeme, .filename = filename, .line = line, .col = col };
    }
};

const Lexer = struct {
    text: []u8,
    curr_char: ?u8,
    pos: usize,
    filename: []const u8,
    line: usize,
    col: usize,

    pub fn init(text: []u8, filename: []const u8) Lexer {
        var l = Lexer{ .text = text, .filename = filename, .pos = 0, .line = 1, .col = 0, .curr_char = null };
        l.advance();
        return l;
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

        if (self.curr_char == null) return .make(.eof, self.text[start .. self.pos - 1], self.filename, line, col);

        if (std.ascii.isAlphabetic(self.curr_char.?) or self.curr_char == '_') {
            while (std.ascii.isAlphanumeric(self.curr_char.?) or self.curr_char == '_') {
                self.advance();
            }

            return .make(.ident, self.text[start .. self.pos - 1], self.filename, line, col);
        }

        switch (self.curr_char.?) {
            '(' => {
                self.advance();
                return .make(.l_paren, self.text[start .. self.pos - 1], self.filename, line, col);
            },
            ')' => {
                self.advance();
                return .make(.r_paren, self.text[start .. self.pos - 1], self.filename, line, col);
            },
            ';' => {
                self.advance();
                return .make(.semicolon, self.text[start .. self.pos - 1], self.filename, line, col);
            },
            '"' => {
                self.advance();
                while (self.curr_char != '"') {
                    if (self.curr_char == null) {
                        std.log.err("{s}:{d}:{d}: unterminated string", .{ self.filename, line, col });
                        return .make(.Error, self.text[start .. self.pos - 1], self.filename, line, col);
                    }
                    self.advance();
                }
                const t: Token = .make(.string, self.text[start + 1 .. self.pos - 1], self.filename, line, col);
                self.advance();
                return t;
            },
            else => {
                self.advance();
                return .make(.Error, self.text[start .. self.pos - 1], self.filename, line, col);
            },
        }
    }
};

const AstCallExpr = struct { callee: *AstExpr, args: std.ArrayList(*AstExpr) };
const LiteralKind = enum {
    integer,
    string,
};
const AstLiteralExpr = union(LiteralKind) { integer: i64, string: []const u8 };
const AstIdentExpr = struct { name: []const u8 };

const ExprKind = enum {
    call,
    literal,
    ident,
};

const AstExpr = struct { expr: union(ExprKind) {
    call: AstCallExpr,
    literal: AstLiteralExpr,
    ident: AstIdentExpr,
}, filename: []const u8, line: usize, col: usize };

const AstModule = struct { statements: std.ArrayList(*AstExpr) };

const ParseError = error{
    UnexpectedToken,
};

const Parser = struct {
    lexer: Lexer,
    curr_token: Token,
    arena: std.mem.Allocator,

    pub fn init(text: []u8, filename: []const u8, arena: std.mem.Allocator) Parser {
        var p: Parser = undefined;
        p.lexer = Lexer.init(text, filename);
        p.curr_token = p.lexer.nextToken();
        p.arena = arena;
        return p;
    }

    pub fn expect(self: *Parser, comptime kinds: anytype) ParseError!void {
        inline for (kinds) |kind| {
            if (self.curr_token.kind == kind) {
                self.curr_token = self.lexer.nextToken();
                return;
            }
        }

        var expected: std.ArrayList(u8) = .empty;
        defer expected.deinit(self.arena);

        inline for (kinds, 0..) |kind, i| {
            if (i > 0) {
                expected.appendSlice(self.arena, if (i == kinds.len - 1) " or " else ", ") catch unreachable;
            }

            expected.appendSlice(self.arena, @tagName(kind)) catch unreachable;
        }

        std.log.err(
            "{s}:{d}:{d}: expected {s}, got {s}",
            .{
                self.curr_token.filename,
                self.curr_token.line,
                self.curr_token.col,
                expected.items,
                @tagName(self.curr_token.kind),
            },
        );

        return error.UnexpectedToken;
    }

    pub fn advance(self: *Parser) void {
        self.curr_token = self.lexer.nextToken();
    }

    // primary = IDENT | LITERAL ;
    pub fn parsePrimary(self: *Parser) (std.mem.Allocator.Error || ParseError)!*AstExpr {
        var expr = try self.arena.create(AstExpr);

        switch (self.curr_token.kind) {
            TokenKind.ident => {
                expr.expr = .{ .ident = AstIdentExpr{ .name = self.curr_token.lexeme } };
                self.advance();
                return expr;
            },
            TokenKind.string => {
                expr.expr = .{ .literal = .{ .string = self.curr_token.lexeme } };
                self.advance();
                return expr;
            },
            else => {
                std.log.err("{s}:{d}:{d}: unexpected token {}", .{ self.curr_token.filename, self.curr_token.line, self.curr_token.col, self.curr_token.kind });
                return error.UnexpectedToken;
            },
        }
    }

    pub fn parseArgList(self: *Parser) (std.mem.Allocator.Error || ParseError)!std.ArrayList(*AstExpr) {
        var list: std.ArrayList(*AstExpr) = .empty;

        while (true) {
            const arg = try self.parseExpr();
            try list.append(self.arena, arg);
            if (self.curr_token.kind == .coma) {
                continue;
            } else {
                break;
            }
        }

        return list;
    }

    // call = "(" [arg_list] ")" ;
    pub fn parseCall(self: *Parser, callee: *AstExpr) !*AstExpr {
        self.advance(); // if we're here we know it is `(`.
        var expr = try self.arena.create(AstExpr);

        if (self.curr_token.kind == .r_paren) {
            expr.expr = .{ .call = .{ .callee = callee, .args = .empty } };
            self.advance();
            return expr;
        }

        const list = try self.parseArgList();
        try self.expect(.{.r_paren});

        expr.expr = .{ .call = .{ .args = list, .callee = callee } };
        return expr;
    }

    // postfix = primary { call } ;
    pub fn parsePostfix(self: *Parser) !*AstExpr {
        var expr = try self.parsePrimary();

        while (true) {
            switch (self.curr_token.kind) {
                TokenKind.l_paren => {
                    expr = try self.parseCall(expr);
                },
                else => break,
            }
        }

        return expr;
    }

    // expr = postfix ;
    pub fn parseExpr(self: *Parser) !*AstExpr {
        return try self.parsePostfix();
    }

    // statement = expr ";" ;
    pub fn parseStmt(self: *Parser) !*AstExpr {
        const expr = try self.parseExpr();

        try self.expect(.{.semicolon});

        return expr;
    }

    // module = { statement } ;
    pub fn parseModule(self: *Parser) !*AstModule {
        var mod = try self.arena.create(AstModule);
        @memset(std.mem.asBytes(mod), 0);

        while (self.curr_token.kind != .eof) {
            const stmt = try self.parseStmt();
            try mod.statements.append(self.arena, stmt);
        }

        return mod;
    }
};

pub fn printAtDepth(out: *std.Io.Writer, depth: usize, comptime fmt: []const u8, args: anytype) !void {
    try printPrefix(out, depth);
    try out.print(fmt, args);
    try out.flush();
}

pub fn printPrefix(out: *std.Io.Writer, depth: usize) !void {
    for (0..depth) |i| {
        _ = i;
        try out.print("\x1b[38;2;64;64;64m|   \x1b[0m", .{});
    }
}

pub fn printExpr(out: *std.Io.Writer, expr: *AstExpr, depth: usize) !void {
    switch (expr.expr) {
        .ident => |ident| {
            try printAtDepth(out, depth, "Ident({s})\n", .{ident.name});
        },
        .call => |call| {
            try printAtDepth(out, depth, "Call(\n", .{});
            try printAtDepth(out, depth + 1, "callee:\n", .{});
            try printExpr(out, call.callee, depth + 2);
            try printAtDepth(out, depth + 1, "args:\n", .{});
            for (call.args.items) |arg| {
                try printExpr(out, arg, depth + 2);
            }
            try printAtDepth(out, depth, ")\n", .{});
        },
        .literal => |lit| {
            switch (lit) {
                .integer => |int| {
                    try printAtDepth(out, depth, "Int({d})\n", .{int});
                },
                .string => |str| {
                    try printAtDepth(out, depth, "String({s})\n", .{str});
                },
            }
        },
    }
}

pub fn printModule(out: *std.Io.Writer, mod: AstModule) !void {
    try printAtDepth(out, 0, "Module {{\n", .{});
    for (mod.statements.items) |stmt| {
        try printExpr(out, stmt, 1);
    }
    try printAtDepth(out, 0, "}}\n", .{});
}

pub fn main(init: std.process.Init) !void {
    const allocator = std.heap.page_allocator;
    const args = try init.minimal.args.toSlice(allocator);

    var arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();

    if (args.len < 2) {
        std.debug.print("Usage: ./momoi <file>\n", .{});
        return;
    }

    const text = std.Io.Dir.readFileAlloc(.cwd(), init.io, args[1], allocator, .unlimited) catch |err| {
        std.log.err("could not read the file `{s}`: {}", .{ args[1], err });
        return;
    };
    defer allocator.free(text);

    var buf: [1024]u8 = undefined;
    var writer = std.Io.File.stdout().writer(init.io, &buf);
    const out = &writer.interface;

    var p = Parser.init(text, args[1], arena.allocator());
    const mod = p.parseModule() catch |err| {
        std.log.err("parseModule: {}", .{err});
        return;
    };

    printModule(out, mod.*) catch |err| {
        std.log.err("Couldn't print module: {}", .{err});
        return;
    };
}
