// Autoteste: compila um arquivo C no console e grava o resultado num log.
#include <switch.h>
#include <cstdio>
#include <string>
#include <vector>

void nxcc_iniciar();
bool nxcc_compilar(const std::vector<const char *> &, std::string &);

extern "C" { u32 __nx_applet_exit_mode = 0; }

int main() {
  consoleInit(NULL);
  FILE *f = fopen("sdmc:/nxcc-teste.c", "w");
  if (f) { fputs("int soma(int a,int b){return a+b;}\n", f); fclose(f); }
  printf("compilando...\n");
  consoleUpdate(NULL);
  nxcc_iniciar();
  std::string erros;
  bool ok = nxcc_compilar({"-triple", "aarch64-none-elf", "-target-cpu", "cortex-a57", "-emit-obj", "-O2",
                           "-mrelocation-model", "pic", "-pic-level", "2", "-pic-is-pie",
                           "-o", "sdmc:/nxcc-teste.o", "-x", "c", "sdmc:/nxcc-teste.c"}, erros);
  printf("%s\n%s", ok ? "COMPILOU" : "FALHOU", erros.c_str());
  FILE *l = fopen("sdmc:/nxcc-teste.log", "w");
  if (l) { fprintf(l, "%s\n%s", ok ? "COMPILOU" : "FALHOU", erros.c_str()); fclose(l); }
  printf("\nAperte + para sair.\n");
  PadState pad;
  padConfigureInput(1, HidNpadStyleSet_NpadStandard);
  padInitializeDefault(&pad);
  while (appletMainLoop()) {
    padUpdate(&pad);
    if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
    consoleUpdate(NULL);
  }
  consoleExit(NULL);
  return 0;
}
