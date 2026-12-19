.set noreorder // don't insert nops after branches

#include "macros.inc"


.section .text, "ax"

glabel __osGetSR
.type __osGetSR, @function
    mfc0  $v0, $12
    jr    $ra
     nop

    nop

// Function type and size let static recompilers (N64Recomp) find this function.
.size __osGetSR, . - __osGetSR
