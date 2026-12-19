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
