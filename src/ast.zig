const std = @import("std");

pub const CallExpr = struct {
    callee: *Expr,
    args: std.ArrayList(*Expr)
};

pub const LiteralKind = enum {
    integer,
    string,
    boolean,
    nil,
};
pub const LiteralExpr = union(LiteralKind) {
    integer: i64,
    string: []const u8,
    boolean: bool,
    nil: void,
};

pub const IdentExpr = struct {
    name: []const u8
};

pub const BinaryOp = enum {
    add,         sub,         mul,         div,         mod,
    shift_l,     shift_r,     lt,          gt,          leq,
    geq,         eq,          neq,         bit_and,     bit_xor,
    bit_or,      logical_and, logical_or,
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

pub const AssExpr = struct {
    target: *Expr,
    value: *Expr,
};

pub const BlockExpr = struct {
    exprs: std.ArrayList(*Expr),
};

pub const Param = struct {
    ident: IdentExpr,
};

pub const FunctionExpr = struct {
    params: std.ArrayList(Param),
    body: *Expr,
};

pub const IfExpr = struct {
    condition: *Expr,
    true_branch: *Expr,
    false_branch: ?*Expr,
};

pub const WhileExpr = struct {
    condition: *Expr,
    body: *Expr,
};

pub const ExprKind = enum {
    call,     literal,  ident,    unary,    binary,
    ass,      block,    function, if_,     while_
};

pub const Expr = struct {
    expr: union(ExprKind) {
        call: CallExpr,
        literal: LiteralExpr,
        ident: IdentExpr,
        unary: UnaryExpr,
        binary: BinaryExpr,
        ass: AssExpr,
        block: BlockExpr,
        function: FunctionExpr,
        if_: IfExpr,
        while_: WhileExpr,
    },
    filename: []const u8,
    line: usize,
    col: usize
};

pub const Module = struct {
    statements: std.ArrayList(*Expr)
};
