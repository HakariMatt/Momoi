const std = @import("std");
const ast = @import("ast.zig");

const EvalError = error {
    UndefinedIdentifier,
    NotCallable,
    NotImplemented,
    NotAssignable,
    NotAPlace,
    ArgumentMismatch,
    TypeMismatch,
    DivisionByZero
};

pub const Error = (std.mem.Allocator.Error || EvalError || std.Io.Writer.Error);

pub const Builtin = *const fn(*Evaluator, std.ArrayList(Value), *Value) Error!void;
const FuncParam = struct {
    name: []const u8,
};
const Function = struct {
    args: std.ArrayList(FuncParam),
    body: *ast.Expr,
    env: *EvalEnv
};

const ValueKind = enum {
    nil, string, builtin, int, boolean, func,
};

pub const Value = union (ValueKind) {
    nil: void,
    string: []const u8,
    builtin: Builtin,
    int: i64,
    boolean: bool,
    func: Function,
};

const Binding = struct {
    name: []const u8,
    value: *Value,
};

pub const EvalEnv = struct {
    bindings: std.ArrayList(Binding),
    parent: ?*EvalEnv
};

pub const Evaluator = struct {
    arena: std.mem.Allocator,
    env: *EvalEnv,
    line: usize,
    col: usize,
    file: []const u8,
    out: *std.Io.Writer,

    pub fn createEnv(self: *Evaluator) std.mem.Allocator.Error!void {
        const env = try self.arena.create(EvalEnv);
        env.* = .{ .bindings = .empty, .parent = self.env };
        self.env = env;
    }

    fn popEnv(self: *Evaluator) void {
        // because environments live in one arena
        // and this arena lives during the whole
        // evaluation, it is gonna stretch the arena like crazy....
        // But maybe zig has some mechanism for this kinda things...
        const env = self.env.parent orelse unreachable;
        self.env = env;
    }

    fn searchEnv(self: *Evaluator, name: []const u8) ?*Value {
        var env: ?*EvalEnv = self.env;
        while (env) |e| : (env = e.parent) {
            for (e.bindings.items) |*item| {
                if (std.mem.eql(u8, name, item.name)) {
                    return item.value;
                }
            }
        }
        return null;
    }

    pub fn addToEnv(self: *Evaluator, name: []const u8, value: Value) !void {
        const v = try self.arena.create(Value);
        v.* = value;
        try self.env.bindings.append(self.arena, .{ .name = name, .value = v });
    }

    fn evaluateFunctionCall(
        self: *Evaluator,
        callee: Value,
        args: std.ArrayList(Value)
    ) Error!Value {
        if (callee.func.args.items.len != args.items.len) {
            std.log.err("{s}:{d}:{d}: argument count mismatch", .{self.file, self.line, self.col});
            return Error.ArgumentMismatch;
        }

        const caller = self.env;
        self.env = callee.func.env;
        self.createEnv() catch |err| {
            self.env = caller;
            return err;
        };
        defer self.env = caller;

        for (callee.func.args.items, 0..) |param, i| {
            try self.addToEnv(param.name, args.items[i]);
        }

        var v: Value = .nil;
        if (callee.func.body.expr == .block) {
            v = try self.evaluateBlock(callee.func.body.expr.block, false);
        } else {
            v = try self.evaluateExpr(callee.func.body);
        }

        return v;
    }

    fn evaluateBlock(self: *Evaluator, block: ast.BlockExpr, new_env: bool) Error!Value {
        if (block.exprs.items.len == 0) return .nil;

        const caller = self.env;
        if (new_env) try self.createEnv();
        defer if (new_env) {
            self.env = caller;
        };

        var v: Value = .nil;
        for (block.exprs.items) |expr| {
            v = try self.evaluateExpr(expr);
        }
        return v;
    }

    fn resolvePlace(self: *Evaluator, target: *ast.Expr) Error!*Value {
        if (target.expr == .ident) {
            if (self.searchEnv(target.expr.ident.name)) |v| return v;
            try self.addToEnv(target.expr.ident.name, .nil);
            return self.searchEnv(target.expr.ident.name).?;
        }
        return Error.NotAPlace;
    }

    fn typeMismatch(self: *Evaluator, op: ast.BinaryOp) Error {
        std.log.err("{s}:{d}:{d}: Type mismatch for {s}", .{self.file, self.line, self.col, @tagName(op)});
        return Error.TypeMismatch;
    }

    fn valueToBoolean(v: Value) Value {
        switch (v) {
            .boolean => |b| return .{ .boolean = b },
            .builtin => return .{ .boolean = true },
            .int => |int| {
                if (int == 0) return .{ .boolean = false };
                return .{ .boolean = true };
            },
            .nil => return .{ .boolean = false },
            .string => |str| {
                if (str.len == 0) return .{ .boolean = false };
                return .{ .boolean = true };
            },
            .func => return .{ .boolean = true },
        }
    }

    fn valueToNumber(v: Value) Error!Value {
        switch (v) {
            .boolean => |b| return Value{ .int = @intFromBool(b) },
            .int => |int| return Value{ .int = int },
            else => return Error.TypeMismatch,
        }
    }

    fn intOp(comptime op: ast.BinaryOp) BinOpFn {
        return struct {
            fn apply(self: *Evaluator, lhs: Value, rhs: Value) Error!Value {
                const lv = valueToNumber(lhs) catch return typeMismatch(self, op);
                const rv = valueToNumber(rhs) catch return typeMismatch(self, op);
                const a = lv.int;
                const b = rv.int;
                return switch (op) {
                    .add => .{ .int = a +% b },
                    .sub => .{ .int = a -% b },
                    .mul => .{ .int = a *% b },
                    .div => blk: {
                        if (b == 0) {
                            std.log.err("{s}:{d}:{d}: division by zero", .{ self.file, self.line, self.col });
                            return Error.DivisionByZero;
                        }
                        break :blk .{ .int = @divTrunc(a, b) };
                    },
                    .mod => blk: {
                        if (b == 0) {
                            std.log.err("{s}:{d}:{d}: division by zero", .{ self.file, self.line, self.col });
                            return Error.DivisionByZero;
                        }
                        break :blk .{ .int = @mod(a, b) };
                    },
                    .shift_l => blk: {
                        const s = std.math.cast(u6, b) orelse return typeMismatch(self, op);
                        break :blk .{ .int = a << s };
                    },
                    .shift_r => blk: {
                        const s = std.math.cast(u6, b) orelse return typeMismatch(self, op);
                        break :blk .{ .int = a >> s };
                    },
                    .lt => .{ .boolean = a < b },
                    .gt => .{ .boolean = a > b },
                    .leq => .{ .boolean = a <= b },
                    .geq => .{ .boolean = a >= b },
                    .eq => .{ .boolean = a == b },
                    .neq => .{ .boolean = a != b },
                    .bit_and => .{ .int = a & b },
                    .bit_xor => .{ .int = a ^ b },
                    .bit_or => .{ .int = a | b },
                    else => unreachable,
                };
            }
        }.apply;
    }

    fn boolOp(comptime op: ast.BinaryOp) BinOpFn {
        return struct {
            fn apply(self: *Evaluator, lhs: Value, rhs: Value) Error!Value {
                _ = self;
                const a = valueToBoolean(lhs).boolean;
                const b = valueToBoolean(rhs).boolean;
                return switch (op) {
                    .logical_and => .{ .boolean = a and b },
                    .logical_or => .{ .boolean = a or b },
                    else => unreachable,
                };
            }
        }.apply;
    }

    fn negate(self: *Evaluator, operand: Value) Error!Value {
        const v = valueToNumber(operand) catch {
            std.log.err("{s}:{d}:{d}: not a numeric value", .{ self.file, self.line, self.col });
            return Error.TypeMismatch;
        };
        return .{ .int = -%v.int };
    }

    fn bitNegate(self: *Evaluator, operand: Value) Error!Value {
        const v = valueToNumber(operand) catch {
            std.log.err("{s}:{d}:{d}: not a numeric value", .{ self.file, self.line, self.col });
            return Error.TypeMismatch;
        };
        return .{ .int = ~v.int };
    }

    fn logicalNot(self: *Evaluator, operand: Value) Error!Value {
        _ = self;
        return .{ .boolean = !valueToBoolean(operand).boolean };
    }

    const UnOpFn = *const fn(*Evaluator, Value) Error!Value;
    const unops: std.EnumArray(ast.UnaryOp, UnOpFn) = .init(.{
        .negate = negate,
        .bit_negate = bitNegate,
        .logical_not = logicalNot,
    });

    const BinOpFn = *const fn(*Evaluator, Value, Value) Error!Value;
    const binops: std.EnumArray(ast.BinaryOp, BinOpFn) = .init(.{
        .add = intOp(.add),
        .sub = intOp(.sub),
        .mul = intOp(.mul),
        .div = intOp(.div),
        .mod = intOp(.mod),
        .shift_l = intOp(.shift_l),
        .shift_r = intOp(.shift_r),
        .lt = intOp(.lt),
        .gt = intOp(.gt),
        .leq = intOp(.leq),
        .geq = intOp(.geq),
        .eq = intOp(.eq),
        .neq = intOp(.neq),
        .bit_and = intOp(.bit_and),
        .bit_xor = intOp(.bit_xor),
        .bit_or = intOp(.bit_or),
        .logical_and = boolOp(.logical_and),
        .logical_or = boolOp(.logical_or),
    });

    fn evaluateExpr(self: *Evaluator, expr: *ast.Expr) Error!Value {
        self.file = expr.filename;
        self.line = expr.line;
        self.col = expr.col;

        switch (expr.expr) {
            .while_ => |whl| {
                var v: Value = .nil;
                while (true) {
                    const cond = try self.evaluateExpr(whl.condition);
                    if (!valueToBoolean(cond).boolean) break;
                    v = try self.evaluateExpr(whl.body);
                }
                return v;
            },
            .if_ => |if_expr| {
                const cond = try self.evaluateExpr(if_expr.condition);
                if (valueToBoolean(cond).boolean) {
                    return try self.evaluateExpr(if_expr.true_branch);
                }
                if (if_expr.false_branch) |false_branch| {
                    return try self.evaluateExpr(false_branch);
                }
                return .nil;
            },
            .block => |blk| {
                return try self.evaluateBlock(blk, true);
            },
            .unary => |un| {
                const operand = try self.evaluateExpr(un.operand);
                return unops.get(un.op)(self, operand);
            },
            .binary => |bin| {
                const lhs = try self.evaluateExpr(bin.lhs);
                const rhs = try self.evaluateExpr(bin.rhs);
                return binops.get(bin.op)(self, lhs, rhs);
            },
            .ass => |ass| {
                const value = try self.evaluateExpr(ass.value);
                const target = self.resolvePlace(ass.target) catch |err| {
                    switch (err) {
                        Error.NotAPlace => {
                            std.log.err("{s}:{d}:{d}: Expression is not assignable", .{self.file, self.line, self.col});
                            return Error.NotAssignable;
                        },
                        else => return err
                    }
                };
                target.* = value;
                return value;
            },
            .function => |func| {
                var params: std.ArrayList(FuncParam) = .empty;
                for (func.params.items) |param| {
                    try params.append(self.arena, .{ .name = param.ident.name });
                }
                const function = Value{.func = .{ .args = params, .body = func.body, .env = self.env }};
                return function;
            },
            .ident => |id| {
                const v = self.searchEnv(id.name);
                if (v == null) {
                    std.log.err("{s}:{d}:{d}: Undefined Identifier `{s}`", .{
                        self.file, self.line, self.col, id.name
                    });
                    return Error.UndefinedIdentifier;
                }
                return v.?.*;
            },
            .literal => |lit| {
                switch (lit) {
                    .string => |str| return Value{.string = str},
                    .integer => |int| return Value{.int = int},
                    .boolean => |b| return Value{.boolean = b},
                    .nil => return .nil,
                }
            },
            .call => |call| {
                var args: std.ArrayList(Value) = .empty;
                for (call.args.items) |arg| {
                    try args.append(self.arena, try self.evaluateExpr(arg));
                }
                const callee: Value = try self.evaluateExpr(call.callee);
                switch (callee) {
                    .builtin => |bltin| {
                        var v: Value = .nil;
                        try bltin(self, args, &v);
                        return v;
                    },
                    .func => {
                        return try self.evaluateFunctionCall(callee, args);
                    },
                    else => {
                        std.log.err("{s}:{d}:{d}: Expression is not callable", .{
                            self.file, self.line, self.col
                        });
                        return EvalError.NotCallable;
                    }
                }
            },
        }
    }

    pub fn evaluateModule(self: *Evaluator, mod: *ast.Module) Error!void {
        for (mod.statements.items) |item| {
            _ = try self.evaluateExpr(item);
        }
    }
};
