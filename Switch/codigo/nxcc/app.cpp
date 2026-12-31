// DBLauncher: uma tela e um botao. O Switch gera e compila o codigo do jogo a partir da .iso da pessoa.
// Os arquivos de apoio vao dentro do .nro (romfs) e sao copiados para o cartao na primeira vez.
#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <switch.h>
#include <SDL2/SDL.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "juntar.h"
#include "ui.h"
#include "rede.h"

void nxcc_iniciar();
bool nxcc_compilar(const std::vector<const char *> &, std::string &);
bool nxcc_ligar(const std::vector<const char *> &, std::string &);

#define RAIZ "/switch/DBLauncher"
#define DADOS RAIZ "/dados"
#define SAIDA RAIZ "/saida"
#define FONTES SAIDA "/gen-infinite-world"
#define OBJ RAIZ "/obj"
#define PASTA_JOGO "/switch/dbz-iw-online"
#define JOGO PASTA_JOGO "/dbz-infinite-world-online.nro"
#define DISCO PASTA_JOGO "/disc.iso"
#define FEITO RAIZ "/jogo.versao"  // de que motor saiu o jogo instalado

// ---------------------------------------------------------------- trabalho (em outra thread)
static std::atomic<int> s_passo{PARADO};
static std::atomic<int> s_feitos{0}, s_total{0}, s_proximo{0}, s_erros{0};
static std::string s_iso, s_erro;
static int s_parou_em = 0;
static std::vector<std::string> s_fontes, s_wraps;
static Mutex s_trava;

// o que a tela mostra do processo (protegido por s_trava)
static std::vector<std::string> s_log;
static std::string s_atual, s_nucleo[3];
static std::atomic<u64> s_inicio_etapa{0};

static void dizer(const std::string &t) {
  mutexLock(&s_trava);
  s_atual = t;
  mutexUnlock(&s_trava);
}

static void registrar(const std::string &t) {
  mutexLock(&s_trava);
  s_log.push_back(t);
  if (s_log.size() > 40) s_log.erase(s_log.begin());
  FILE *f = fopen(RAIZ "/processo.log", "a");  // tudo fica tambem no cartao
  if (f) { fprintf(f, "%s\n", t.c_str()); fclose(f); }
  mutexUnlock(&s_trava);
}

static void etapa(int passo, int total) {
  s_feitos = 0;
  s_total = total;
  s_inicio_etapa = armGetSystemTick();
  s_passo = passo;
  dizer("");
}

// o gerador (Python) manda cada linha que escreve para ca
static PyObject *tela_linha(PyObject *, PyObject *args) {
  const char *t;
  if (!PyArg_ParseTuple(args, "s", &t)) return NULL;
  if (!strncmp(t, "> ", 2)) {
    static bool primeiro = true;
    if (!primeiro) s_feitos++;
    primeiro = false;
    dizer(std::string("Rodando ") + (t + 2));
  }
  if (*t) registrar(t);
  Py_RETURN_NONE;
}
static PyMethodDef TELA_FUNCOES[] = {{"linha", tela_linha, METH_VARARGS, NULL}, {NULL, NULL, 0, NULL}};
static PyModuleDef TELA_MODULO = {PyModuleDef_HEAD_INIT, "tela", NULL, -1, TELA_FUNCOES, NULL, NULL, NULL, NULL};
static PyObject *criar_tela() { return PyModule_Create(&TELA_MODULO); }

static int contar(const std::string &p) {
  DIR *d = opendir(p.c_str());
  if (!d) return 1;
  int n = 0;
  while (dirent *e = readdir(d))
    if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) n += contar(p + "/" + e->d_name);
  closedir(d);
  return n;
}

static bool existe(const std::string &p) { struct stat st; return stat(p.c_str(), &st) == 0; }

