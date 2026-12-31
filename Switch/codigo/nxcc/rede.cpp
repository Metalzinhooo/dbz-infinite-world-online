#include "rede.h"
#include <switch.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <strings.h>

namespace {
struct Ligacao {
  int sock = -1, dup = -1;
  SslContext ctx;
  SslConnection con;
  bool tem_ctx = false, tem_con = false;
  ~Ligacao() {
    if (dup >= 0) close(dup);
    if (tem_con) sslConnectionClose(&con);
    if (tem_ctx) sslContextClose(&ctx);
    if (sock >= 0) close(sock);
  }
  bool abrir(const std::string &host) {
    addrinfo dica = {}, *r = nullptr;
    dica.ai_family = AF_INET;
    dica.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), "443", &dica, &r) || !r) return false;
    sock = socket(r->ai_family, r->ai_socktype, r->ai_protocol);
    timeval espera = {10, 0};
    if (sock >= 0) {
      setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &espera, sizeof espera);
      setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &espera, sizeof espera);
    }
    bool ok = sock >= 0 && connect(sock, r->ai_addr, r->ai_addrlen) == 0;
    freeaddrinfo(r);
    if (!ok) return false;
    if (!(tem_ctx = R_SUCCEEDED(sslCreateContext(&ctx, SslVersion_Auto)))) return false;
    if (!(tem_con = R_SUCCEEDED(sslContextCreateConnection(&ctx, &con)))) return false;
    dup = socketSslConnectionSetSocketDescriptor(&con, sock);
    if (dup < 0 && errno != ENOENT) return false;
    return R_SUCCEEDED(sslConnectionSetHostName(&con, host.c_str(), host.size())) &&
           R_SUCCEEDED(sslConnectionSetVerifyOption(&con, SslVerifyOption_PeerCa | SslVerifyOption_HostName |
                                                              SslVerifyOption_DateCheck)) &&
           R_SUCCEEDED(sslConnectionDoHandshake(&con, NULL, NULL, NULL, 0));
  }
  bool mandar(const std::string &t) {
    u32 feito = 0, n = 0;
    for (; feito < t.size(); feito += n)
      if (R_FAILED(sslConnectionWrite(&con, t.data() + feito, t.size() - feito, &n)) || !n) return false;
    return true;
  }
  int ler(void *p, u32 n) {  // 0 = fim, -1 = erro ou 20 s sem nada
    u32 veio = 0, evento = 0;
    s32 pendente = 0;
    if (R_FAILED(sslConnectionPending(&con, &pendente))) pendente = 0;
    if (!pendente && (R_FAILED(sslConnectionPoll(&con, SslPollEvent_Read, &evento, 20000)) || !evento)) return -1;
    if (R_FAILED(sslConnectionRead(&con, p, n, &veio))) return -1;
    return veio;
  }
};

