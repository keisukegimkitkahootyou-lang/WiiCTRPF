.text
    stwu 1,-160(1)
    stw 0,8(1)
    mflr 0
    stw 0,128(1)
    stmw 3,12(1)
    bl 1f
1:  mflr 3
    addi 3,3,hook-1b
    bl frame
    lwz 0,128(1)
    mtlr 0
    lmw 3,12(1)
    lwz 0,8(1)
    addi 1,1,160
    blr
hook:
    stwu 1,-160(1)
    stw 0,8(1)
    stmw 3,12(1)
    mflr 0
    stw 0,128(1)
    mfcr 0
    stw 0,132(1)
    mfxer 0
    stw 0,136(1)
    bl draw
    lwz 0,136(1)
    mtxer 0
    lwz 0,132(1)
    mtcr 0
    lwz 0,128(1)
    mtlr 0
    lmw 3,12(1)
    lwz 0,8(1)
    addi 1,1,160
    lis 12,0x8000
    ori 12,12,0x1660
    mtctr 12
    bctr
