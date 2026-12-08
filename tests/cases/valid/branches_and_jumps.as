START: addi $0,5,$1
addi $0,0,$2

LOOP: add $2,$1,$2
subi $1,1,$1
bgt $1,$0,LOOP
beq $1,$0,DONE
jmp FORWARD

BACK: ori $0,7,$3
jmp DONE

FORWARD: bne $2,$0,BACK
la VALUE
call ROUTINE
jmp $31

ROUTINE: move $2,$4
jmp $31

DONE: hlt
VALUE: .dw 42
.entry START
