const std = @import("std");

const TokenKind = enum {
    int,       ident,     l_paren,   r_paren,   string,
    semicolon, coma,      plus,      minus,     bang,
    tilde,     star,      slash,     percent,   lt,
    ltlt,      lteq,      gt,        gtgt,      gteq,
    ampersand, caret,     pipe,      k_and,     k_or,
    eq,        eqeq,      bangeq,    eof,       Error,
};

const Token = struct {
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

const Lexer = struct {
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
            while (std.ascii.isAlphanumeric(self.curr_char.?) or self.curr_char == '_') {
                self.advance();
            }

            if (std.mem.eql(u8, "and", self.text[start .. self.pos - 1])) {
                return self.makeToken(.k_and, 0, start, line, col);
            } else if (std.mem.eql(u8, "or", self.text[start .. self.pos - 1])) {
                return self.makeToken(.k_or, 0, start, line, col);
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
            '|' => {
                self.advance();
                return self.makeToken(.pipe, 0, start, line, col);
            },
            '^' => {
                self.advance();
                return self.makeToken(.caret, 0, start, line, col);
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
            '-' => {
                self.advance();
                return self.makeToken(.minus, 0, start, line, col);
            },
            '+' => {
                self.advance();
                return self.makeToken(.plus, 0, start, line, col);
            },
            '!' => {
                self.advance();
                if (self.curr_char == '=') {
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
            ';' => {
                self.advance();
                return self.makeToken(.semicolon, 0, start, line, col);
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
            else => {
                self.advance();
                return self.makeToken(.Error, 0, start, line, col);
            },
        }
    }
};

const AstCallExpr = struct {
    callee: *AstExpr,
    args: std.ArrayList(*AstExpr)
};
const LiteralKind = enum {
    integer,
    string,
};
const AstLiteralExpr = union(LiteralKind) {
    integer: i64,
    string: []const u8
};
const AstIdentExpr = struct {
    name: []const u8
};

const BinaryOp = enum {
    add,         sub,         mul,         div,         mod,
    shift_l,     shift_r,     lt,          gt,          leq,
    geq,         eq, neq,     bit_and,     bit_xor,     bit_or,
    logical_and, logical_or,
};
const AstBinaryExpr = struct {
    op: BinaryOp,
    lhs: *AstExpr,
    rhs: *AstExpr,
};

const UnaryOp = enum {
    negate,
    bit_negate,
    logical_not,
};
const AstUnaryExpr = struct {
    op: UnaryOp,
    operand: *AstExpr,
};

const ExprKind = enum {
    call, literal, ident, unary, binary
};

const AstExpr = struct { expr: union(ExprKind) {
    call: AstCallExpr,
    literal: AstLiteralExpr,
    ident: AstIdentExpr,
    unary: AstUnaryExpr,
    binary: AstBinaryExpr,
}, filename: []const u8, line: usize, col: usize };

const AstModule = struct { statements: std.ArrayList(*AstExpr) };

const ParseError = error{
    UnexpectedToken,
};

const Parser = struct {
    lexer: Lexer,
    curr_token: Token,
    arena: std.mem.Allocator,

    const Error = std.mem.Allocator.Error || ParseError;
    const ExprResult = (std.mem.Allocator.Error || ParseError)!*AstExpr;

    fn init(text: []u8, filename: []const u8, arena: std.mem.Allocator) Parser {
        var p: Parser = undefined;
        p.lexer = Lexer.init(text, filename);
        p.curr_token = p.lexer.nextToken();
        p.arena = arena;
        return p;
    }

    fn expect(self: *Parser, comptime kinds: anytype) ParseError!void {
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
                expected.appendSlice(
                    self.arena,
                    if (i == kinds.len - 1) " or " else ", "
                ) catch unreachable;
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

    fn advance(self: *Parser) void {
        self.curr_token = self.lexer.nextToken();
    }

    // primary = IDENT | LITERAL | "(" expr ")" ;
    fn parsePrimary(self: *Parser) ExprResult {
        var expr = try self.arena.create(AstExpr);
        expr.line = self.lexer.line;
        expr.col = self.lexer.col;
        expr.filename = self.lexer.filename;

        switch (self.curr_token.kind) {
            .l_paren => {
                self.advance();
                expr = try self.parseExpr(); // I love leaking memory
                try self.expect(.{TokenKind.r_paren});
                return expr;
            },
            .ident => {
                expr.expr = .{
                    .ident = AstIdentExpr{
                        .name = self.curr_token.lexeme
                    }
                };
                self.advance();
                return expr;
            },
            .int => {
                expr.expr = .{
                    .literal = .{
                        .integer = self.curr_token.integer
                    }
                };
                self.advance();
                return expr;
            },
            .string => {
                expr.expr = .{
                    .literal = .{
                        .string = self.curr_token.lexeme
                    }
                };
                self.advance();
                return expr;
            },
            else => {
                std.log.err(
                    "{s}:{d}:{d}: unexpected token {}", .{
                        self.curr_token.filename,
                        self.curr_token.line,
                        self.curr_token.col,
                        self.curr_token.kind
                    });
                return error.UnexpectedToken;
            },
        }
    }

    // arg_list = arg {"," arg} ;
    fn parseArgList(self: *Parser) Error!std.ArrayList(*AstExpr) {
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
    fn parseCall(self: *Parser, callee: *AstExpr) ExprResult {
        const line = self.lexer.line;
        const col = self.lexer.col;
        self.advance(); // if we're here we know it is `(`.
        var expr = try self.arena.create(AstExpr);

        if (self.curr_token.kind == .r_paren) {
            expr.expr = .{ .call = .{ .callee = callee, .args = .empty } };
            self.advance();
            return expr;
        }

        const list = try self.parseArgList();
        try self.expect(.{.r_paren});

        expr.expr = .{
            .call = .{ .args = list, .callee = callee }
        };
        expr.line = line;
        expr.col = col;
        expr.filename = self.lexer.filename;
        return expr;
    }

    // postfix = primary { call } ;
    fn parsePostfix(self: *Parser) ExprResult {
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

    // unary = ("-" | "!" | "~") unary | postfix ;
    fn parseUnary(self: *Parser) ExprResult {
        const line = self.lexer.line;
        const col = self.lexer.col;

        if (   self.curr_token.kind == .minus
            or self.curr_token.kind == .bang
            or self.curr_token.kind == .tilde
        ) {
            const op: UnaryOp = switch (self.curr_token.kind) {
                .minus => .negate,
                .bang => .logical_not,
                .tilde => .bit_negate,
                else => {
                    return ParseError.UnexpectedToken;
                },
            };
            self.advance();
            var expr = try self.arena.create(AstExpr);
            expr.line = line;
            expr.col = col;
            expr.filename = self.lexer.filename;
            const operand = try self.parseUnary();
            expr.expr = .{
                .unary = .{
                    .op = op,
                    .operand = operand
                }
            };
            return expr;
        }

        return try self.parsePostfix();
    }

    // factor = unary {("*" | "/" | "%") unary } ;
    fn parseFactor(self: *Parser) ExprResult {
        return self.parseBinary(parseUnary, &.{
            .{ .kind = .star, .op = .mul },
            .{ .kind = .slash, .op = .div },
            .{ .kind = .percent, .op = .mod },
        });
    }

    // term = factor { ("+" | "-") factor } ;
    fn parseTerm(self: *Parser) ExprResult {
        return self.parseBinary(parseFactor, &.{
            .{ .kind = .plus, .op = .add },
            .{ .kind = .minus, .op = .sub },
        });
    }

    // shift = term { ("<<" | ">>")  term } ;
    fn parseShift(self: *Parser) ExprResult {
        return self.parseBinary(parseTerm, &.{
            .{ .kind = .ltlt, .op = .shift_l },
            .{ .kind = .gtgt, .op = .shift_r },
        });
    }

    // relational = shift { ( "<" | ">" | "<=" | ">=" ) shift } ;
    fn parseRelational(self: *Parser) ExprResult {
        return self.parseBinary(parseShift, &.{
            .{ .kind = .lt, .op = .lt },
            .{ .kind = .gt, .op = .gt },
            .{ .kind = .lteq, .op = .leq },
            .{ .kind = .gteq, .op = .geq },
        });
    }

    // equality = relational { ("==" | "!=") relational } ;
    fn parseEquality(self: *Parser) ExprResult {
        return self.parseBinary(parseRelational, &.{
            .{ .kind = .eqeq, .op = .eq },
            .{ .kind = .bangeq, .op = .neq }
        });
    }

    // bit_and = equality { "&" equality } ;
    fn parseBitAnd(self: *Parser) ExprResult {
        return self.parseBinary(parseEquality, &.{
            .{ .kind = .ampersand, .op = .bit_and }
        });
    }

    // bit_xor = bit_and { "^" bit_and } ;
    fn parseBitXor(self: *Parser) ExprResult {
        return self.parseBinary(parseBitAnd, &.{
            .{ .kind = .caret, .op = .bit_xor }
        });
    }

    // bit_or = bit_xor { "|" bit_xor } ;
    fn parseBitOr(self: *Parser) ExprResult {
        return self.parseBinary(parseBitXor, &.{
            .{ .kind = .pipe, .op = .bit_or }
        });
    }

    // logical_and = bit_or { "and" bit_or } ;
    fn parseLogicalAnd(self: *Parser) ExprResult {
        return self.parseBinary(parseBitOr, &.{
            .{ .kind = .k_and, .op = .logical_and }
        });
    }

    // logical_or = logical_and { "or" logical_and } ;
    fn parseLogicalOr(self: *Parser) ExprResult {
        return self.parseBinary(parseLogicalAnd, &.{
            .{ .kind = .k_or, .op = .logical_or }
        });
    }

    const OpEntry = struct { kind: TokenKind, op: BinaryOp };

    fn opLookUp(kind: TokenKind, comptime ops: []const OpEntry) ?BinaryOp {
        for (ops) |op| {
            if (op.kind == kind) return op.op;
        }
        return null;
    }

    fn parseBinary(
        self: *Parser,
        comptime parser: fn (*Parser) ExprResult,
        comptime ops: []const OpEntry,
    ) ExprResult {
        const line = self.lexer.line;
        const col = self.lexer.col;

        var lhs = try parser(self);
        while (opLookUp(self.curr_token.kind, ops)) |op| {
            self.advance();
            var expr = try self.arena.create(AstExpr);
            expr.line = line;
            expr.col = col;
            expr.filename = self.lexer.filename;
            const rhs = try parser(self);
            expr.expr = .{
                .binary = .{
                    .op = op,
                    .lhs = lhs,
                    .rhs = rhs
                }
            };
            lhs = expr;
        }

        return lhs;
    }

    // expr = postfix ;
    fn parseExpr(self: *Parser) ExprResult {
        return try self.parseLogicalOr();
    }

    // statement = expr ";" ;
    fn parseStmt(self: *Parser) ExprResult {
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

const Color = enum {
    expr,
    parameter,
    misc,
    indent,
    operator,
    string,
    reset,

    fn code(self: Color) []const u8 {
        return switch (self) {
            .expr => "\x1b[38;5;214;1m",
            .parameter => "\x1b[38;5;245m",
            .misc => "\x1b[38;5;242m",
            .indent => "\x1b[38;5;240m",
            .operator => "\x1b[38;5;255;1m",
            .string => "\x1b[38;5;79;3m",
            .reset => "\x1b[0m",
        };
    }
};

const Printer = struct {
    out: *std.Io.Writer,
    prefix: [1024]u8,
    len: usize = 0,

    fn color(self: *Printer, c: Color) !void {
        try self.out.writeAll(c.code());
    }

    fn span(self: *Printer, c: Color, comptime fmt: []const u8, args: anytype) !void {
        try self.color(c);
        try self.out.print(fmt, args);
        try self.color(.reset);
    }

    const Error = std.Io.Writer.Error || error{TreeTooDeep};

    fn child(self: *Printer, expr: *AstExpr, is_last: bool) Error!void {
        try self.color(.indent);
        try self.out.print("{s}{s}", .{
            self.prefix[0..self.len],
            if (is_last) "╰── " else "├── ",
        });

        const ext: []const u8 = if (is_last) "    " else "│   ";
        const saved = self.len;
        if (saved + ext.len > self.prefix.len) return error.TreeTooDeep;

        @memcpy(self.prefix[saved..][0..ext.len], ext);
        self.len += ext.len;
        defer self.len = saved;

        try self.printExpr(expr, 0);
    }

    fn printExpr(self: *Printer, expr: *AstExpr, depth: usize) Error!void {
        _ = depth;
        switch (expr.expr) {
            .binary => |binary| {
                try self.span(.expr, "Binary ", .{});
                try self.span(.parameter, "<", .{});
                try self.span(.operator, "{s}", .{switch (binary.op) {
                    .mul => "*",         .div => "/",         .mod => "%",
                    .add => "+",         .sub => "-",         .shift_l => "<<",
                    .shift_r => ">>",    .lt => "<",          .gt => ">",
                    .leq => "<=",        .geq => "<=",        .bit_and => "&",
                    .bit_xor => "^",     .bit_or => "|",      .logical_and => "and",
                    .logical_or => "or", .eq => "==",         .neq => "!=",
                }});
                try self.span(.parameter, ">", .{});
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
                try self.child(binary.lhs, false);
                try self.child(binary.rhs, true);
            },
            .unary => |unary| {
                try self.span(.expr, "Unary ", .{});
                try self.span(.parameter, "<", .{});
                try self.span(.operator, "{s}", .{switch (unary.op) {
                    .negate => "-",
                    .bit_negate => "~",
                    .logical_not => "!",
                }});
                try self.span(.parameter, ">", .{});
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
                try self.child(unary.operand, true);
            },
            .ident => |ident| {
                try self.span(.expr, "Ident ", .{});
                try self.span(.reset, "`{s}`", .{ident.name});
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
            },
            .call => |call| {
                try self.span(.expr, "Call", .{});
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
                try self.child(call.callee, false);
                for (call.args.items, 0..) |arg, i| {
                    if (i == call.args.items.len - 1) {
                        try self.child(arg, true);
                    } else {
                        try self.child(arg, false);
                    }
                }
            },
            .literal => |lit| {
                switch (lit) {
                    .integer => |int| {
                        try self.span(.expr, "Int ", .{});
                        try self.span(.reset, "{d}", .{int});
                    },
                    .string => |str| {
                        try self.span(.expr, "String ", .{});
                        try self.span(.string, "\"{s}\"", .{str});
                    },
                }
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
            },
        }

        try self.out.flush();
    }

    pub fn printModule(self: *Printer, mod: AstModule) !void {
        try self.span(.expr, "Module\n", .{});
        for (mod.statements.items, 0..) |stmt, i| {
            if (i == mod.statements.items.len - 1) {
                try self.child(stmt, true);
            } else {
                try self.child(stmt, false);
            }
        }
    }
};

pub fn main(init: std.process.Init) !void {
    const allocator = std.heap.page_allocator;
    const args = try init.minimal.args.toSlice(allocator);

    var arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();

    if (args.len < 2) {
        std.debug.print("Usage: ./momoi <file>\n", .{});
        return;
    }

    const text = std.Io.Dir.readFileAlloc(
        .cwd(), init.io,
        args[1], allocator,
        .unlimited
    ) catch |err| {
        std.log.err(
            "could not read the file `{s}`: {}",
            .{ args[1], err }
        );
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

    const prefix: [1024]u8 = undefined;
    var printer = Printer{ .out = out, .prefix = prefix };
    printer.printModule(mod.*) catch |err| {
        std.log.err("Couldn't print module: {}", .{err});
        return;
    };
    try out.flush();
}
