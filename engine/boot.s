.syntax unified
.cpu arm7tdmi
.arm
.section .start, "ax"
.global _start
_start:
 b reset
 .space 188
reset:
 mov r0,#0x04000000
 mov r1,#0x80
 strh r1,[r0]
 mov r1,#0
 add r0,r0,#512
 strh r1,[r0,#8]
 ldr sp,=0x03007e00
 ldr r0,=__iw_src
 ldr r1,=__iw_start
 ldr r2,=__iw_end
copy:
 ldr r3,[r0],#4
 str r3,[r1],#4
 cmp r1,r2
 blo copy
 ldr r0,=__bss_start
 ldr r1,=__bss_end
 mov r2,#0
zero:
 cmp r0,r1
 strlo r2,[r0],#4
 blo zero
 ldr r0,=game
 bx r0
.pool
.section .assets, "a"
.balign 4
.ascii "FLASH1M_V103"
