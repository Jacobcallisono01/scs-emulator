.include "../scs.inc"
.org $F800
loop: LDA SPS_LINK_STATUS
 AND #1
 BEQ loop
 LDA SPS_LINK_DATA
 EOR #$FF
 STA SPS_LINK_DATA
 JMP loop
.org $FFFA
.word loop,loop,loop
