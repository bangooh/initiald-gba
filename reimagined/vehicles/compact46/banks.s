.section .rodata
.balign 4
.global truenoArt
truenoArt: .incbin "lamp34/lights.bin"
.balign 4
.global turnArt22
turnArt22: .incbin "garage/turn22/turn.bin"
.balign 4
.global spinArt25
spinArt25: .incbin "garage/wheels25/spin.bin"
.balign 4
.global rear44
rear44: .incbin "spin44/rear.bin"
.section .note.GNU-stack,"",%progbits