static bool copiar(const std::string &de, const std::string &para) {
  if (DIR *d = opendir(de.c_str())) {
    mkdir(para.c_str(), 0777);
    bool ok = true;
    while (dirent *e = readdir(d)) {
      if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
      ok = copiar(de + "/" + e->d_name, para + "/" + e->d_name) && ok;
    }
    closedir(d);
    return ok;
  }
  dizer("Copiando " + para.substr(para.rfind(47) + 1));
  s_feitos++;
  FILE *a = fopen(de.c_str(), "rb"), *b = fopen(para.c_str(), "wb");
  bool ok = a && b;
  static char buf[1 << 16];
  size_t n;
  while (ok && (n = fread(buf, 1, sizeof buf, a)) > 0) ok = fwrite(buf, 1, n, b) == n;
  if (a) fclose(a);
  if (b) ok = fclose(b) == 0 && ok;
  return ok;
}

static void falhar(const std::string &msg) {
  mutexLock(&s_trava);
  if (s_erro.empty()) s_erro = msg;
  mutexUnlock(&s_trava);
  FILE *f = fopen(RAIZ "/erros.log", "a");
  if (f) { fprintf(f, "%s\n", msg.c_str()); fclose(f); }
  registrar("ERRO: " + msg.substr(0, 200));
  s_parou_em = s_passo;
  s_passo = FALHOU;
}

static const char *RODAR =
    "import sys, tela\n"
    "def dizer(e):\n"
    "    tela.linha('%s: %s' % (type(e).__name__, str(e)[:300]))\n"
    "    r = e.__traceback__\n"
    "    while r:\n"
    "        c = r.tb_frame.f_code\n"
    "        tela.linha('  em %s, linha %d (%s)' % (c.co_filename.rsplit('/', 1)[-1], r.tb_lineno, c.co_name))\n"
    "        r = r.tb_next\n"
    "ok = False\n"
    "try:\n"
    "    import runpy\n"
    "    argumentos = list(sys.argv)\n"
    "    runpy.run_path(argumentos[0], run_name='__main__')\n"
    "    ok = True\n"
    "except SystemExit as e:\n"
    "    ok = e.code in (None, 0)\n"
    "    if not ok: dizer(e)\n"
    "except BaseException as e:\n"
    "    dizer(e)\n";

static bool rodar_gerador() {
  PyObject *principal = PyImport_AddModule("__main__"), *nomes = principal ? PyModule_GetDict(principal) : NULL;
  PyObject *r = nomes ? PyRun_String(RODAR, Py_file_input, nomes, nomes) : NULL;
  if (!r) {  // nem o try acima rodou
    PyObject *erro = PyErr_GetRaisedException(), *texto = erro ? PyObject_Str(erro) : NULL;
    const char *t = texto ? PyUnicode_AsUTF8(texto) : NULL;
    registrar(std::string("Python: ") + (erro ? Py_TYPE(erro)->tp_name : "?") + ": " + (t ? t : "?"));
    Py_XDECREF(texto);
    Py_XDECREF(erro);
    return false;
  }
  Py_DECREF(r);
  return PyDict_GetItemString(nomes, "ok") == Py_True;
}

static bool gerar() {
  static bool ja = false;
  if (ja) return false;
  ja = true;
  PyImport_AppendInittab("tela", criar_tela);
  PyPreConfig antes;  // textos sempre em UTF-8, como no PC
  PyPreConfig_InitIsolatedConfig(&antes);
  antes.utf8_mode = 1;
  Py_PreInitialize(&antes);
  PyConfig c;
  PyConfig_InitIsolatedConfig(&c);
  c.use_hash_seed = 1;  // o Switch nao tem de onde o Python tirar numeros aleatorios ao ligar
  c.hash_seed = 0;
  c.write_bytecode = 0;
  c.site_import = 0;
  c.parse_argv = 0;
  c.module_search_paths_set = 1;
  PyConfig_SetBytesString(&c, &c.home, DADOS);
  PyWideStringList_Append(&c.module_search_paths, L"" DADOS "/lib");
  char *argv[] = {(char *)DADOS "/gerar.py", (char *)DADOS "/kit", (char *)SAIDA, (char *)s_iso.c_str()};
  PyConfig_SetBytesArgv(&c, 4, argv);
  PyStatus st = Py_InitializeFromConfig(&c);
  PyConfig_Clear(&c);
  if (PyStatus_Exception(st)) {
    registrar(std::string("Python não iniciou: ") + (st.err_msg ? st.err_msg : "?"));
    return false;
  }
  bool ok = rodar_gerador();
  Py_FinalizeEx();
  return ok;
}

