// Que versao e esta e o que a ultima publicacao do GitHub oferece (C++ puro: testavel no PC).
#pragma once
#include <string>

#define VERSAO "2.0.2"
#define REPO "Metalzinhooo/dbz-infinite-world-online"

struct Novidade {
  std::string versao, url, sha;  // sha em hexadecimal, 64 letras
  long long tamanho = 0;
};

// resposta de releases/latest -> true se ha uma versao maior que `atual` com um arquivo -switch.nro conferivel
bool ler_novidade(const std::string &json, const std::string &atual, Novidade &n);
