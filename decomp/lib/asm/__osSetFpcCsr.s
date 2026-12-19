.set noreorder // don't insert nops after branches

#include "macros.inc"


.section .text, "ax"

glabel __osSetFpcCsr
.type __osSetFpcCsr, @function
    cfc1  $v0, $31
    ctc1  $a0, $31
    jr    $ra
     nop

// Function type and size let static recompilers (N64Recomp) find this function.
.size __osSetFpcCsr, . - __osSetFpcCsr
