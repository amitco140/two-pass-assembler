mcro LOAD
addi $0,7,$1
mcroend

.entry START
.extern PRINT
LOAD
START: add $1,$0,$2
bne $1,$0,DONE
la MSG
DONE: call PRINT
hlt
MSG: .asciz "Ready"
