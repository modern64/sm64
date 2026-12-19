.set noreorder // don't insert nops after branches

#include "macros.inc"


.section .text, "ax"

glabel __osSetSR
.type __osSetSR, @function
    mtc0  $a0, $12
    nop
    jr    $ra
     nop

// Function type and size let static recompilers (N64Recomp) find this function.
.size __osSetSR, . - __osSetSR
