const std = @import("std");
const tok = @import("token.zig");
const Lexer = @import("lexer.zig").Lexer;
const Token = tok.Token;
const TokenKind = tok.TokenKind;
const ast = @import("ast.zig");

pub const ParseError = error{
    UnexpectedToken,
};

pub const Parser = struct {
    lexer: Lexer,
    curr_token: Token,
    arena: std.mem.Allocator,

    const Error = std.mem.Allocator.Error || ParseError;
    const ExprResult = (std.mem.Allocator.Error || ParseError)!*ast.Expr;

    pub fn init(text: []u8, filename: []const u8, arena: std.mem.Allocator) Parser {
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

    // block = "{" { complete_expr } "}" ;
    fn parseBlock(self: *Parser) ExprResult {
        var expr = try self.arena.create(ast.Expr);
        expr.line = self.curr_token.line;
        expr.col = self.curr_token.col;
        expr.filename = self.lexer.filename;
        var stmts: std.ArrayList(*ast.Expr) = .empty;

        self.advance(); // skip `{`

        while (self.curr_token.kind != .brace_r) {
            const stmt = try self.parseStmt();
            try stmts.append(self.arena, stmt);
        }

        try self.expect(.{TokenKind.brace_r});

        expr.expr = .{ .block = .{.exprs = stmts} };
        return expr;
    }

    fn parseParamList(self: *Parser) !std.ArrayList(ast.Param) {
        var params: std.ArrayList(ast.Param) = .empty;
        while (self.curr_token.kind != .r_paren) {
            if (self.curr_token.kind != .ident) {
                std.log.err("{s}:{d}:{d}: expected an identifier, got `{s}`", .{
                    self.curr_token.filename,
                    self.curr_token.line,
                    self.curr_token.col,
                    self.curr_token.lexeme
                });
                return ParseError.UnexpectedToken;
            }

            const param = ast.Param{ .ident = .{ .name = self.curr_token.lexeme } };
            try params.append(self.arena, param);
            self.advance();
            if (self.curr_token.kind != .coma) break;
            self.advance();
        }
        return params;
    }

    fn parseFunction(self: *Parser) ExprResult {
        const func = try self.arena.create(ast.Expr);
        func.line = self.curr_token.line;
        func.col = self.curr_token.col;
        func.filename = self.lexer.filename;

        self.advance(); // `fn`
        try self.expect(.{TokenKind.l_paren});
        const params = try self.parseParamList();
        try self.expect(.{TokenKind.r_paren});
        try self.expect(.{TokenKind.arrow});
        const body = try self.parseExpr();
        func.expr = .{ .function = .{.params = params, .body = body} };
        return func;
    }

    fn parseIf(self: *Parser) ExprResult {
        const expr = try self.arena.create(ast.Expr);
        expr.line = self.curr_token.line;
        expr.col = self.curr_token.col;
        expr.filename = self.lexer.filename;

        self.advance(); // `if`
        const cond = try self.parseExpr();
        const true_branch = try self.parseExpr();
        var false_branch: ?*ast.Expr = null;

        if (self.curr_token.kind == .k_else) {
            self.advance();
            false_branch = try self.parseExpr();
        }

        expr.expr = .{ .if_ = .{ .condition = cond, .true_branch = true_branch, .false_branch = false_branch } };
        return expr;
    }

    fn parseWhile(self: *Parser) ExprResult {
        const expr = try self.arena.create(ast.Expr);
        expr.line = self.curr_token.line;
        expr.col = self.curr_token.col;
        expr.filename = self.lexer.filename;

        self.advance(); // `while`
        const cond = try self.parseExpr();
        const body = try self.parseExpr();

        expr.expr = .{ .while_ = .{ .condition = cond, .body = body } };
        return expr;
    }

    // primary = IDENT | LITERAL | "(" expr ")" ;
    fn parsePrimary(self: *Parser) ExprResult {
        const line = self.lexer.line;
        const col = self.lexer.col;

        switch (self.curr_token.kind) {
            .k_if => {
                return try self.parseIf();
            },
            .k_while => {
                return try self.parseWhile();
            },
            .brace_l => {
                return try self.parseBlock();
            },
            .k_fn => {
                return try self.parseFunction();
            },
            .l_paren => {
                self.advance();
                const expr = try self.parseExpr();
                try self.expect(.{TokenKind.r_paren});
                return expr;
            },
            .ident => {
                var expr = try self.arena.create(ast.Expr);
                expr.filename = self.lexer.filename;
                expr.line = line;
                expr.col = col;
                expr.expr = .{
                    .ident = ast.IdentExpr{
                        .name = self.curr_token.lexeme
                    }
                };
                self.advance();
                return expr;
            },
            .int => {
                var expr = try self.arena.create(ast.Expr);
                expr.filename = self.lexer.filename;
                expr.line = line;
                expr.col = col;
                expr.expr = .{
                    .literal = .{
                        .integer = self.curr_token.integer
                    }
                };
                self.advance();
                return expr;
            },
            .string => {
                var expr = try self.arena.create(ast.Expr);
                expr.filename = self.lexer.filename;
                expr.line = line;
                expr.col = col;
                expr.expr = .{
                    .literal = .{
                        .string = self.curr_token.lexeme
                    }
                };
                self.advance();
                return expr;
            },
            .k_true => {
                var expr = try self.arena.create(ast.Expr);
                expr.filename = self.lexer.filename;
                expr.line = line;
                expr.col = col;
                expr.expr = .{
                    .literal = .{
                        .boolean = true
                    }
                };
                self.advance();
                return expr;
            },
            .k_false => {
                var expr = try self.arena.create(ast.Expr);
                expr.filename = self.lexer.filename;
                expr.line = line;
                expr.col = col;
                expr.expr = .{
                    .literal = .{
                        .boolean = false
                    }
                };
                self.advance();
                return expr;
            },
            .nil => {
                var expr = try self.arena.create(ast.Expr);
                expr.filename = self.lexer.filename;
                expr.line = line;
                expr.col = col;
                expr.expr = .{ .literal = .nil };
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
    fn parseArgList(self: *Parser) Error!std.ArrayList(*ast.Expr) {
        var list: std.ArrayList(*ast.Expr) = .empty;

        while (true) {
            const arg = try self.parseExpr();
            try list.append(self.arena, arg);
            if (self.curr_token.kind == .coma) {
                self.advance();
                continue;
            } else {
                break;
            }
        }

        return list;
    }

    // call = "(" [arg_list] ")" ;
    fn parseCall(self: *Parser, callee: *ast.Expr) ExprResult {
        var expr = try self.arena.create(ast.Expr);
        expr.line = self.curr_token.line;
        expr.col = self.curr_token.col;
        expr.filename = self.lexer.filename;
        self.advance(); // if we're here we know it is `(`.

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
            const op: ast.UnaryOp = switch (self.curr_token.kind) {
                .minus => .negate,
                .bang => .logical_not,
                .tilde => .bit_negate,
                else => {
                    return ParseError.UnexpectedToken;
                },
            };
            self.advance();
            var expr = try self.arena.create(ast.Expr);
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

    const OpEntry = struct { kind: TokenKind, op: ast.BinaryOp };

    fn opLookUp(kind: TokenKind, comptime ops: []const OpEntry) ?ast.BinaryOp {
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
        const line = self.curr_token.line;
        const col = self.curr_token.col;

        var lhs = try parser(self);
        while (opLookUp(self.curr_token.kind, ops)) |op| {
            self.advance();
            var expr = try self.arena.create(ast.Expr);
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

    fn parseAss(self: *Parser) ExprResult {
        const line = self.curr_token.line;
        const col = self.curr_token.col;

        const target = try self.parseLogicalOr();
        if (self.curr_token.kind == .eq) {
            self.advance();
            const value = try self.parseAss();

            var expr = try self.arena.create(ast.Expr);
            expr.line = line;
            expr.col = col;
            expr.filename = self.lexer.filename;
            expr.expr = .{ .ass = .{ .target = target, .value = value} };
            return expr;
        }

        return target;
    }

    // expr = postfix ;
    fn parseExpr(self: *Parser) ExprResult {
        return try self.parseAss();
    }

    // statement = expr ";" ;
    fn parseStmt(self: *Parser) ExprResult {
        const expr = try self.parseExpr();

        try self.expect(.{.semicolon});

        return expr;
    }

    // module = { statement } ;
    pub fn parseModule(self: *Parser) !*ast.Module {
        var mod = try self.arena.create(ast.Module);
        @memset(std.mem.asBytes(mod), 0);

        while (self.curr_token.kind != .eof) {
            const stmt = try self.parseStmt();
            try mod.statements.append(self.arena, stmt);
        }

        return mod;
    }
};
