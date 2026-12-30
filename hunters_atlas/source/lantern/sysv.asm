; SPDX-License-Identifier: GPL-2.0-or-later
; Between Windows' way of passing arguments and the game's (System V). See sysv.h.
EXTERN PadReadHere:PROC
.code
; uint64_t SysvCall(f, a, b, c, d, e, g): calls f(a, b, c, d, e, g) the game's way. RDI, RSI and XMM6 to XMM15 are kept, as Windows expects.
SysvCall PROC FRAME
    push rdi
    .pushreg rdi
    push rsi
    .pushreg rsi
    sub rsp, 0A8h
    .allocstack 0A8h
    movaps [rsp], xmm6
    .savexmm128 xmm6, 0
    movaps [rsp+10h], xmm7
    .savexmm128 xmm7, 10h
    movaps [rsp+20h], xmm8
    .savexmm128 xmm8, 20h
    movaps [rsp+30h], xmm9
    .savexmm128 xmm9, 30h
    movaps [rsp+40h], xmm10
    .savexmm128 xmm10, 40h
    movaps [rsp+50h], xmm11
    .savexmm128 xmm11, 50h
    movaps [rsp+60h], xmm12
    .savexmm128 xmm12, 60h
    movaps [rsp+70h], xmm13
    .savexmm128 xmm13, 70h
    movaps [rsp+80h], xmm14
    .savexmm128 xmm14, 80h
    movaps [rsp+90h], xmm15
    .savexmm128 xmm15, 90h
    .endprolog
    mov r11, rcx
    mov rdi, rdx
    mov rsi, r8
    mov rdx, r9
    mov rcx, [rsp+0E0h]
    mov r8, [rsp+0E8h]
    mov r9, [rsp+0F0h]
    xor eax, eax
    call r11
    movaps xmm6, [rsp]
    movaps xmm7, [rsp+10h]
    movaps xmm8, [rsp+20h]
    movaps xmm9, [rsp+30h]
    movaps xmm10, [rsp+40h]
    movaps xmm11, [rsp+50h]
    movaps xmm12, [rsp+60h]
    movaps xmm13, [rsp+70h]
    movaps xmm14, [rsp+80h]
    movaps xmm15, [rsp+90h]
    add rsp, 0A8h
    pop rsi
    pop rdi
    ret
SysvCall ENDP
; int32_t PadReadFromGame(int32_t handle, PadData *p): what the game calls; goes on to PadReadHere the Windows way.
PadReadFromGame PROC FRAME
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    mov ecx, edi
    mov rdx, rsi
    call PadReadHere
    add rsp, 28h
    ret
PadReadFromGame ENDP
END
