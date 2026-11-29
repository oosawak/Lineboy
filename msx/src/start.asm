.module start
.globl _main, _audio_tick
.globl s__DATA, l__DATA
.globl _screen5, _stick, _trigger, _install_vblank, _halt_frame, _vram_out

.area _CODE
_start::
    ld hl,#s__DATA
    ld bc,#l__DATA
clear:
    ld a,b
    or c
    jr z,ready
    xor a
    ld (hl),a
    inc hl
    dec bc
    jr clear
ready:
    call _main
stop:
    halt
    jr stop
_screen5::
    push ix
    push iy
    ld a,#5
    call #0x005f
    pop iy
    pop ix
    ret
_stick::
    push ix
    push iy
    call #0x00d5
    pop iy
    pop ix
    ret
_trigger::
    push ix
    push iy
    call #0x00d8
    pop iy
    pop ix
    ret
; SDCC call 1: HL = source, DE = count. OTIR provides the VDP write spacing.
_vram_out::
    ld c,#0x98
vram_page:
    ld a,d
    or a
    jr z,vram_tail
    ld b,#0
    otir
    dec d
    jr vram_page
vram_tail:
    ld a,e
    or a
    ret z
    ld b,e
    otir
    ret
_halt_frame::
    halt
    ret
_install_vblank::
    di
    ld a,#0xc3
    ld (#0xfd9f),a
    ld hl,#tick
    ld (#0xfda0),hl
    ei
    ret
tick:
    push af
    push bc
    push de
    push hl
    push ix
    push iy
    call _audio_tick
    pop iy
    pop ix
    pop hl
    pop de
    pop bc
    pop af
    ret

.area _HOME
.area _INITIALIZER
.area _GSINIT
.area _GSFINAL
.area _DATA
.area _BSS
.area _HEAP
