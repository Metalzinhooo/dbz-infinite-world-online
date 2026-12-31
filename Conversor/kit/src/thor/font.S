/* font.bin, made by make_font.py */
#ifdef __APPLE__
    .section __TEXT,__const
    .globl _k_thor_font
_k_thor_font:
#elif defined _WIN32
    .section .rdata,"dr"
    .globl k_thor_font
k_thor_font:
#else
    .section .rodata
    .globl k_thor_font
k_thor_font:
#endif
    .incbin "font.bin"
/* the stages' pictures, for the new selection (thor/ui_select.h): 13 offsets, then 12 JPEGs in the order of the stages' numbers */
#ifdef __APPLE__
    .globl _k_thor_stages
    .p2align 4
_k_thor_stages:
#else
    .globl k_thor_stages
    .balign 16
k_thor_stages:
#endif
    .incbin "stages.pak"
