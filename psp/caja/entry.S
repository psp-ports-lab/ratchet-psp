/* Entrada de excepciones. El despachador del firmware deja v0 y v1 en los registros de control 4 y 5 de COP0.
 * Memoria del juego (palabras): 0 cuántas veces entró, 1 EPC, 2 Cause, 3 BadVAddr, 4 Status, 5 FCSR, 6 HI, 7 LO,
 * 8-39 registros, 40 en adelante pila de reserva hasta 1024. Solo se guarda la primera excepción. */
    .set noreorder
    .set noat
    .text
    .global crash_entry
    .ent crash_entry
crash_entry:
    nop                     /* el firmware usa estas dos palabras */
    nop
    la      $v0, crash_args
    lw      $v0, 0($v0)
    lw      $v1, 0($v0)
    addiu   $v1, $v1, 1
    sw      $v1, 0($v0)
    addiu   $v1, $v1, -1
    bnez    $v1, 3f
    nop
    sw      $1, 36($v0)
    sw      $4, 48($v0)
    sw      $5, 52($v0)
    sw      $6, 56($v0)
    sw      $7, 60($v0)
    sw      $8, 64($v0)
    sw      $9, 68($v0)
    sw      $10, 72($v0)
    sw      $11, 76($v0)
    sw      $12, 80($v0)
    sw      $13, 84($v0)
    sw      $14, 88($v0)
    sw      $15, 92($v0)
    sw      $16, 96($v0)
    sw      $17, 100($v0)
    sw      $18, 104($v0)
    sw      $19, 108($v0)
    sw      $20, 112($v0)
    sw      $21, 116($v0)
    sw      $22, 120($v0)
    sw      $23, 124($v0)
    sw      $24, 128($v0)
    sw      $25, 132($v0)
    sw      $26, 136($v0)
    sw      $27, 140($v0)
    sw      $28, 144($v0)
    sw      $29, 148($v0)
    sw      $30, 152($v0)
    sw      $31, 156($v0)
    cfc0    $v1, $4
    sw      $v1, 40($v0)
    cfc0    $v1, $5
    sw      $v1, 44($v0)
    mfc0    $v1, $14
    sw      $v1, 4($v0)
    mfc0    $v1, $13
    sw      $v1, 8($v0)
    mfc0    $v1, $8
    sw      $v1, 12($v0)
    mfc0    $v1, $12
    sw      $v1, 16($v0)
    mfhi    $v1
    sw      $v1, 24($v0)
    mflo    $v1
    sw      $v1, 28($v0)
    mfc0    $v1, $12
    lui     $a0, 0x2000     /* CU1: el hilo usa la FPU */
    and     $v1, $v1, $a0
    beqz    $v1, 1f
    nop
    cfc1    $v1, $31
    sw      $v1, 20($v0)
    ctc1    $zero, $31
1:
    /* franja naranja en los dos cuadros: se ve aunque después no corra nada más */
    lui     $a0, 0x4400
    lui     $v1, 0x4400
    ori     $v1, $v1, 0x7FFC
2:  sw      $v1, 0($v1)
    bne     $v1, $a0, 2b
    addiu   $v1, $v1, -4
    lui     $a0, 0x4408
    ori     $a0, $a0, 0x8000
    ori     $v1, $a0, 0x7FFC
2:  sw      $v1, 0($v1)
    bne     $v1, $a0, 2b
    addiu   $v1, $v1, -4
    /* primera vez: misma pila, alineada; si volvió a fallar, la de reserva */
    li      $v1, -16
    and     $sp, $sp, $v1
    b       4f
    addiu   $sp, $sp, -64
3:  addiu   $sp, $v0, 4032
4:  la      $v1, crash_args
    lw      $v1, 4($v1)
    mtc0    $v1, $14        /* eret sigue en la función del juego */
    mfc0    $v1, $12
    ori     $v1, $v1, 0x11  /* modo usuario, interrupciones encendidas */
    mtc0    $v1, $12
    nop
    nop
    sync
    eret
    nop
    .end crash_entry
