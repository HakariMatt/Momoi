const std = @import("std");
const ast = @import("ast.zig");

const EvalError = error {
    UndefinedIdentifier,
    NotCallable,
    NotImplemented,
    NotAssignable,
    NotAPlace,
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
        @memset(env, 0);
        env.parent = self.env;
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

    fn evaluateFunction(self: *Evaluator, callee: Value, args: std.ArrayList(Value)) Error!Value {
        _ = self; _ = callee; _ = args;
        std.log.err("evaluateFunction: Not implemented yet", .{});
        return EvalError.NotImplemented;
    }

    fn resolvePlace(self: *Evaluator, target: *ast.Expr) Error!*Value {
        if (target.expr == .ident) {
            if (self.searchEnv(target.expr.ident.name)) |v| return v;
            try self.addToEnv(target.expr.ident.name, .nil);
            return self.searchEnv(target.expr.ident.name).?;
        }
        return Error.NotAPlace;
    }

    fn evaluateExpr(self: *Evaluator, expr: *ast.Expr) Error!Value {
        self.file = expr.filename;
        self.line = expr.line;
        self.col = expr.col;

        switch (expr.expr) {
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
                const callee: Value = try self.evaluateExpr(call.callee);
                var args: std.ArrayList(Value) = .empty;
                for (call.args.items) |arg| {
                    try args.append(self.arena, try self.evaluateExpr(arg));
                }
                switch (callee) {
                    .builtin => |bltin| {
                        var v: Value = .nil;
                        try bltin(self, args, &v);
                        return v;
                    },
                    .func => {
                        return try self.evaluateFunction(callee, args);
                    },
                    else => {
                        std.log.err("{s}:{d}:{d}: Expression is not callable", .{
                            self.file, self.line, self.col
                        });
                        return EvalError.NotCallable;
                    }
                }
            },
            else => {
                std.log.err("{s}:{d}:{d}: Expression is not implemented", .{
                    expr.filename, expr.line, expr.col
                });
                return EvalError.NotImplemented;
            }
        }
    }

    pub fn evaluateModule(self: *Evaluator, mod: *ast.Module) Error!void {
        for (mod.statements.items) |item| {
            _ = try self.evaluateExpr(item);
        }
    }
};