// opcoes do compilador: mudar qualquer uma refaz todas as pecas
static const char *OPCOES[] = {
    "-triple", "aarch64-none-elf", "-target-cpu", "cortex-a57", "-target-feature", "+neon", "-emit-obj", "-O2",
    "-mrelocation-model", "pic", "-pic-level", "2", "-pic-is-pie", "-ftls-model=local-exec", "-ffunction-sections",
    "-fdata-sections", "-relaxed-aliasing", "-fwrapv", "-ffp-contract=off", "-w", "-std=gnu11",
    "-DIW_GSREF", "-DIW_SP_RAW", "-DIW_NO_PC_DEBUG", "-DIW_THOR", "-D__SWITCH__", "-DNDEBUG",
    "-fno-temp-file",  // o Switch nao renomeia arquivo aberto
    "-nostdsysteminc", "-nobuiltininc", "-isystem", DADOS "/inc/clang", "-isystem", DADOS "/inc/c",
    "-I", DADOS "/inc/kit", "-I", DADOS "/inc/kit/gsref"};
static std::string s_base;  // marca das opcoes e dos cabecalhos

static void somar(Sha256Context &h, const std::string &p) {
  static Mutex um;  // um buffer so para as tres tarefas
  static char buf[1 << 16];
  mutexLock(&um);
  if (FILE *f = fopen(p.c_str(), "rb")) {
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) sha256ContextUpdate(&h, buf, n);
    fclose(f);
  }
  mutexUnlock(&um);
}

static std::string fechar(Sha256Context &h) {
  unsigned char b[32];
  char hex[65];
  sha256ContextGetHash(&h, b);
  for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", b[i]);
  return hex;
}

static std::string marcar(const std::string &base, const std::string &fonte) {
  Sha256Context h;
  sha256ContextCreate(&h);
  sha256ContextUpdate(&h, base.data(), base.size());
  somar(h, fonte);
  return fechar(h);
}

static void listar(const std::string &p, std::vector<std::string> &saida) {
  DIR *d = opendir(p.c_str());
  if (!d) { saida.push_back(p); return; }
  while (dirent *e = readdir(d))
    if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) listar(p + "/" + e->d_name, saida);
  closedir(d);
}

static std::string marca_base() {
  Sha256Context h;
  sha256ContextCreate(&h);
  std::string o = "clang 20.1.8";
  for (const char *s : OPCOES) o += std::string(" ") + s;
  for (const std::string &s : s_wraps) o += " " + s;
  sha256ContextUpdate(&h, o.data(), o.size());
  std::vector<std::string> arqs;
  listar(DADOS "/inc", arqs);
  if (DIR *d = opendir(FONTES)) {
    while (dirent *e = readdir(d)) {
      size_t n = strlen(e->d_name);
      if (n > 2 && !strcmp(e->d_name + n - 2, ".h")) arqs.push_back(std::string(FONTES "/") + e->d_name);
    }
    closedir(d);
  }
  std::sort(arqs.begin(), arqs.end());
  for (const std::string &a : arqs) {
    sha256ContextUpdate(&h, a.c_str(), a.size() + 1);
    somar(h, a);
  }
  return fechar(h);
}

static void apagar(const std::string &p) {
  if (DIR *d = opendir(p.c_str())) {
    std::vector<std::string> itens;
    while (dirent *e = readdir(d))
      if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) itens.push_back(p + "/" + e->d_name);
    closedir(d);
    for (const std::string &i : itens) apagar(i);
    rmdir(p.c_str());
  } else {
    remove(p.c_str());
  }
}

