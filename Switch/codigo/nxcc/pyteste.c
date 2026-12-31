/* Autoteste: Python no console gera o codigo do jogo a partir da .iso.
   Tudo em sdmc:/switch/dbz-montador/ : lib/ (Python), kit/ (ferramentas), gerar.py, jogo.iso */
#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <switch.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>

#define R "/switch/dbz-montador"
u32 __nx_applet_exit_mode = 0;

static PyObject *atualizar(PyObject *s, PyObject *a) {
  fflush(stdout);
  consoleUpdate(NULL);
  appletMainLoop();
  Py_RETURN_NONE;
}
static PyMethodDef funcoes[] = {{"atualizar", atualizar, METH_NOARGS, NULL}, {NULL}};
static struct PyModuleDef tela = {PyModuleDef_HEAD_INIT, "tela", NULL, -1, funcoes};
static PyObject *criar_tela(void) { return PyModule_Create(&tela); }

static int rodar(void) {
  char *argv[] = {R "/gerar.py", R "/kit", R "/saida", R "/jogo.iso"};
  PyConfig c;
  PyStatus st;
  PyImport_AppendInittab("tela", criar_tela);
  PyConfig_InitIsolatedConfig(&c);
  c.write_bytecode = 0;
  c.site_import = 0;
  c.parse_argv = 0;
  c.module_search_paths_set = 1;
  PyConfig_SetBytesString(&c, &c.home, R);
  PyWideStringList_Append(&c.module_search_paths, L"" R "/lib");
  PyConfig_SetBytesArgv(&c, 4, argv);
  PyConfig_SetBytesString(&c, &c.run_filename, argv[0]);
  st = Py_InitializeFromConfig(&c);
  PyConfig_Clear(&c);
  if (PyStatus_Exception(st)) {
    printf("Python nao iniciou: %s\n", st.err_msg ? st.err_msg : "?");
    return 1;
  }
  return Py_RunMain();
}

int main(void) {
  PadState pad;
  consoleInit(NULL);
  mkdir(R "/saida", 0777);
  freopen(R "/erros.log", "w", stderr);
  printf("Gerando o codigo do jogo. Demora varios minutos.\n");
  consoleUpdate(NULL);
  appletSetMediaPlaybackState(true);
  appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
  u64 inicio = armGetSystemTick();
  int r = rodar();
  u64 seg = armTicksToNs(armGetSystemTick() - inicio) / 1000000000;
  fflush(stderr);
  printf("\n%s em %lu min %lu s. Aperte + para sair.\n", r ? "FALHOU (veja erros.log)" : "PRONTO", seg / 60, seg % 60);
  FILE *l = fopen(R "/resultado.log", "w");
  if (l) { fprintf(l, "%s %lu s\n", r ? "FALHOU" : "PRONTO", seg); fclose(l); }
  appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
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
