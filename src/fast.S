// Handwritten for the M1. Each of these must give the same answer as the C version of the same name in hot.c, to the last bit.
.text

// Lists who arrived: the lowest set bit of x12 first, as w11 + its number, to x10. bits: how many bits stand for one of them, as a power of 2
.macro LIST bits
9:  rbit    x13, x12
    clz     x13, x13
    sub     x14, x12, #1
    add     w13, w11, w13, lsr #\bits
    and     x12, x12, x14
    str     w13, [x10], #4
    cbnz    x12, 9b
.endm

// uint32_t move_asm(uint16_t *along, const uint16_t *stop, const uint8_t *pace, uint32_t n, uint32_t *out)
// 64 people at a time: go on by your pace. Almost never has anybody arrived, so first one quick question about all of them together.
.macro MOVE at, twice, a, b
    ldr     q16, [x2, #\at]
    ldp     q\a, q\b, [x0, #\twice]
    ldp     q17, q18, [x1, #\twice]
    uaddw   v\a\().8h, v\a\().8h, v16.8b
    uaddw2  v\b\().8h, v\b\().8h, v16.16b
    stp     q\a, q\b, [x0, #\twice]
    cmhs    v\a\().8h, v\a\().8h, v17.8h
    cmhs    v\b\().8h, v\b\().8h, v18.8h
.endm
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
    .p2align 5
1:  MOVE    0, 0, 0, 1
    MOVE    16, 32, 2, 3
    MOVE    32, 64, 4, 5
    MOVE    48, 96, 6, 7
    uzp1    v0.16b, v0.16b, v1.16b
    uzp1    v2.16b, v2.16b, v3.16b
    uzp1    v4.16b, v4.16b, v5.16b
    uzp1    v6.16b, v6.16b, v7.16b
    orr     v16.16b, v0.16b, v2.16b
    orr     v17.16b, v4.16b, v6.16b
    orr     v16.16b, v16.16b, v17.16b
    shrn    v16.8b, v16.8h, #4
    fmov    x12, d16
    cbnz    x12, 3f
2:  add     x0, x0, #128
    add     x1, x1, #128
    add     x2, x2, #64
    add     w11, w11, #64
    subs    w3, w3, #64
    b.ne    1b
    sub     x0, x10, x4
    lsr     x0, x0, #2
    ret
3:  and     v0.16b, v0.16b, v31.16b // one bit for each of the 64
    and     v2.16b, v2.16b, v31.16b
    and     v4.16b, v4.16b, v31.16b
    and     v6.16b, v6.16b, v31.16b
    addp    v0.16b, v0.16b, v2.16b
    addp    v4.16b, v4.16b, v6.16b
    addp    v0.16b, v0.16b, v4.16b
    addp    v0.16b, v0.16b, v0.16b
    fmov    x12, d0
    LIST    0
    b       2b

// void feel_asm(uint8_t *food, uint8_t *mood, const uint8_t *paid, uint32_t n)
// 64 people at a time, all in 8 bits: hungrier by one, then the mood goes a sixteenth of the way to where it wants to be. 5 instructions for 16 people.
.macro FEEL at
    ldp     q0, q1, [x0, #\at]
    ldp     q4, q5, [x1, #\at]
    ldp     q16, q17, [x2, #\at]
    uqsub   v0.16b, v0.16b, v30.16b
    uqsub   v1.16b, v1.16b, v30.16b
    add     v16.16b, v16.16b, v31.16b
    add     v17.16b, v17.16b, v31.16b
    stp     q0, q1, [x0, #\at]
    usra    v16.16b, v0.16b, #1
    usra    v17.16b, v1.16b, #1
    uhsub   v16.16b, v16.16b, v4.16b
    uhsub   v17.16b, v17.16b, v5.16b
    ssra    v4.16b, v16.16b, #3
    ssra    v5.16b, v17.16b, #3
    stp     q4, q5, [x1, #\at]
.endm
.p2align 6
.globl _feel_asm
_feel_asm:
    movi    v30.16b, #1
    movi    v31.16b, #48
    subs    w3, w3, #64
    b.lo    2f
    .p2align 5
1:  FEEL    0
    FEEL    32
    add     x0, x0, #64
    add     x1, x1, #64
    add     x2, x2, #64
    subs    w3, w3, #64
    b.hs    1b
2:  adds    w3, w3, #64
    b.eq    4f
3:  ldr     q0, [x0]
    ldr     q4, [x1]
    ldr     q16, [x2], #16
    uqsub   v0.16b, v0.16b, v30.16b
    add     v16.16b, v16.16b, v31.16b
    usra    v16.16b, v0.16b, #1
    uhsub   v16.16b, v16.16b, v4.16b
    ssra    v4.16b, v16.16b, #3
    str     q0, [x0], #16
    str     q4, [x1], #16
    subs    w3, w3, #16
    b.ne    3b
4:  ret

// uint32_t drive_asm(int32_t *pos, int32_t *speed, const int32_t *top, const int32_t *gap, const int32_t *end, uint32_t n, uint32_t *out)
// 16 vehicles at a time: speed up, but not over the limit and not into the one ahead.
.macro DRIVE at, m, n
    ldp     q0, q1, [x1, #\at]
    ldp     q16, q17, [x3, #\at]
    ldp     q4, q5, [x2, #\at]
    add     v0.4s, v0.4s, v30.4s
    add     v1.4s, v1.4s, v30.4s
    sshr    v16.4s, v16.4s, #5
    sshr    v17.4s, v17.4s, #5
    smin    v0.4s, v0.4s, v4.4s
    smin    v1.4s, v1.4s, v5.4s
    ldp     q20, q21, [x0, #\at]
    smin    v0.4s, v0.4s, v16.4s
    smin    v1.4s, v1.4s, v17.4s
    ldp     q\m, q\n, [x4, #\at]
    smax    v0.4s, v0.4s, v31.4s
    smax    v1.4s, v1.4s, v31.4s
    stp     q0, q1, [x1, #\at]
    add     v20.4s, v20.4s, v0.4s
    add     v21.4s, v21.4s, v1.4s
    stp     q20, q21, [x0, #\at]
    cmge    v\m\().4s, v20.4s, v\m\().4s
    cmge    v\n\().4s, v21.4s, v\n\().4s
.endm
.p2align 6
.globl _drive_asm
_drive_asm:
    mov     w9, #54                 // ACC: 65536 / 1200
    dup     v30.4s, w9
    movi    v31.2d, #0
    mov     x10, x6
    mov     w11, #0
    .p2align 5
1:  DRIVE   0, 24, 25
    DRIVE   32, 26, 27
    uzp1    v24.8h, v24.8h, v25.8h
    uzp1    v26.8h, v26.8h, v27.8h
    uzp1    v24.16b, v24.16b, v26.16b
    shrn    v24.8b, v24.8h, #4      // four bits for each of the 16
    fmov    x12, d24
    ands    x12, x12, #0x1111111111111111
    rbit    x13, x12                // always writes down the first one, but only keeps the line if there was one: nothing to guess
    clz     x13, x13
    add     w13, w11, w13, lsr #2
    str     w13, [x10]
    cset    x15, ne
    add     x10, x10, x15, lsl #2
    sub     x14, x12, #1
    ands    x12, x12, x14
    b.ne    3f                      // two or more is rare
2:  add     x0, x0, #64
    add     x1, x1, #64
    add     x2, x2, #64
    add     x3, x3, #64
    add     x4, x4, #64
    add     w11, w11, #16
    subs    w5, w5, #16
    b.ne    1b
    sub     x0, x10, x6
    lsr     x0, x0, #2
    ret
3:  LIST    2
    b       2b

// uint32_t sweep_asm(uint16_t (*dist)[32], const uint16_t *order, const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes)
// One pass over all crossings: is it shorter to go by one of my neighbours? For 32 destinations at once, in 4 registers that never leave the processor while a crossing is worked on.
// It always looks at 4 roads, so there is nothing to guess; those that are not there cost FAR_OFF (see HOT_GONE).
.macro BY from, lane
    ubfx    x12, x15, #\from, #16
    dup     v28.8h, v29.h[\lane]
    add     x12, x0, x12, lsl #6
    ldp     q20, q21, [x12]
    ldp     q22, q23, [x12, #32]
    uqadd   v20.8h, v20.8h, v28.8h
    uqadd   v21.8h, v21.8h, v28.8h
    uqadd   v22.8h, v22.8h, v28.8h
    uqadd   v23.8h, v23.8h, v28.8h
    umin    v0.8h, v0.8h, v20.8h
    umin    v1.8h, v1.8h, v21.8h
    umin    v2.8h, v2.8h, v22.8h
    umin    v3.8h, v3.8h, v23.8h
.endm
.p2align 6
.globl _sweep_asm
_sweep_asm:
    adrp    x8, _HOT_GONE@PAGE
    add     x8, x8, _HOT_GONE@PAGEOFF
    movi    v30.2d, #0              // did anything get shorter?
    movi    v31.2d, #0
    .p2align 5
1:  ldrh    w10, [x1], #2
    add     x12, x2, x10, lsl #1
    ldr     w13, [x12]              // its roads: from the low half to the high half
    add     x7, x0, x10, lsl #6
    lsr     w14, w13, #16
    and     w13, w13, #0xffff
    sub     w14, w14, w13
    ldp     q0, q1, [x7]
    ldp     q2, q3, [x7, #32]
    sub     w9, w14, #1
    mov     v4.16b, v0.16b
    mov     v5.16b, v1.16b
    mov     v6.16b, v2.16b
    mov     v7.16b, v3.16b
    cmp     w9, #4
    b.hs    4f
    add     x12, x3, x13, lsl #1
    ldr     x15, [x12]              // where the 4 roads go
    add     x12, x4, x13, lsl #1
    ldr     d29, [x12]              // what they cost
    ldr     d28, [x8, x14, lsl #3]
    orr     v29.8b, v29.8b, v28.8b
    BY      0, 0
    BY      16, 1
    BY      32, 2
    BY      48, 3
2:  eor     v4.16b, v4.16b, v0.16b
    eor     v5.16b, v5.16b, v1.16b
    eor     v6.16b, v6.16b, v2.16b
    eor     v7.16b, v7.16b, v3.16b
    stp     q0, q1, [x7]
    stp     q2, q3, [x7, #32]
    orr     v4.16b, v4.16b, v5.16b
    orr     v6.16b, v6.16b, v7.16b
    orr     v30.16b, v30.16b, v4.16b
    orr     v31.16b, v31.16b, v6.16b
3:  subs    w5, w5, #1
    b.ne    1b
    orr     v30.16b, v30.16b, v31.16b
    umaxv   h30, v30.8h
    fmov    w0, s30
    ret
4:  cbz     w14, 3b                 // a big crossing, one road after the other
    add     x16, x4, x13, lsl #1
    add     x13, x3, x13, lsl #1
5:  ldrh    w15, [x13], #2
    ld1     {v29.h}[0], [x16], #2
    BY      0, 0
    subs    w14, w14, #1
    b.ne    5b
    b       2b

// void pick_asm(uint8_t *next, const uint16_t (*dist)[32], const uint16_t *first, const uint16_t *to, const uint16_t *cost, uint32_t nodes)
// The distances are finished, so the way out is the first road that gives exactly this distance: the last road, unless an earlier one does.
.macro WAY from, lane, name
    ubfx    x12, x15, #\from, #16
    dup     v28.8h, v29.h[\lane]
    add     x12, x1, x12, lsl #6
    ldp     q20, q21, [x12]
    ldp     q22, q23, [x12, #32]
    uqadd   v20.8h, v20.8h, v28.8h
    uqadd   v21.8h, v21.8h, v28.8h
    uqadd   v22.8h, v22.8h, v28.8h
    uqadd   v23.8h, v23.8h, v28.8h
    cmeq    v20.8h, v20.8h, v0.8h
    cmeq    v21.8h, v21.8h, v1.8h
    cmeq    v22.8h, v22.8h, v2.8h
    cmeq    v23.8h, v23.8h, v3.8h
    uzp1    v20.16b, v20.16b, v21.16b
    uzp1    v22.16b, v22.16b, v23.16b
    bit     v4.16b, \name\().16b, v20.16b
    bit     v5.16b, \name\().16b, v22.16b
.endm
.p2align 6
.globl _pick_asm
_pick_asm:
    adrp    x8, _HOT_GONE@PAGE
    add     x8, x8, _HOT_GONE@PAGEOFF
    movi    v24.16b, #0
    movi    v25.16b, #1
    movi    v26.16b, #2
    movi    v27.2d, #0xffffffffffffffff
    mov     x7, x1                  // the crossing
    ldrh    w13, [x2], #2
    .p2align 5
1:  ldrh    w16, [x2], #2           // its roads: from w13 to w16
    ldp     q0, q1, [x7], #32
    ldp     q2, q3, [x7], #32
    sub     w14, w16, w13
    sub     w9, w14, #1
    dup     v4.16b, w9
    dup     v5.16b, w9
    cmp     w9, #4
    b.hs    4f
    add     x12, x3, x13, lsl #1
    ldr     x15, [x12]
    add     x12, x4, x13, lsl #1
    ldr     d29, [x12]
    ldr     d28, [x8, x14, lsl #3]
    orr     v29.8b, v29.8b, v28.8b
    WAY     32, 2, v26
    WAY     16, 1, v25
    WAY     0, 0, v24
2:  cmeq    v0.8h, v0.8h, v27.8h    // no way at all: 255
    cmeq    v1.8h, v1.8h, v27.8h
    cmeq    v2.8h, v2.8h, v27.8h
    cmeq    v3.8h, v3.8h, v27.8h
    uzp1    v0.16b, v0.16b, v1.16b
    uzp1    v2.16b, v2.16b, v3.16b
    orr     v4.16b, v4.16b, v0.16b
    orr     v5.16b, v5.16b, v2.16b
    stp     q4, q5, [x0]
    add     x0, x0, #1024           // NODES
    mov     w13, w16
    subs    w5, w5, #1
    b.ne    1b
    ret
4:  cbz     w14, 2b                 // a big crossing, one road after the other, from the last but one to the first
5:  subs    w9, w9, #1
    b.lo    2b
    add     w12, w13, w9
    ldrh    w15, [x3, x12, lsl #1]
    ldr     h29, [x4, x12, lsl #1]
    dup     v6.16b, w9
    WAY     0, 0, v6
    b       5b