static std::string ler_marca(const char *p) {
  char t[80] = "";
  if (FILE *f = fopen(p, "r")) { if (!fgets(t, sizeof t, f)) t[0] = 0; fclose(f); }
  return t;
}

static void compilar_um(void *qual) {
  int nucleo = (int)(intptr_t)qual;
  for (;;) {
    int i = s_proximo++;
    if (i >= (int)s_fontes.size() || s_erros) return;
    std::string fonte = std::string(FONTES "/") + s_fontes[i];
    std::string obj = std::string(OBJ "/") + s_fontes[i] + ".o", tmp = obj + ".tmp";
    mutexLock(&s_trava);
    s_nucleo[nucleo] = s_fontes[i];
    s_atual = "Compilando " + s_fontes[i];
    mutexUnlock(&s_trava);
    u64 comeco = armGetSystemTick();
    // a peca so serve se o .c, os cabecalhos e as opcoes forem os mesmos de quando foi feita
    std::string marca = marcar(s_base, fonte), arq_marca = obj + ".marca";
    bool feito_antes = existe(obj) && ler_marca(arq_marca.c_str()) == marca;
    if (!feito_antes) {  // continua de onde parou
      remove(arq_marca.c_str());
      remove(obj.c_str());  // o Switch nao renomeia por cima
      std::vector<const char *> a(OPCOES, OPCOES + sizeof OPCOES / sizeof *OPCOES);
      for (const char *s : {"-I", FONTES, "-o", tmp.c_str(), "-x", "c", fonte.c_str()}) a.push_back(s);
      for (const std::string &d : s_wraps) a.insert(a.begin() + 2, d.c_str());  // depois do "-triple <alvo>"
      std::string erros;
      if (!nxcc_compilar(a, erros)) {
        s_erros++;
        falhar(s_fontes[i] + ": " + erros.substr(0, 600));
        return;
      }
      if (rename(tmp.c_str(), obj.c_str())) {
        s_erros++;
        falhar("Nao consegui gravar " + s_fontes[i] + ".o no cartao.");
        return;
      }
      if (FILE *f = fopen(arq_marca.c_str(), "w")) { fputs(marca.c_str(), f); fclose(f); }
    }
    s_feitos++;
    registrar(s_fontes[i] + (feito_antes ? " já estava compilado" :
              " compilado em " + std::to_string(armTicksToNs(armGetSystemTick() - comeco) / 1000000000) + " s  (núcleo " +
              std::to_string(nucleo + 1) + ")"));
    mutexLock(&s_trava);
    s_nucleo[nucleo].clear();
    mutexUnlock(&s_trava);
  }
}

// o gerador lista em wrapped.txt as funcoes que o motor do port substitui
static bool ler_wraps() {
  s_wraps.clear();
  FILE *f = fopen(FONTES "/wrapped.txt", "r");
  if (!f) return false;
  static char linha[8192];
  if (fgets(linha, sizeof linha, f))
    for (char *n = strtok(linha, ";\r\n"); n; n = strtok(NULL, ";\r\n"))
      s_wraps.push_back(std::string("-D__wrap_F_") + n + "=F_" + n);
  fclose(f);
  return !s_wraps.empty();
}

