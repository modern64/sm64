.set noat      // allow manual use of $at
.set noreorder // don't insert nops after branches

#include "macros.inc"

.section .text, "ax"

glabel sqrtf
.type sqrtf, @function
    jr $ra
     sqrt.s $f0, $f12

// Function type and size let static recompilers (N64Recomp) find this function.
.size sqrtf, . - sqrtf
