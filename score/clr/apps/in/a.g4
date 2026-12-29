grammar a;
prog: (expr NEWLINE)* ;
expr: expr op=('*'|'/') expr # mul | expr op=('+'|'-') expr # add | INT # int | '(' expr ')' # paren ;
NEWLINE: [\r\n]+ ;
INT: [0-9]+ ;
WS: [ \t]+ -> skip ;
