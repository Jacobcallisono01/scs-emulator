; Display the bundled Jacobcallisono logo in Mode 6 using only 8 KiB VRAM.
; Build from the project root:
; python3 scsbuild.py asm examples/image_mode6.asm --rom-size 8 -o examples/image_mode6.scs
.include "../scs.inc"
SRC   = $10
DST   = $12
PAGES = $14

.org $E000
reset:
    SEI
    CLD
    LDA #$06
    STA SCREEN

    ; Load the 16 master-palette indices used by this 4-bpp image.
    LDX #$00
palette_loop:
    LDA palette_data,X
    STA BITMAP_PALETTE,X
    INX
    CPX #$10
    BNE palette_loop

    ; Copy 25 * 256 bytes = 6400 bytes to VRAM bank 0 at $2000.
    LDA #<image_data
    STA SRC
    LDA #>image_data
    STA SRC+1
    LDA #<$2000
    STA DST
    LDA #>$2000
    STA DST+1
    LDA #25
    STA PAGES
    LDY #$00
copy_page:
copy_byte:
    LDA (SRC),Y
    STA (DST),Y
    INY
    BNE copy_byte
    INC SRC+1
    INC DST+1
    DEC PAGES
    BNE copy_page
    STP

irq:
    RTI

; Keep the code area clear and place the graphics asset below the vectors.
.org $E100
palette_data:
.incbin "jacobcallisono-logo-mode6.pal"
image_data:
.incbin "jacobcallisono-logo-mode6.bin"

.org $FFFA
.word irq,reset,irq
