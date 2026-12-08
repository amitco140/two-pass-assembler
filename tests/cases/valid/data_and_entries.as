.entry NUMBERS
.entry MESSAGE

MAIN: la NUMBERS
call PRINT
hlt

PRINT: move $31,$30
jmp $31

NUMBERS: .db -128,-1,0,1,127
.dh -32768,0,32767
.dw -2147483648,0,2147483647
MESSAGE: .asciz "Hello, assembler!"
