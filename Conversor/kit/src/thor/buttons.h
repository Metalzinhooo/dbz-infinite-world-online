#pragma once
#include <stdint.h>
int button_mark(char c, float x, float y);
uint32_t button_color(char c);
/* (gs_gles.c) a texture of the game's just decoded, the hash of its upload, the picture's size in it, moved a pixel right or
   not (text_relief): how many times bigger it was made */
int buttons_texture(uint64_t hash, uint32_t **pixels, uint32_t tw, uint32_t th, uint32_t pw, uint32_t ph, int relief);
