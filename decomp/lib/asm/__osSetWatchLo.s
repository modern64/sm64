.set noreorder // don't insert nops after branches

#include "macros.inc"


.section .text, "ax"

glabel __osSetWatchLo
.type __osSetWatchLo, @function
    mtc0  $a0, $18
    nop
    jr    $ra
     nop

// Function type and size let static recompilers (N64Recomp) find this function.
.size __osSetWatchLo, . - __osSetWatchLo
