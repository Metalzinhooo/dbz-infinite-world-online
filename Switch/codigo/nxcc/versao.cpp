#include "versao.h"
#include <cstdlib>
#include <vector>

namespace {
// leitor de JSON so com o necessario: texto e numero ficam em `t`, listas e objetos em `itens`
struct Valor {
  char tipo = 0;
  std::string t;
  std::vector<std::string> chaves;
  std::vector<Valor> itens;
  const Valor *achar(const char *k) const {
    for (size_t i = 0; i < chaves.size(); i++)
      if (chaves[i] == k) return &itens[i];
    return nullptr;
  }
  std::string texto(const char *k) const {
    const Valor *v = achar(k);
    return v ? v->t : "";
  }
};

struct Leitor {
  const char *p, *fim;
  bool ok = true;
  void pular() { while (p < fim && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t' || *p == ',' || *p == ':')) p++; }
  std::string cadeia() {
    std::string s;
    for (p++; p < fim && *p != '"'; p++) {
      if (*p != '\\') { s += *p; continue; }
      if (++p >= fim) break;
      if (*p == 'u') { s += '?'; p += 4; }  // acentos nao interessam aqui
      else s += *p == 'n' ? '\n' : *p == 't' ? '\t' : *p == 'r' ? '\r' : *p;
    }
    if (p < fim) p++;
    else ok = false;
    return s;
  }
  Valor valor(int fundo) {
    Valor v;
    pular();
    if (p >= fim || fundo > 16) { ok = false; return v; }
    if (*p == '"') { v.tipo = 's'; v.t = cadeia(); return v; }
    if (*p == '{' || *p == '[') {
      v.tipo = *p++;
      char fecha = v.tipo == '{' ? '}' : ']';
      for (pular(); ok && p < fim && *p != fecha; pular()) {
        if (v.tipo == '{') {
          if (*p != '"') { ok = false; break; }
          v.chaves.push_back(cadeia());
        }
        v.itens.push_back(valor(fundo + 1));
      }
      if (p < fim) p++;
      else ok = false;
      return v;
    }
    v.tipo = 'n';
    while (p < fim && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\n') v.t += *p++;
    if (v.t.empty()) ok = false;
    return v;
  }
};

std::vector<long> partes(const std::string &v) {
  std::vector<long> r;
  for (size_t i = 0; i < v.size();) {
    r.push_back(atol(v.c_str() + i));
    i = v.find('.', i);
    if (i == std::string::npos) break;
    i++;
  }
  while (!r.empty() && r.back() == 0) r.pop_back();
  return r;
}
}

bool ler_novidade(const std::string &json, const std::string &atual, Novidade &n) {
  Leitor l{json.data(), json.data() + json.size()};
  Valor d = l.valor(0);
  if (!l.ok) return false;
  std::string tag = d.texto("tag_name");
  if (!tag.empty() && tag[0] == 'v') tag.erase(0, 1);
  if (tag.empty() || tag.size() > 15 || tag.find_first_not_of("0123456789.") != std::string::npos || partes(tag) <= partes(atual))
    return false;
  const Valor *a = d.achar("assets");
  if (!a) return false;
  const std::string comeco = "https://github.com/" REPO "/releases/download/", fim = "-switch.nro";
  for (const Valor &x : a->itens) {
    std::string url = x.texto("browser_download_url"), sha = x.texto("digest");
    long long tam = atoll(x.texto("size").c_str());
    if (url.rfind(comeco, 0) || url.size() < fim.size() || url.compare(url.size() - fim.size(), fim.size(), fim)) continue;
    if (sha.rfind("sha256:", 0) || sha.size() != 71 || sha.find_first_not_of("0123456789abcdef", 7) != std::string::npos) continue;
    if (tam < (1 << 20) || tam > (1LL << 30)) continue;
    n = {tag, url, sha.substr(7), tam};
    return true;
  }
  return false;
}
