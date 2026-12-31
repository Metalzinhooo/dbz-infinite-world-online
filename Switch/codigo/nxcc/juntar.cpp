#include "juntar.h"
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>

std::vector<std::string> args_ligar(const std::string &lib, const std::vector<std::string> &objetos, const std::string &elf) {
  // as mesmas opcoes do switch.specs do libnx, na forma que o lld entende
  std::vector<std::string> a = {
      "-m", "aarch64elf", "-T", lib + "/switch.ld", "-pie", "--no-dynamic-linker", "--gc-sections",
      "-z", "text", "-z", "now", "-z", "nodynamic-undefined-weak", "-z", "max-page-size=4096",
      "--pack-dyn-relocs=relr", "--build-id=sha1", "-u", "main", "--threads=1", "--no-mmap-output-file", "-o", elf,
      lib + "/crti.o", lib + "/crtbegin.o"};
  a.insert(a.end(), objetos.begin(), objetos.end());
  a.push_back("--start-group");
  for (const char *n : {"GLESv2", "EGL", "glapi", "drm_nouveau", "nx", "stdc++", "m", "gcc", "c", "sysbase"})
    a.push_back(lib + "/lib" + n + ".a");
  a.push_back("--end-group");
  a.push_back(lib + "/crtend.o");
  a.push_back(lib + "/crtn.o");
  return a;
}

static bool ler(const std::string &p, std::vector<uint8_t> &d) {
  FILE *f = fopen(p.c_str(), "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  d.resize(n > 0 ? n : 0);
  bool ok = n > 0 && fread(d.data(), 1, n, f) == (size_t)n;
  fclose(f);
  return ok;
}

static uint64_t le(const std::vector<uint8_t> &d, size_t o, int n) {
  uint64_t v = 0;
  if (o + n <= d.size())
    for (int i = n - 1; i >= 0; i--) v = v << 8 | d[o + i];
  return v;
}

static void por(std::vector<uint8_t> &d, size_t o, uint64_t v, int n) {
  for (int i = 0; i < n; i++) d[o + i] = v >> (8 * i);
}

static uint64_t pagina(uint64_t v) { return (v + 0xFFF) & ~(uint64_t)0xFFF; }

bool fazer_nro(const std::string &elf, const std::string &nacp, const std::string &icone, const std::string &nro, std::string &erro) {
  std::vector<uint8_t> e, n, ic;
  if (!ler(elf, e)) {
    erro = std::string("nao consegui ler o programa ligado: ") + strerror(errno);
    return false;
  }
  if (e.size() < 64 || memcmp(e.data(), "\x7f" "ELF", 4) || e[4] != 2 || le(e, 18, 2) != 183) {
    erro = "o programa ligado nao e um ELF aarch64";
    return false;
  }
  if (!ler(nacp, n) || !ler(icone, ic)) { erro = "faltam o nome ou o icone do jogo"; return false; }

  uint64_t ph = le(e, 32, 8), tam = le(e, 54, 2), qtos = le(e, 56, 2);
  std::vector<uint8_t> o;
  uint32_t off[3], sz[3];
  uint64_t bss = 0, visto = 0;
  int s = 0;
  for (uint64_t i = 0; i < qtos; i++) {
    size_t p = ph + i * tam;
    if (le(e, p, 4) != 1) continue;  // PT_LOAD
    if (s == 3) { erro = "segmentos demais"; return false; }
    uint64_t de = le(e, p + 8, 8), fs = le(e, p + 32, 8), ms = le(e, p + 40, 8), va = le(e, p + 16, 8);
    if (de + fs > e.size() || va < visto || va & 0xFFF) { erro = "segmento invalido"; return false; }
    off[s] = va;
    sz[s] = pagina(fs);
    o.resize(va + sz[s], 0);
    if (fs) memcpy(o.data() + va, e.data() + de, fs);
    visto = va + sz[s];
    if (s == 2) bss = ms > sz[s] ? pagina(ms - sz[s]) : 0;
    s++;
  }
  if (s != 3 || o.size() < 0x80) { erro = "faltam segmentos"; return false; }

  memcpy(o.data() + 0x10, "NRO0", 4);
  por(o, 0x14, 0, 4);
  por(o, 0x18, o.size(), 4);
  por(o, 0x1C, 0, 4);
  for (int i = 0; i < 3; i++) { por(o, 0x20 + i * 8, off[i], 4); por(o, 0x24 + i * 8, sz[i], 4); }
  por(o, 0x38, bss, 4);
  por(o, 0x3C, 0, 4);

  uint64_t sh = le(e, 40, 8), shtam = le(e, 58, 2), shq = le(e, 60, 2);  // o build-id vem da secao de nota
  for (uint64_t i = 0; i < shq; i++) {
    size_t p = sh + i * shtam;
    if (le(e, p + 4, 4) != 7) continue;  // SHT_NOTE
    uint64_t de = le(e, p + 24, 8), len = le(e, p + 32, 8);
    if (len < 16 || de + len > e.size() || le(e, de + 8, 4) != 3 || memcmp(e.data() + de + 12, "GNU", 4)) continue;
    uint64_t id = le(e, de + 4, 4);
    if (id > 0x20) id = 0x20;
    if (16 + id <= len) memcpy(o.data() + 0x40, e.data() + de + 16, id);
  }

  size_t a = o.size();
  o.resize(a + 0x38, 0);
  memcpy(o.data() + a, "ASET", 4);
  por(o, a + 8, 0x38, 8);
  por(o, a + 16, ic.size(), 8);
  por(o, a + 24, 0x38 + ic.size(), 8);
  por(o, a + 32, n.size(), 8);
  o.insert(o.end(), ic.begin(), ic.end());
  o.insert(o.end(), n.begin(), n.end());

  FILE *f = fopen(nro.c_str(), "wb");
  bool ok = f && fwrite(o.data(), 1, o.size(), f) == o.size();
  if (f) ok = fclose(f) == 0 && ok;
  if (!ok) { erro = "nao consegui gravar o jogo (cartao cheio?)"; remove(nro.c_str()); }
  return ok;
}
