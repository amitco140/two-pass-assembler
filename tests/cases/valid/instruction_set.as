START: add $1,$2,$3
sub $3,$1,$4
and $3,$4,$5
or $4,$5,$6
nor $5,$6,$7
move $7,$8
mvhi $8,$9
mvlo $9,$10

addi $1,25,$11
subi $11,-7,$12
andi $12,255,$13
ori $13,-1,$14
nori $14,0,$15

bne $1,$2,NEXT
beq $2,$2,NEXT
blt $1,$3,NEXT
bgt $3,$1,NEXT

NEXT: lb $0,4,$16
sb $0,8,$16
lw $0,12,$17
sw $0,16,$17
lh $0,20,$18
sh $0,24,$18
hlt
