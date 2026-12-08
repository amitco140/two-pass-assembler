mcro add
addi $0,1,$1
mcroend

mcro GOOD_NAME
subi $1,1,$1
mcroend

mcro DUP
ori $0,1,$2
mcroend

mcro DUP
nori $0,0,$2
mcroend

mcro UNCLOSED
add $1,$2,$3