static bool juntar() {
  std::vector<std::string> objs;
  for (const std::string &f : s_fontes) objs.push_back(std::string(OBJ "/") + f + ".o");
  if (DIR *d = opendir(DADOS "/lib2/fixo")) {
    while (dirent *e = readdir(d))
      if (e->d_name[0] != 46) objs.push_back(std::string(DADOS "/lib2/fixo/") + e->d_name);
    closedir(d);
  }
  const std::string elf = RAIZ "/jogo.elf", novo = JOGO ".novo", velho = JOGO ".anterior";
  std::vector<std::string> args = args_ligar(DADOS "/lib2", objs, elf);
  std::vector<const char *> a;
  for (const std::string &s : args) a.push_back(s.c_str());
  std::string erro;
  registrar("Ligando " + std::to_string(objs.size()) + " peças num programa só...");
  dizer("Ligando as peças do jogo");
  if (!nxcc_ligar(a, erro)) { falhar("Nao consegui juntar o jogo: " + erro.substr(0, 600)); return false; }
  // o programa ligado nao pode ser lido nem apagado enquanto alguem o mantiver aberto
  for (int fd = 0; fd < 64; fd++) {
    struct stat st;
    if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 1024 * 1024) {
      registrar("Fechando arquivo que ficou aberto (" + std::to_string(fd) + ", " + std::to_string(st.st_size) + " bytes)");
      close(fd);
    }
  }
  s_feitos = 1;
  mkdir(PASTA_JOGO, 0777);
  registrar("Gravando o jogo no cartão...");
  dizer("Gravando o jogo no cartão");
  bool ok = fazer_nro(elf, DADOS "/lib2/game.nacp", DADOS "/lib2/icone.jpg", novo, erro);
  remove(elf.c_str());
  if (!ok) { falhar(erro); return false; }
  // o jogo anterior so sai do lugar com o novo ja gravado inteiro
  if (existe(JOGO)) {
    remove(velho.c_str());
    if (rename(JOGO, velho.c_str())) { falhar("Nao consegui guardar o jogo anterior."); return false; }
  }
  if (rename(novo.c_str(), JOGO)) {
    rename(velho.c_str(), JOGO);
    falhar("Nao consegui gravar o jogo.");
    return false;
  }
  registrar("Jogo gravado em " JOGO);
  if (FILE *f = fopen(FEITO, "w")) { fputs(ler_marca("romfs:/versao.txt").c_str(), f); fclose(f); }
  // o jogo procura o disco nessa pasta
  if (!existe(DISCO) && rename(s_iso.c_str(), DISCO) == 0) s_iso = DISCO;
  return true;
}

static void trabalhar(void *) {
  remove(RAIZ "/processo.log");
  etapa(PREPARANDO, 0);
  // copia de novo sempre que o DBLauncher traz arquivos diferentes dos que estao no cartao
  std::string nova = ler_marca("romfs:/versao.txt");
  if (nova.empty() || nova != ler_marca(DADOS "/versao.txt")) {
    // sobra de outra versao (peca fixa ou cabecalho) entraria no jogo; as pecas em obj/ tem marca propria
    apagar(DADOS);
    s_total = contar("romfs:/dados");
    registrar("Copiando " + std::to_string(s_total.load()) + " arquivos para o cartão...");
    if (!copiar("romfs:/dados", DADOS) || !copiar("romfs:/versao.txt", DADOS "/versao.txt"))
      return falhar("Nao consegui copiar os arquivos para o cartao.");
  } else {
    registrar("Os arquivos no cartão já são os desta versão.");
  }
  mkdir(SAIDA, 0777);
  mkdir(OBJ, 0777);
  etapa(GERANDO, 4);
  registrar("Lendo o disco: " + s_iso);
  apagar(FONTES);  // um arquivo de uma versao anterior seria compilado junto
  if (!gerar()) return falhar("A geracao do codigo falhou. Veja gerador.log. Feche e abra o DBLauncher para tentar de novo.");
  s_fontes.clear();
  if (DIR *d = opendir(FONTES)) {
    while (dirent *e = readdir(d)) {
      size_t n = strlen(e->d_name);
      if (n > 2 && !strcmp(e->d_name + n - 2, ".c")) s_fontes.push_back(e->d_name);
    }
    closedir(d);
  }
  if (s_fontes.empty()) return falhar("Nenhum codigo foi gerado.");
  auto tamanho = [](const std::string &f) { struct stat st; return stat((FONTES "/" + f).c_str(), &st) ? 0 : (long)st.st_size; };
  std::vector<std::pair<long, std::string>> ordem;
  for (const std::string &f : s_fontes) ordem.push_back({-tamanho(f), f});
  std::sort(ordem.begin(), ordem.end());
  for (size_t i = 0; i < ordem.size(); i++) s_fontes[i] = ordem[i].second;
  s_proximo = 0;
  s_erros = 0;
  if (!ler_wraps()) return falhar("Falta a lista de funcoes do codigo gerado.");
  etapa(COMPILANDO, (int)s_fontes.size());
  registrar("Compilando " + std::to_string(s_fontes.size()) + " arquivos do código...");
  s_base = marca_base();
  nxcc_iniciar();
  Thread t[3];
  int criadas = 0;
  for (int n = 0; n < 3; n++)
    if (R_SUCCEEDED(threadCreate(&t[criadas], compilar_um, (void *)(intptr_t)n, NULL, 8 << 20, 0x2C, n))) threadStart(&t[criadas++]);
  if (!criadas) return falhar("Nao consegui criar as tarefas de compilacao.");
  for (int n = 0; n < criadas; n++) { threadWaitForExit(&t[n]); threadClose(&t[n]); }
  if (s_passo != COMPILANDO) return;
  etapa(JUNTANDO, 2);
  if (juntar()) s_passo = PRONTO;
}

