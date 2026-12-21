```
module = { expr } ;
expr = postfix ;
postfix = primary { call } ;
primary = IDENT | LITERAL ;
call = "(" [arg_list] ")" ;
arg_list = arg {"," arg} ;
arg = expr ;
```
