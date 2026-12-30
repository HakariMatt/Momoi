const std = @import("std");
const ast = @import("ast.zig");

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

pub const Printer = struct {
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

    fn child(self: *Printer, expr: *ast.Expr, is_last: bool) Error!void {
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

    fn printExpr(self: *Printer, expr: *ast.Expr, depth: usize) Error!void {
        _ = depth;
        switch (expr.expr) {
            .ass => |ass| {
                try self.span(.expr, "Assignment ", .{});
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
                try self.child(ass.target, false);
                try self.child(ass.value, true);
            },
            .function => |func| {
                try self.span(.expr, "Function ", .{});
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
                // for (func.params.items, 0..) |param, i| {

                //     try self.child(param.ident, is_last: bool)
                // }
                try self.child(func.body, true);
            },
            .block => |blk| {
                try self.span(.expr, "Block ", .{});
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
                for (blk.exprs.items, 0..) |stmt, i| {
                    if (i == blk.exprs.items.len - 1) {
                        try self.child(stmt, true);
                    } else {
                        try self.child(stmt, false);
                    }
                }
            },
            .while_ => |whl| {
                try self.span(.expr, "While ", .{});
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
                try self.child(whl.condition, false);
                try self.child(whl.body, true);
            },
            .if_ => |if_| {
                try self.span(.expr, "If ", .{});
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
                try self.child(if_.condition, false);
                if (if_.false_branch != null) {
                    try self.child(if_.true_branch, false);
                    try self.child(if_.false_branch.?, true);
                    return;
                }
                try self.child(if_.true_branch, true);
            },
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
                if (call.args.items.len == 0) {
                    try self.child(call.callee, true);
                } else {
                    try self.child(call.callee, false);
                }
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
                    .boolean => |b| {
                        try self.span(.expr, "Bool ", .{});
                        try self.span(.reset, "\"{}\"", .{b});
                    },
                    .nil => {
                        try self.span(.expr, "Nil", .{});
                    }
                }
                try self.span(.misc, " @{d}:{d}\n", .{ expr.line, expr.col });
            },
            // else => |e| {
            //     try self.span(.expr, "Unknown expression {}", .{e});
            // }
        }

        try self.out.flush();
    }

    pub fn printModule(self: *Printer, mod: ast.Module) !void {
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