// ---------------------------------------------------------------- tela (o desenho esta em ui.cpp)
static std::string achar_iso() {
  if (existe(DISCO)) return DISCO;
  for (const char *p : {RAIZ, PASTA_JOGO, "/switch", "/roms", ""}) {
    DIR *d = opendir(*p ? p : "/");
    if (!d) continue;
    std::string achou;
    while (dirent *e = readdir(d)) {
      size_t n = strlen(e->d_name);
      if (n > 4 && !strcasecmp(e->d_name + n - 4, ".iso")) { achou = std::string(p) + "/" + e->d_name; break; }
    }
    closedir(d);
    if (!achou.empty()) return achou;
  }
  return "";
}

// ---------------------------------------------------------------- atualizacao do proprio DBLauncher
static std::atomic<int> s_upd{UPD_NADA}, s_pct{0};
static std::atomic<bool> s_parar{false};
static Novidade s_nova;  // escrita antes de s_upd passar a UPD_HA
static std::string s_eu, s_upd_erro;

static void ver_versao(void *) {
  if (rede_ver(s_nova, s_parar)) s_upd = UPD_HA;
}

static void baixar_versao(void *) {
  std::string erro;
  if (rede_baixar(s_nova, s_eu + ".novo", s_pct, s_parar, erro)) { s_upd = UPD_TROCAR; return; }
  mutexLock(&s_trava);
  s_upd_erro = erro;
  mutexUnlock(&s_trava);
  s_upd = UPD_HA;
}

// com o romfs fechado o arquivo do DBLauncher fica livre; se algo falhar, o antigo volta
static bool trocar_nro() {
  std::string velho = s_eu + ".anterior", novo = s_eu + ".novo";
  remove(velho.c_str());
  if (rename(s_eu.c_str(), velho.c_str())) return false;
  if (rename(novo.c_str(), s_eu.c_str())) { rename(velho.c_str(), s_eu.c_str()); return false; }
  return true;
}

static bool dentro(const Area &a, int x, int y) { return x >= a.x && x < a.x + a.w && y >= a.y && y < a.y + a.h; }

