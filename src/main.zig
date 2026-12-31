const std = @import("std");

const ast = @import("ast.zig");
const Lexer = @import("lexer.zig").Lexer;
const Parser = @import("parser.zig").Parser;
const Printer = @import("printer.zig").Printer;
const tok = @import("token.zig");
const Token = tok.Token;
const TokenKind = tok.TokenKind;

const eval = @import("eval.zig");


pub fn println(ctx: *eval.Evaluator, args: std.ArrayList(eval.Value), v: *eval.Value) eval.Error!void {
    for (args.items) |arg| {
        switch (arg) {
            .string => |str| {
                try ctx.out.print("{s}", .{str});
            },
            .int => |int| {
                try ctx.out.print("{d}", .{int});
            },
            .boolean => |b| {
                if (b == true) {
                    try ctx.out.print("true", .{});
                } else {
                    try ctx.out.print("false", .{});
                }
            },
            .nil => {
                try ctx.out.print("(nil)", .{});
            },
            else => break,
        }
    }

    try ctx.out.print("\n", .{});
    v.* = .nil;
    return;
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

    var global_env = eval.EvalEnv{
        .bindings = .empty,
        .parent = null,
    };
    var e = eval.Evaluator{.arena = arena.allocator(), .col = 0, .line = 0, .file = args[1], .env = &global_env, .out = out};
    try e.addToEnv("println", .{
        .builtin = &println,
    });
    e.evaluateModule(mod) catch |err| {
        std.log.err("evaluateModule: {}", .{err}); return;
    };
    try out.flush();
}