// GET seguindo redirecionamentos; `receber` leva o corpo aos pedacos. HTTP/1.0: o servidor nao fatia a resposta.
bool pegar(std::string url, const std::atomic<bool> &parar, long long limite,
           const std::function<bool(const char *, size_t)> &receber) {
  for (int salto = 0; salto < 5 && !parar; salto++) {
    if (url.rfind("https://", 0)) return false;
    size_t barra = url.find('/', 8);
    if (barra == std::string::npos) return false;
    std::string host = url.substr(8, barra - 8), caminho = url.substr(barra);
    // so o GitHub e os servidores de arquivo dele
    const std::string cdn = ".githubusercontent.com";
    if (host != "api.github.com" && host != "github.com" &&
        !(host.size() > cdn.size() && !host.compare(host.size() - cdn.size(), cdn.size(), cdn)))
      return false;
    Ligacao l;
    if (!l.abrir(host) || !l.mandar("GET " + caminho + " HTTP/1.0\r\nHost: " + host +
                                    "\r\nUser-Agent: DBLauncher\r\nAccept: */*\r\nConnection: close\r\n\r\n"))
      return false;
    static char buf[1 << 16];
    std::string cabeca;
    size_t corte;
    while ((corte = cabeca.find("\r\n\r\n")) == std::string::npos) {
      int n = l.ler(buf, sizeof buf);
      if (n <= 0 || cabeca.size() > (1 << 16)) return false;
      cabeca.append(buf, n);
    }
    std::string corpo = cabeca.substr(corte + 4);
    cabeca.resize(corte + 2);
    int status = cabeca.size() > 12 ? atoi(cabeca.c_str() + 9) : 0;
    long long total = -1;
    std::string destino;
    for (size_t i = cabeca.find("\r\n"); i != std::string::npos && i + 2 < cabeca.size(); i = cabeca.find("\r\n", i + 2)) {
      const char *c = cabeca.c_str() + i + 2;
      if (!strncasecmp(c, "content-length:", 15)) total = atoll(c + 15);
      if (!strncasecmp(c, "location:", 9)) {
        size_t de = cabeca.find_first_not_of(' ', i + 11), ate = cabeca.find("\r\n", i + 2);
        destino = cabeca.substr(de, ate - de);
      }
    }
    if (status >= 301 && status <= 308 && !destino.empty()) { url = destino; continue; }
    if (status != 200) return false;
    long long veio = corpo.size();
    if (veio && !receber(corpo.data(), corpo.size())) return false;
    while ((total < 0 || veio < total) && !parar) {
      int n = l.ler(buf, sizeof buf);
      if (n < 0) return false;
      if (!n) break;
      veio += n;
      if (veio > limite || !receber(buf, n)) return false;
    }
    return !parar && (total < 0 || veio == total);
  }
  return false;
}

struct Rede {
  bool sock, ssl;
  Rede() {
    sock = R_SUCCEEDED(socketInitializeDefault());
    ssl = sock && R_SUCCEEDED(sslInitialize(1));
  }
  ~Rede() {
    if (ssl) sslExit();
    if (sock) socketExit();
  }
};
}

bool rede_ver(Novidade &n, const std::atomic<bool> &parar) {
  Rede r;
  if (!r.ssl) return false;
  std::string json;
  return pegar("https://api.github.com/repos/" REPO "/releases/latest", parar, 1 << 20,
               [&](const char *p, size_t t) { json.append(p, t); return json.size() <= (1 << 20); }) &&
         ler_novidade(json, VERSAO, n);
}

bool rede_baixar(const Novidade &n, const std::string &para, std::atomic<int> &pct, const std::atomic<bool> &parar,
                 std::string &erro) {
  Rede r;
  if (!r.ssl) { erro = "Sem rede."; return false; }
  FILE *f = fopen(para.c_str(), "wb");
  if (!f) { erro = "Não consegui gravar no cartão."; return false; }
  Sha256Context sha;
  sha256ContextCreate(&sha);
  long long veio = 0;
  bool disco = true;
  unsigned char inicio[32] = {0};
  bool ok = pegar(n.url, parar, n.tamanho, [&](const char *p, size_t t) {
    for (size_t i = 0; i < t && veio + (long long)i < 32; i++) inicio[veio + i] = p[i];
    sha256ContextUpdate(&sha, p, t);
    veio += t;
    pct = (int)(veio * 100 / n.tamanho);
    return disco = fwrite(p, 1, t, f) == t;
  });
  disco = fclose(f) == 0 && disco;
  unsigned char h[32];
  sha256ContextGetHash(&sha, h);
  char hex[65];
  for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", h[i]);
  if (!disco) erro = "Não consegui gravar: veja o espaço do cartão.";
  else if (!ok || veio != n.tamanho) erro = "O download parou no meio. Tente de novo.";
  else if (n.sha != hex || memcmp(inicio + 16, "NRO0", 4)) erro = "O arquivo chegou com defeito. Tente de novo.";
  else return true;
  remove(para.c_str());
  return false;
}
