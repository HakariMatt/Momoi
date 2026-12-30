const std = @import("std");

pub const CallExpr = struct {
    callee: *Expr,
    args: std.ArrayList(*Expr)
};
pub const LiteralKind = enum {
    integer,
    string,
};
pub const LiteralExpr = union(LiteralKind) {
    integer: i64,
    string: []const u8
};
pub const IdentExpr = struct {
    name: []const u8
};

pub const BinaryOp = enum {
    add,         sub,         mul,         div,         mod,
    shift_l,     shift_r,     lt,          gt,          leq,
    geq,         eq, neq,     bit_and,     bit_xor,     bit_or,
    logical_and, logical_or,
};
pub const BinaryExpr = struct {
    op: BinaryOp,
    lhs: *Expr,
    rhs: *Expr,
};

pub const UnaryOp = enum {
    negate,
    bit_negate,
    logical_not,
};
pub const UnaryExpr = struct {
    op: UnaryOp,
    operand: *Expr,
};

pub const ExprKind = enum {
    call, literal, ident, unary, binary
};

pub const Expr = struct {
    expr: union(ExprKind) {
        call: CallExpr,
        literal: LiteralExpr,
        ident: IdentExpr,
        unary: UnaryExpr,
        binary: BinaryExpr,
    },
    filename: []const u8,
    line: usize,
    col: usize
};

pub const Module = struct {
    statements: std.ArrayList(*Expr)
};
