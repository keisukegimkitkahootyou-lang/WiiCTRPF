.text
    stwu 1,-160(1)
    stw 0,8(1)
    stmw 3,12(1)
    mflr 0
    stw 0,128(1)
    mfcr 0
    stw 0,132(1)
    mfctr 0
    stw 0,136(1)
    mfxer 0
    stw 0,140(1)
    bl frame
    lwz 0,140(1)
    mtxer 0
    lwz 0,136(1)
    mtctr 0
    lwz 0,132(1)
    mtcr 0
    lwz 0,128(1)
    mtlr 0
    lmw 3,12(1)
    lwz 0,8(1)
    addi 1,1,160
    blr
