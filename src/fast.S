// Handwritten for the M1. Each of these must give the same answer as the C version of the same name in hot.c, to the last bit.
.text

// uint32_t move_asm(uint16_t *along, const uint16_t *stop, const uint8_t *pace, uint32_t n, uint32_t *out)
// 64 people at a time: go on by your pace, then one bit for each who got there. Almost always none did, and that costs one branch.
.p2align 6
.globl _move_asm
_move_asm:
    movz    x9, #0x0201
    movk    x9, #0x0804, lsl #16
    movk    x9, #0x2010, lsl #32
    movk    x9, #0x8040, lsl #48
    dup     v31.2d, x9              // 1, 2, 4 ... 128, twice
    mov     x10, x4                 // where the next name goes
    mov     w11, #0                 // the first of these 64
1:  ldp     q16, q17, [x2], #32
    ldp     q18, q19, [x2], #32
    ldp     q0, q1, [x0]
    ldp     q2, q3, [x0, #32]
    ldp     q4, q5, [x0, #64]
    ldp     q6, q7, [x0, #96]
    uaddw   v0.8h, v0.8h, v16.8b
    uaddw2  v1.8h, v1.8h, v16.16b
    uaddw   v2.8h, v2.8h, v17.8b
    uaddw2  v3.8h, v3.8h, v17.16b
    uaddw   v4.8h, v4.8h, v18.8b
    uaddw2  v5.8h, v5.8h, v18.16b
    uaddw   v6.8h, v6.8h, v19.8b
    uaddw2  v7.8h, v7.8h, v19.16b
    ldp     q20, q21, [x1], #32
    ldp     q22, q23, [x1], #32
    ldp     q24, q25, [x1], #32
    ldp     q26, q27, [x1], #32
    stp     q0, q1, [x0], #32
    stp     q2, q3, [x0], #32
    stp     q4, q5, [x0], #32
    stp     q6, q7, [x0], #32
    cmhs    v0.8h, v0.8h, v20.8h
    cmhs    v1.8h, v1.8h, v21.8h
    cmhs    v2.8h, v2.8h, v22.8h
    cmhs    v3.8h, v3.8h, v23.8h
    cmhs    v4.8h, v4.8h, v24.8h
    cmhs    v5.8h, v5.8h, v25.8h
    cmhs    v6.8h, v6.8h, v26.8h
    cmhs    v7.8h, v7.8h, v27.8h
    uzp1    v0.16b, v0.16b, v1.16b
    uzp1    v2.16b, v2.16b, v3.16b
    uzp1    v4.16b, v4.16b, v5.16b
    uzp1    v6.16b, v6.16b, v7.16b
    and     v0.16b, v0.16b, v31.16b
    and     v2.16b, v2.16b, v31.16b
    and     v4.16b, v4.16b, v31.16b
    and     v6.16b, v6.16b, v31.16b
    addp    v0.16b, v0.16b, v2.16b
    addp    v4.16b, v4.16b, v6.16b
    addp    v0.16b, v0.16b, v4.16b
    addp    v0.16b, v0.16b, v0.16b
    fmov    x12, d0
    cbnz    x12, 3f
2:  add     w11, w11, #64
    subs    w3, w3, #64
    b.ne    1b
    sub     x0, x10, x4
    lsr     x0, x0, #2
    ret
3:  rbit    x13, x12
    clz     x13, x13
    add     w13, w13, w11
    str     w13, [x10], #4
    sub     x13, x12, #1
    ands    x12, x12, x13
    b.ne    3b
    b       2b

// uint32_t sweep_asm(uint16_t (*dist)[32], const uint16_t *order, const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes)
// One pass over all crossings: is it shorter to go by one of my neighbours? For 32 destinations at once, in 4 registers that never leave the processor while a crossing is worked on.
.p2align 6
.globl _sweep_asm
_sweep_asm:
    movi    v30.2d, #0              // did anything get shorter?
    movi    v31.2d, #0
1:  ldrh    w10, [x1], #2
    add     x12, x2, x10, lsl #1
    ldrh    w13, [x12]              // its roads: from here
    ldrh    w14, [x12, #2]          // to here
    add     x7, x0, x10, lsl #6
    add     x15, x3, x13, lsl #1
    add     x16, x4, x13, lsl #1
    subs    w14, w14, w13
    b.eq    6f
    ldp     q0, q1, [x7]
    ldp     q2, q3, [x7, #32]
    mov     v4.16b, v0.16b
    mov     v5.16b, v1.16b
    mov     v6.16b, v2.16b
    mov     v7.16b, v3.16b
3:  ldrh    w12, [x15], #2
    ld1r    {v16.8h}, [x16], #2
    add     x12, x0, x12, lsl #6
    ldp     q20, q21, [x12]
    ldp     q22, q23, [x12, #32]
    uqadd   v20.8h, v20.8h, v16.8h
    uqadd   v21.8h, v21.8h, v16.8h
    uqadd   v22.8h, v22.8h, v16.8h
    uqadd   v23.8h, v23.8h, v16.8h
    umin    v0.8h, v0.8h, v20.8h
    umin    v1.8h, v1.8h, v21.8h
    umin    v2.8h, v2.8h, v22.8h
    umin    v3.8h, v3.8h, v23.8h
    subs    w14, w14, #1
    b.ne    3b
    stp     q0, q1, [x7]
    stp     q2, q3, [x7, #32]
    eor     v4.16b, v4.16b, v0.16b
    eor     v5.16b, v5.16b, v1.16b
    eor     v6.16b, v6.16b, v2.16b
    eor     v7.16b, v7.16b, v3.16b
    orr     v4.16b, v4.16b, v5.16b
    orr     v6.16b, v6.16b, v7.16b
    orr     v30.16b, v30.16b, v4.16b
    orr     v31.16b, v31.16b, v6.16b
6:  subs    w5, w5, #1
    b.ne    1b
    orr     v30.16b, v30.16b, v31.16b
    umaxv   h30, v30.8h
    fmov    w0, s30
    ret
