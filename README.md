# Momoi

Momoi is a small toy language, more like a prototype of a language tbh. It is an expression oriented language, with first-class function values, where everything is an expression.

## Features implemented:
- variables
- control flow structures (`if/else if/else` and `while`)
- functions as values / closures
- builtin `println` function
- lexical scoping
- basic types and operations on some of them (integers, strings, booleans, functions, `nil`)

## Features yet to implement (not in order)
- return from functions
- comments
- other value types (floats, ?complex numbers?, etc)
- generalized binary operators (rn most of them only support integers)
- string operations (concat, format, build, etc)
- structs, methods
- arrays/lists
- optional semicolons
- ref. counting, dynamic memory allocation and deallocation, a lot of bug fixes, proper error reporting, bytecode compilation, etc

## Quick start
Needs a C23 capable compiler.
```sh
make
./momoi examples/hello.mmi
```

note that the source code uses `strlcpy` which may probably cause portability problems. But it works on MacOS.
