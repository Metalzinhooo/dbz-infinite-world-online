// A tela do DBLauncher, no estilo do menu do launcher do PC. Desenha num buffer RGBA 1280x720 (C++ puro: o mesmo
// codigo roda no Switch e na previa do PC).
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "versao.h"

enum { PARADO, PREPARANDO, GERANDO, COMPILANDO, JUNTANDO, PRONTO, FALHOU };
enum { ABA_JOGO, ABA_PROCESSO };
enum { UPD_NADA, UPD_HA, UPD_BAIXANDO, UPD_TROCAR };

struct Estado {
  int passo = PARADO, parou = 0, aba = ABA_JOGO;
  int feitos = 0, total = 0;       // da etapa atual
  long seg = 0, seg_etapa = 0;     // tempo total e da etapa
  std::string disco, atual, erro;
  std::vector<std::string> log, nucleos;
  bool jogo = false, modo_jogo = true, tem_disco = false;
  bool antigo = false;  // o jogo instalado veio de um motor anterior
  int upd = UPD_NADA, upd_pct = 0;
  std::string nova, upd_erro;
};

struct Area { int x, y, w, h; };
extern const Area ABA_1, ABA_2, BOTAO_A, BOTAO_X, BOTAO_Y;

void ui_fonte(const unsigned char *font_bin);  // o font.bin do jogo (Nunito)
void ui_desenhar(uint32_t *px, const Estado &e);
