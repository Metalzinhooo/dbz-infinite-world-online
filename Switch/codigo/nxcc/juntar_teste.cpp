// So no PC: "args lib elf obj..." imprime os argumentos do lld; "nro elf nacp icone saida" empacota.
#include "juntar.h"
#include <cstdio>
#include <cstring>
int main(int c, char **v) {
  if (c > 3 && !strcmp(v[1], "args")) {
    for (auto &s : args_ligar(v[2], std::vector<std::string>(v + 4, v + c), v[3])) printf("\"%s\"\n", s.c_str());
    return 0;
  }
  std::string erro;
  if (c == 6 && !strcmp(v[1], "nro") && fazer_nro(v[2], v[3], v[4], v[5], erro)) return 0;
  fprintf(stderr, "falhou: %s\n", erro.c_str());
  return 1;
}
