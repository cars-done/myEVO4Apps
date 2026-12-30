@ SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
@ Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
@ Program start for a QNX 6.5 armle-v7 C++ program: the steps of the crt1.o in BMW's own programs.
    .text
    .arm
    .global _start
    .type _start, %function
_start:
    mov   r7, r0              @ the loader's exit function
    ldr   r4, [sp]
    add   r5, sp, #4
    add   r6, r5, r4, lsl #2
    add   r6, r6, #4
    mov   r3, r6
1:  ldr   ip, [r3], #4
    teq   ip, #0
    bne   1b
    bic   sp, sp, #7
    sub   sp, sp, #8
    str   r7, [sp]
    mov   r0, r4
    mov   r1, r5
    mov   r2, r6
    bl    _init_libc
    ldr   r0, =__preinit_array_start
    ldr   r1, =__preinit_array_end
    bl    _preinit_array
    ldr   r0, =__fini_array_start
    ldr   r1, =__fini_array_end
    bl    _fini_array
    ldr   r0, =__init_array_start
    ldr   r1, =__init_array_end
    bl    _init_array
    mov   r0, r4
    mov   r1, r5
    mov   r2, r6
    bl    main
    bl    exit
2:  b     2b
    .ltorg
