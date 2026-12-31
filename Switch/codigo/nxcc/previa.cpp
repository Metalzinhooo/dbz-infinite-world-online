// So no PC: desenha as telas em arquivos .bmp, sem abrir janela. uso: previa font.bin pasta
#include "ui.h"
#include <cstdio>
static void salvar(const std::string &p, const Estado &e) {
  static uint32_t px[1280 * 720];
  ui_desenhar(px, e);
  FILE *f = fopen(p.c_str(), "wb");
  unsigned char h[54] = {'B', 'M'};
  auto por = [&](int o, int v) { for (int i = 0; i < 4; i++) h[o + i] = v >> (8 * i); };
  por(2, 54 + 1280 * 720 * 4); por(10, 54); por(14, 40); por(18, 1280); por(22, -720); h[26] = 1; h[28] = 32;
  fwrite(h, 1, 54, f);
  for (uint32_t v : px) {
    uint32_t b = (v & 0xFF00FF00u) | ((v & 255) << 16) | ((v >> 16) & 255);
    fwrite(&b, 4, 1, f);
  }
  fclose(f);
}
int main(int c, char **v) {
  static unsigned char fonte[300000];
  FILE *f = fopen(v[1], "rb");
  if (c < 3 || !f || !fread(fonte, 1, sizeof fonte, f)) return 1;
  ui_fonte(fonte);
  std::string d = v[2];
  Estado e;
  e.jogo = true; e.tem_disco = true; e.disco = "/switch/dbz-iw-online/disc.iso.iso";
  salvar(d + "/inicio.bmp", e);
  e.antigo = true; e.upd = UPD_HA; e.nova = "2.1";
  salvar(d + "/atualizar.bmp", e);
  e.antigo = false; e.upd = UPD_NADA;
  e.passo = COMPILANDO; e.aba = ABA_PROCESSO; e.feitos = 37; e.total = 104; e.seg = 754; e.seg_etapa = 300;
  e.atual = "Compilando code_037.c";
  e.nucleos = {"code_037.c", "code_038.c", "code_039.c"};
  for (int i = 25; i < 37; i++) e.log.push_back("code_0" + std::to_string(i) + ".c compilado em 21 s  (núcleo " + std::to_string(i % 3 + 1) + ")");
  salvar(d + "/processo.bmp", e);
  e.aba = ABA_JOGO;
  salvar(d + "/etapas.bmp", e);
  return 0;
}
