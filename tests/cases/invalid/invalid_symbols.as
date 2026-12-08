.extern EXT
.entry MISSINGENTRY
.entry EXT

MAIN: bne $1,$2,EXT
jmp UNKNOWN
call ANOTHERUNKNOWN
hlt
