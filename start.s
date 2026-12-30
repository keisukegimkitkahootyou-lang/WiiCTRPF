.text
.globl _start
_start:                     # 0x800095DC から毎フレーム呼ばれる
    stwu 1,-160(1)
    stw 0,8(1)
    mflr 0
    stw 0,144(1)
    mfcr 0
    stw 0,12(1)
    mfctr 0
    stw 0,16(1)
    mfxer 0
    stw 0,20(1)
    stmw 3,24(1)
    lis 3,hook@ha
    addi 3,3,hook@l
    bl frame
    lmw 3,24(1)
    lwz 0,20(1)
    mtxer 0
    lwz 0,16(1)
    mtctr 0
    lwz 0,12(1)
    mtcr 0
    lwz 0,144(1)
    mtlr 0
    lwz 0,8(1)
    addi 1,1,160
    lwz 12,0(3)             # 元の命令
    b game_return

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
