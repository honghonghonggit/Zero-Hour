org 100h
start: mov ax, 5
add ax, [bx+si+4]
fadd st0, st1
jmp start
db "hello",0
