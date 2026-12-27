```
module = { complete_expr } ;

complete_expr = expr ";" ;
expr = assignment ;

assignment = logical_or ["=" assignment] ;

logical_or = logical_and { "or" logical_and } ;
logical_and = bit_or { "and" bit_or } ;
bit_or = bit_xor { "|" bit_xor } ;
bit_xor = bit_and { "^" bit_and } ;
bit_and = equality { "&" equality } ;
equality = relational { ("==" | "!=") relational } ;
relational = shift { ( "<" | ">" | "<=" | ">=" ) shift } ;
shift = term { ("<<" | ">>")  term } ;
term = factor { ("+" | "-") factor } ;
factor = unary {("*" | "/" | "%") unary } ;
unary = ("-" | "!" | "~") unary | postfix ;
postfix = primary { call } ;
primary = IDENT
        | LITERAL
        | "(" expr ")"
        | block
        | function 
        | if_expr
        | while ;
block = "{" { complete_expr } "}" ;
call = "(" [arg_list] ")" ;
arg_list = arg {"," arg} ;
arg = expr ;
function = "fn" "(" [param_list] ")" "->" block | complete_expr ;
param_list = param { "," param } ;
param = IDENT ;
if_expr = "if" expr expr [ "else" expr ] ;

LITERAL = string | number ;
```

precedence
1) () [] .
2) + - ! ~ (unary)
3) * / %
4) + -
5) << >>
6) < > <= >=
7) == !=
8) & (bitwise)
9) ^ (bitwise)
10) | (bitwise)
11) and (logical)
12) or (logical)