int main(int argc, char **argv) {
  romfsInit();
  mkdir(RAIZ, 0777);
  remove(RAIZ "/erros.log");
  freopen(RAIZ "/python.log", "w", stdout);
  // arquivo separado: o Switch nao abre o mesmo duas vezes, e a falha deixava a posicao 2 livre
  freopen(RAIZ "/stderr.log", "w", stderr);
  static unsigned char fonte[300000];
  static uint32_t pixels[1280 * 720];
  if (FILE *f = fopen("romfs:/font.bin", "rb")) { fread(fonte, 1, sizeof fonte, f); fclose(f); }
  ui_fonte(fonte);
  SDL_Init(SDL_INIT_VIDEO);
  SDL_Window *w = SDL_CreateWindow("DBLauncher", 0, 0, 1280, 720, 0);
  SDL_Renderer *r = SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  SDL_Texture *quadro = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, 1280, 720);

  AppletType tipo = appletGetAppletType();
  Estado e;
  e.modo_jogo = tipo == AppletType_Application || tipo == AppletType_SystemApplication;
  s_iso = achar_iso();
  e.jogo = existe(JOGO);
  e.antigo = e.jogo && ler_marca(FEITO) != ler_marca("romfs:/versao.txt");
  padConfigureInput(1, HidNpadStyleSet_NpadStandard);
  PadState pad;
  padInitializeDefault(&pad);
  hidInitializeTouchScreen();
  // so atualiza quem sabe de que arquivo foi aberto e pode reabrir
  s_eu = argc > 0 && argv[0] ? argv[0] : "";
  Thread ver, baixa;
  bool vendo = false, baixando = false;
  if (s_eu.size() > 4 && !strcasecmp(s_eu.c_str() + s_eu.size() - 4, ".nro") && envHasNextLoad() &&
      R_SUCCEEDED(threadCreate(&ver, ver_versao, NULL, NULL, 1 << 20, 0x2C, -2))) { threadStart(&ver); vendo = true; }
  int upd_antes = UPD_NADA, pct_antes = 0;
  Thread trab;
  bool rodando = false, tocava = false, mudou = true;
  u64 inicio = 0, fim = 0, desenhado = 0;

  while (appletMainLoop()) {
    padUpdate(&pad);
    u64 apertou = padGetButtonsDown(&pad);
    HidTouchScreenState toque = {0};
    hidGetTouchScreenStates(&toque, 1);
    bool toca = toque.count > 0;
    int tx = -1, ty = -1;
    if (toca && !tocava) { tx = toque.touches[0].x; ty = toque.touches[0].y; }
    tocava = toca;
    int passo = s_passo;
    bool ocupado = passo >= PREPARANDO && passo <= JUNTANDO;
    int upd = s_upd;
    if (upd != upd_antes || s_pct != pct_antes) { upd_antes = upd; pct_antes = s_pct; mudou = true; }
    if (upd == UPD_BAIXANDO) ocupado = true;
    if ((apertou & HidNpadButton_Plus) && !ocupado) break;
    if (upd == UPD_TROCAR) {
      if (baixando) { threadWaitForExit(&baixa); threadClose(&baixa); baixando = false; }
      romfsExit();
      if (trocar_nro()) { envSetNextLoad(s_eu.c_str(), ("\"" + s_eu + "\"").c_str()); break; }
      romfsInit();
      mutexLock(&s_trava);
      s_upd_erro = "Não consegui trocar o arquivo do DBLauncher.";
      mutexUnlock(&s_trava);
      s_upd = upd = UPD_HA;
    }
    bool y = (apertou & HidNpadButton_Y) || dentro(BOTAO_Y, tx, ty);
    if (y && upd == UPD_HA && !ocupado) {
      if (baixando) { threadWaitForExit(&baixa); threadClose(&baixa); baixando = false; }
      mutexLock(&s_trava);
      s_upd_erro.clear();
      mutexUnlock(&s_trava);
      s_pct = 0;
      s_upd = UPD_BAIXANDO;
      appletSetMediaPlaybackState(true);
      if (R_SUCCEEDED(threadCreate(&baixa, baixar_versao, NULL, NULL, 1 << 20, 0x2C, -2))) { threadStart(&baixa); baixando = true; }
      else s_upd = UPD_HA;
      upd = s_upd;
      ocupado = upd == UPD_BAIXANDO;
      mudou = true;
    }
    if (apertou || tx >= 0) mudou = true;
    if ((apertou & (HidNpadButton_L | HidNpadButton_ZL)) || dentro(ABA_1, tx, ty)) e.aba = ABA_JOGO;
    if ((apertou & (HidNpadButton_R | HidNpadButton_ZR)) || dentro(ABA_2, tx, ty)) e.aba = ABA_PROCESSO;

    bool a = (apertou & HidNpadButton_A) || dentro(BOTAO_A, tx, ty);
    bool x = (apertou & HidNpadButton_X) || dentro(BOTAO_X, tx, ty);
    // jogo de um motor anterior: A atualiza e X joga o que ja esta
    bool velho = passo == PARADO && e.antigo && e.modo_jogo && !s_iso.empty();
    bool jogar = velho ? x : a;
    bool instalado = passo == PRONTO || (passo == PARADO && e.jogo);
    if (jogar && instalado && envHasNextLoad()) {
      envSetNextLoad("sdmc:" JOGO, "sdmc:" JOGO);
      break;
    }
    bool montar = passo == PARADO && (e.jogo && !velho ? x : a);
    if (montar && upd != UPD_BAIXANDO && e.modo_jogo && !s_iso.empty()) {
      appletSetMediaPlaybackState(true);
      appletSetCpuBoostMode(ApmCpuBoostMode_FastLoad);
      appletBeginBlockingHomeButton(0);
      inicio = armGetSystemTick();
      etapa(PREPARANDO, 0);
      e.aba = ABA_PROCESSO;
      if (R_SUCCEEDED(threadCreate(&trab, trabalhar, NULL, NULL, 8 << 20, 0x2C, -2))) { threadStart(&trab); rodando = true; }
      else falhar("Nao consegui comecar.");
      passo = s_passo;
      ocupado = true;
      mudou = true;
    }
    if (rodando && !ocupado && !fim) {
      fim = armGetSystemTick();
      appletEndBlockingHomeButton();
      appletSetCpuBoostMode(ApmCpuBoostMode_Normal);
      FILE *f = fopen(RAIZ "/resultado.log", "w");
      if (f) { fprintf(f, "%s %lu s\n", passo == PRONTO ? "PRONTO" : "FALHOU", armTicksToNs(fim - inicio) / 1000000000); fclose(f); }
      mudou = true;
    }

    // so redesenha quando algo muda (ou 4 vezes por segundo): o processador e da compilacao
    u64 agora = armGetSystemTick();
    if (mudou || (ocupado && agora - desenhado > armGetSystemTickFreq() / 4)) {
      mudou = false;
      desenhado = agora;
      e.passo = passo;
      e.parou = s_parou_em;
      e.feitos = s_feitos;
      e.total = s_total;
      e.seg = inicio ? armTicksToNs((fim ? fim : agora) - inicio) / 1000000000 : 0;
      e.seg_etapa = armTicksToNs(agora - s_inicio_etapa) / 1000000000;
      e.tem_disco = !s_iso.empty();
      mutexLock(&s_trava);
      e.disco = s_iso;
      e.atual = s_atual;
      e.erro = s_erro.substr(0, 160);
      e.log = s_log;
      e.nucleos = {s_nucleo[0], s_nucleo[1], s_nucleo[2]};
      e.upd_erro = s_upd_erro;
      mutexUnlock(&s_trava);
      e.upd = upd;
      e.upd_pct = s_pct;
      e.nova = upd == UPD_NADA ? "" : s_nova.versao;
      ui_desenhar(pixels, e);
      SDL_UpdateTexture(quadro, NULL, pixels, 1280 * 4);
    }
    SDL_RenderCopy(r, quadro, NULL, NULL);
    SDL_RenderPresent(r);
  }

  s_parar = true;
  if (vendo) { threadWaitForExit(&ver); threadClose(&ver); }
  if (baixando) { threadWaitForExit(&baixa); threadClose(&baixa); }
  if (rodando) { threadWaitForExit(&trab); threadClose(&trab); }
  SDL_DestroyTexture(quadro);
  SDL_DestroyRenderer(r);
  SDL_DestroyWindow(w);
  SDL_Quit();
  romfsExit();
  return 0;
}
