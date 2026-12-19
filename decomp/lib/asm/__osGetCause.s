.set noreorder // don't insert nops after branches

#include "macros.inc"


.section .text, "ax"

glabel __osGetCause
.type __osGetCause, @function
    mfc0  $v0, $13
    jr    $ra
     nop

    nop

// Function type and size let static recompilers (N64Recomp) find this function.
.size __osGetCause, . - __osGetCause
