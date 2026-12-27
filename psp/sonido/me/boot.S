/* Primeras instrucciones del Media Engine al salir del reset. main.c las copia a 0xBFC00040 y deja en 0xBFC00600 la función del
 * juego que sigue y en 0xBFC00604 su argumento.
 * Los pasos (relojes, protección de memoria, Status y pila) son los de meLibHandler, en psp-media-engine-custom-core,
 * Copyright (c) 2026 mcidclan, licencia MIT: ver LICENSE-psp-media-engine-custom-core.md. */
    .set noreorder
    .set noat
    .text
    .global me_boot
    .global me_boot_end
    .ent me_boot
me_boot:
    li      $t0, 0xBC100000
    lw      $t1, 0x50($t0)          /* relojes de los buses del ME y de su memoria */
    ori     $t1, $t1, 0x0F
    sw      $t1, 0x50($t0)
    lw      $t1, 0x40($t0)
    ori     $t1, $t1, 2
    sw      $t1, 0x40($t0)
    li      $t2, -1
    sw      $t2, 0x04($t0)          /* baja las NMI pendientes */
    sync
    li      $t0, 0xBC000000         /* protección de memoria: el ME puede leer y escribir toda la RAM */
    li      $t1, 0xBC000030
1:  sw      $t2, 0($t0)
    addiu   $t0, $t0, 4
    bne     $t0, $t1, 1b
    nop
    sync
    li      $t0, 0x30000000         /* FPU encendida, sin interrupciones, vectores normales */
    mtc0    $t0, $12
    mtc0    $zero, $13
    sync
    mtc0    $zero, $28              /* las dos cachés vacías: 128 líneas de 64 bytes por vía */
    mtc0    $zero, $29
    li      $t0, 0x80000000
    li      $t1, 0x80002000
2:  cache   0x01, 0($t0)
    cache   0x11, 0($t0)
    addiu   $t0, $t0, 64
    bne     $t0, $t1, 2b
    nop
    sync
    li      $sp, 0x80200000         /* fin de los 2 MB de memoria propia del ME */
    li      $t0, 0xBFC00600
    lw      $t9, 0($t0)
    lw      $a0, 4($t0)
    jr      $t9
    addiu   $sp, $sp, -64
me_boot_end:
    .end me_boot
