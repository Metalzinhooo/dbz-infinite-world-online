#include "ui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

const Area ABA_1 = {34, 74, 220, 46}, ABA_2 = {264, 74, 220, 46}, BOTAO_A = {34, 620, 420, 56}, BOTAO_X = {470, 620, 330, 56}, BOTAO_Y = {816, 620, 430, 56};

enum : uint32_t {
  TEXTO = 0xFFFFFF, SUAVE = 0xCFDAEC, FRACO = 0xA3B4CE, APAGADO = 0x7E92B2, LARANJA = 0xFF9A3C, QUENTE = 0xFFCE3C,
  TINTA = 0x2A1400, VERDE = 0x6BE57A, VERMELHO = 0xFF8478, LINHA = 0x0D141E, BORDA = 0x2D3E58, BORDA2 = 0x4A5C7A,
  SEM = 0xFF000000u
};

static uint32_t *s_px;
static const unsigned char *s_fonte;
void ui_fonte(const unsigned char *f) { s_fonte = f; }

static float um(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static uint32_t mistura(uint32_t a, uint32_t b, float t) {
  uint32_t o = 0;
  for (int s = 0; s <= 16; s += 8) o |= (uint32_t)(((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t + .5f) << s;
  return o;
}

// cor 0xRRGGBB sobre o pixel (guardado como R,G,B,A na memoria)
static void ponto(int x, int y, uint32_t c, float a = 1) {
  if (x < 0 || y < 0 || x >= 1280 || y >= 720 || a <= 0) return;
  uint32_t &d = s_px[y * 1280 + x];
  uint32_t v = ((c >> 16) & 255) | (c & 0xFF00) | ((c & 255) << 16) | 0xFF000000u;
  if (a >= .995f) { d = v; return; }
  uint32_t o = 0xFF000000u;
  for (int s = 0; s <= 16; s += 8) o |= (uint32_t)(((d >> s) & 255) * (1 - a) + ((v >> s) & 255) * a + .5f) << s;
  d = o;
}

// caixa de cantos redondos, com degrade de cima para baixo e borda
static void caixa(int x, int y, int w, int h, int r, uint32_t cima, uint32_t baixo = SEM, uint32_t borda = SEM, int esp = 2) {
  if (w <= 0 || h <= 0) return;
  r = std::min(r, std::min(w, h) / 2);
  for (int j = 0; j < h; j++) {
    uint32_t cor = baixo == SEM ? cima : mistura(cima, baixo, h > 1 ? (float)j / (h - 1) : 0);
    bool canto_y = j < r || j >= h - r, borda_y = borda != SEM && (j < esp || j >= h - esp);
    for (int i = 0; i < w; i++) {
      uint32_t c = cor;
      float a = 1;
      if (canto_y && (i < r || i >= w - r)) {
        float dx = i < r ? r - i - .5f : i - (w - r) + .5f, dy = j < r ? r - j - .5f : j - (h - r) + .5f;
        float d = std::sqrt(dx * dx + dy * dy) - r;
        a = um(.5f - d);
        if (borda != SEM) c = mistura(cor, borda, um(d + esp + .5f));
      } else if (borda_y || (borda != SEM && (i < esp || i >= w - esp))) {
        c = borda;
      }
      ponto(x + i, y + j, c, a);
    }
  }
}

// ---------------------------------------------------------------- letras (font.bin: 95 larguras + 95 quadros 48x60)
static const int FW = 48, FH = 60, EM = 42, BASE = 46;
struct Letra { int w = 0, h = 0, anda = 0; std::vector<unsigned char> a, b; };

static const Letra &letra(int cod, int px) {
  static std::map<int, Letra> feitas;
  Letra &l = feitas[cod * 128 + px];
  if (l.w) return l;
  // acentos do portugues: a letra sem acento, mais o desenho dele
  char base = cod < 127 ? cod : '?', marca = 0;
  static const char *BASES = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo-ouuuuypy";
  static const char *MARCAS = "`'^~:o ,`'^:`'^: ~`'^~: /`'^:'  `'^~:o ,`'^:`'^: ~`'^~: /`'^:' :";
  if (cod >= 0xC0 && cod <= 0xFF) { base = BASES[cod - 0xC0]; marca = MARCAS[cod - 0xC0]; }
  if (base < 32 || base > 126) base = '?';
  std::vector<float> a(FW * FH), b(FW * FH);
  const unsigned char *g = s_fonte + 95 + (base - 32) * FW * FH;
  for (int i = 0; i < FW * FH; i++) {
    int y = i / FW;
    unsigned char v = base == 'i' && marca && y < 23 ? 0 : g[i];
    a[i] = (v >> 4) / 15.f;
    b[i] = (v & 15) / 15.f;
  }
  if (marca && marca != ' ' && marca != '/' && marca != 'o') {
    int x0 = FW, x1 = 0;
    for (int i = 0; i < FW * FH; i++)
      if (g[i] >> 4 > 7) { x0 = std::min(x0, i % FW); x1 = std::max(x1, i % FW); }
    float c = (x0 + x1 + 1) / 2.f, by = base >= 'a' && base <= 'z' ? 20 : 12;
    auto traco = [&](float ax, float ay, float bx, float byy) {
      for (int y = 0; y < FH; y++)
        for (int x = 0; x < FW; x++) {
          float vx = bx - ax, vy = byy - ay, n = vx * vx + vy * vy;
          float t = n > 0 ? um(((x + .5f - ax) * vx + (y + .5f - ay) * vy) / n) : 0;
          float ex = x + .5f - ax - t * vx, ey = y + .5f - ay - t * vy, e = std::sqrt(ex * ex + ey * ey);
          a[y * FW + x] = std::max(a[y * FW + x], um(2.6f - e));
          b[y * FW + x] = std::max(b[y * FW + x], um(6.2f - e));
        }
    };
    if (marca == '\'') traco(c - 2, by, c + 4, by - 8);
    if (marca == '`') traco(c + 2, by, c - 4, by - 8);
    if (marca == '^') { traco(c - 6, by, c, by - 7); traco(c, by - 7, c + 6, by); }
    if (marca == ':') { traco(c - 5.5f, by - 2, c - 5.5f, by - 2); traco(c + 5.5f, by - 2, c + 5.5f, by - 2); }
    if (marca == '~') { traco(c - 8, by - 1, c - 4, by - 5); traco(c - 4, by - 5, c + 3, by - 2); traco(c + 3, by - 2, c + 8, by - 6); }
    if (marca == ',') { traco(c + 1, 45, c - .5f, 50); traco(c - .5f, 50, c + 3, 53); traco(c + 3, 53, c - 3, 56); }
  }
  float k = (float)px / EM;
  l.w = (int)std::ceil(FW * k);
  l.h = (int)std::ceil(FH * k);
  l.anda = s_fonte[base - 32];
  l.a.assign(l.w * l.h, 0);
  l.b.assign(l.w * l.h, 0);
  for (int y = 0; y < l.h; y++)
    for (int x = 0; x < l.w; x++) {  // media da area que o pixel cobre
      float u0 = x / k, u1 = std::min((float)FW, (x + 1) / k), v0 = y / k, v1 = std::min((float)FH, (y + 1) / k), sa = 0, sb = 0;
      for (int v = (int)v0; v < v1; v++)
        for (int u = (int)u0; u < u1; u++) {
          float p = (std::min(u1, u + 1.f) - std::max(u0, (float)u)) * (std::min(v1, v + 1.f) - std::max(v0, (float)v));
          sa += a[v * FW + u] * p;
          sb += b[v * FW + u] * p;
        }
      l.a[y * l.w + x] = (unsigned char)(um(sa * k * k) * 255);
      l.b[y * l.w + x] = (unsigned char)(um(sb * k * k) * 255);
    }
  return l;
}

static std::vector<int> codigos(const std::string &t) {  // UTF-8 -> Latin-1
  std::vector<int> o;
  for (size_t i = 0; i < t.size(); i++) {
    unsigned char c = t[i];
    if (c < 0x80) o.push_back(c < 32 ? ' ' : c);
    else if ((c & 0xE0) == 0xC0 && i + 1 < t.size()) o.push_back(((c & 31) << 6) | (t[++i] & 63));
    else if ((c & 0xC0) != 0x80) o.push_back('?');
  }
  return o;
}

static float medir(const std::vector<int> &c, int px) {
  float w = 0;
  for (int v : c) w += letra(v, px).anda * (float)px / EM;
  return w;
}

// y = meio da linha; alinha: 0 esquerda, 1 centro, 2 direita; larg: corta com reticencias
static float texto(float x, int y, const std::string &t, int px, uint32_t cor, int alinha = 0, int larg = 0, uint32_t contorno = LINHA) {
  std::vector<int> c = codigos(t);
  if (larg && medir(c, px) > larg) {
    while (!c.empty() && medir(c, px) + medir({'.', '.', '.'}, px) > larg) c.pop_back();
    c.insert(c.end(), {'.', '.', '.'});
  }
  float w = medir(c, px);
  if (alinha == 1) x -= w / 2;
  if (alinha == 2) x -= w;
  int topo = y - (int)(px * (BASE - 15) / (float)EM);
  for (int passada = contorno == SEM ? 1 : 0; passada < 2; passada++) {
    float cx = x - 5.f * px / EM;
    for (int v : c) {
      const Letra &l = letra(v, px);
      const std::vector<unsigned char> &m = passada ? l.a : l.b;
      for (int j = 0; j < l.h; j++)
        for (int i = 0; i < l.w; i++)
          if (m[j * l.w + i]) ponto((int)(cx + .5f) + i, topo + j, passada ? cor : contorno, m[j * l.w + i] / 255.f);
      cx += l.anda * (float)px / EM;
    }
  }
  return w;
}

// ---------------------------------------------------------------- esferas (as da tela de opcoes do jogo)
static void esfera(int cx, int cy, int tam, int estrelas, bool acesa = true) {
  static std::map<int, std::vector<uint32_t>> feitas;
  std::vector<uint32_t> &img = feitas[tam * 100 + estrelas * 2 + acesa];
  if (img.empty()) {
    img.assign(tam * tam, 0);
    uint32_t topo = acesa ? 0xFFC446 : 0x4A5A74, baixo = acesa ? 0xEC700E : 0x2C394F, borda = acesa ? 0x783200 : 0x182232,
             verm = acesa ? 0xCE1814 : 0x202B3D, brilho = acesa ? 0xFFF6D6 : 0x687A96;
    static const float AT[7][14] = {{0, .03f}, {-.27f, .03f, .27f, .03f}, {0, -.26f, -.29f, .24f, .29f, .24f},
        {-.25f, -.23f, .25f, -.23f, -.25f, .27f, .25f, .27f}, {0, -.40f, -.40f, -.07f, .40f, -.07f, -.25f, .38f, .25f, .38f},
        {0, -.44f, -.38f, -.20f, .38f, -.20f, -.38f, .25f, .38f, .25f, 0, .46f},
        {0, 0, 0, -.48f, -.42f, -.24f, .42f, -.24f, -.42f, .25f, .42f, .25f, 0, .49f}};
    float r = estrelas == 1 ? .52f : estrelas == 2 ? .30f : estrelas == 3 ? .29f : estrelas == 4 ? .27f : .22f;
    float passo = 2.f / tam, linha = std::max(1.2f, tam * .035f);
    for (int j = 0; j < tam; j++)
      for (int i = 0; i < tam; i++) {
        float x = (i + .5f) * passo - 1, y = (j + .5f) * passo - 1, d = (std::hypot(x, y) - 1) / passo;
        if (d > .5f) continue;
        uint32_t c = mistura(mistura(topo, baixo, (y + 1) / 2), borda, um(d + linha + .5f));
        for (int s = 0; s < estrelas; s++) {
          float sx = x - AT[estrelas - 1][s * 2], sy = y - AT[estrelas - 1][s * 2 + 1];
          if (std::fabs(sx) > r + passo || std::fabs(sy) > r + passo) continue;
          float vx[10], vy[10], perto = 1e9f;
          bool dentro = false;
          for (int k = 0; k < 10; k++) {
            float an = (36 * k - 90) * 3.14159265f / 180, rr = r * (k % 2 ? .42f : 1);
            vx[k] = rr * std::cos(an);
            vy[k] = rr * std::sin(an);
          }
          for (int k = 0, q = 9; k < 10; q = k++) {
            float ex = vx[q] - vx[k], ey = vy[q] - vy[k], t = um(((sx - vx[k]) * ex + (sy - vy[k]) * ey) / (ex * ex + ey * ey));
            perto = std::min(perto, std::hypot(sx - vx[k] - t * ex, sy - vy[k] - t * ey));
            if ((vy[k] > sy) != (vy[q] > sy) && sx < ex * (sy - vy[k]) / ey + vx[k]) dentro = !dentro;
          }
          c = mistura(c, verm, um(.5f - (dentro ? -perto : perto) / passo));
        }
        c = mistura(c, brilho, um(.5f - (std::hypot(x + .38f, y + .46f) - .17f) / passo) * (estrelas == 1 ? 1 : .8f));
        img[j * tam + i] = ((uint32_t)(um(.5f - d) * 255) << 24) | c;
      }
  }
  for (int j = 0; j < tam; j++)
    for (int i = 0; i < tam; i++) {
      uint32_t v = img[j * tam + i];
      ponto(cx - tam / 2 + i, cy - tam / 2 + j, v & 0xFFFFFF, (v >> 24) / 255.f);
    }
}

// ---------------------------------------------------------------- a tela
static std::string tempo(long s) {
  char b[32];
  if (s >= 3600) snprintf(b, sizeof b, "%ld h %02ld min", s / 3600, s / 60 % 60);
  else snprintf(b, sizeof b, "%ld min %02ld s", s / 60, s % 60);
  return b;
}

static void botao(const Area &a, const char *tecla, const std::string &t, bool ouro) {
  if (ouro) caixa(a.x, a.y, a.w, a.h, 12, 0xFFE07A, 0xF2900A, 0xFFF0B0);
  else caixa(a.x, a.y, a.w, a.h, 12, 0x3A4A64, 0x28364C, BORDA2);
  caixa(a.x + 14, a.y + a.h / 2 - 16, 32, 32, 16, ouro ? TINTA : 0x0D141E);
  texto(a.x + 30, a.y + a.h / 2, tecla, 19, ouro ? 0xFFE07A : TEXTO, 1, 0, SEM);
  texto(a.x + a.w / 2 + 16, a.y + a.h / 2, t, 24, ouro ? TINTA : TEXTO, 1, a.w - 70, ouro ? SEM : LINHA);
}

static const char *NOMES[4] = {"Preparar os arquivos", "Gerar o código do jogo", "Compilar o código", "Juntar o jogo"};
static const char *DESCRICOES[4] = {"Copia para o cartão o que o montador usa.", "Lê o seu disco e escreve o código do jogo.",
                                    "O Switch compila cada arquivo do código. É a parte mais demorada.",
                                    "Liga tudo e grava o jogo pronto no cartão."};

void ui_desenhar(uint32_t *px, const Estado &e) {
  s_px = px;
  bool ocupado = e.passo >= PREPARANDO && e.passo <= JUNTANDO;
  int atual = e.passo == PRONTO ? 5 : e.passo == FALHOU ? e.parou : e.passo;
  float parte = e.total > 0 ? um((float)e.feitos / e.total) : 0;

  // moldura laranja, faixas inclinadas e o painel azul
  caixa(0, 0, 1280, 720, 0, 0xFF8430, 0xEC5C14, 0x962C04);
  caixa(2, 2, 1276, 58, 0, 0xFF9A48, 0xF0681C);
  caixa(2, 2, 1276, 2, 0, 0xFFC890);
  for (int i = 0; i < 9; i++) {
    int x = 460 + 52 * i, t = (int)(32 - 3.2f * i);
    for (int y = 3; y < 57; y++) {
      int d = (int)((57 - y) * .42f);
      for (int k = 0; k < t; k++) ponto(x + d + k, y, i % 2 ? 0xFB8636 : 0xFF944A);
    }
  }
  esfera(34, 30, 36, 4);
  float w = texto(64, 30, "INFINITE WORLD", 28, TEXTO);
  texto(64 + w + 9, 30, "ONLINE", 28, 0xFFE45C);
  texto(1254, 30, "DBLauncher", 24, TEXTO, 2);
  caixa(10, 62, 1260, 648, 16, 0x1E2C3E, 0x141E2C, 0x60220A);

  // abas e as sete esferas
  caixa(28, 68, 462, 58, 12, 0x172231);
  const Area abas[2] = {ABA_1, ABA_2};
  const char *nomes_aba[2] = {"Jogo", "Processo"};
  for (int i = 0; i < 2; i++) {
    const Area &a = abas[i];
    if (e.aba == i) caixa(a.x, a.y, a.w, a.h, 10, 0x1A76EC, 0x084AB0, QUENTE);
    else caixa(a.x, a.y, a.w, a.h, 10, 0x3A4A64, 0x28364C, BORDA2);
    texto(a.x + a.w / 2, a.y + a.h / 2, nomes_aba[i], 22, TEXTO, 1);
  }
  for (int i = 0; i < 7; i++) {
    bool acesa = !ocupado || i < (int)((atual - 1 + parte) * 7 / 4) || (i == 0);
    esfera(984 + i * 40, 97, 34, i + 1, acesa);
  }

  // cartao do titulo
  caixa(28, 136, 1224, 82, 14, 0x2F4666, 0x1B2A3F, BORDA2);
  std::string titulo, sub;
  uint32_t cor = QUENTE;
  if (ocupado) { titulo = NOMES[atual - 1]; sub = e.atual.empty() ? DESCRICOES[atual - 1] : e.atual; }
  else if (e.passo == PRONTO) { titulo = "Jogo pronto!"; sub = "Montado no seu Switch em " + tempo(e.seg) + "."; }
  else if (e.passo == FALHOU) { titulo = "Não deu certo"; sub = e.erro; cor = VERMELHO; }
  else if (!e.modo_jogo) { titulo = "Falta memória"; sub = "Feche e abra segurando R em cima de um jogo."; cor = VERMELHO; }
  else if (e.antigo && e.tem_disco) { titulo = "Atualização do jogo"; sub = "Versão " VERSAO " disponível. Seus salvamentos ficam como estão."; }
  else if (e.jogo) { titulo = "Jogo instalado"; sub = e.tem_disco ? "Disco: " + e.disco : "Pronto para jogar."; }
  else if (!e.tem_disco) { titulo = "Falta o disco"; sub = "Copie a sua .iso para a pasta switch/DBLauncher do cartão."; cor = VERMELHO; }
  else { titulo = "Montar o jogo"; sub = "Disco: " + e.disco; }
  texto(52, 164, titulo, 33, cor, 0, 700);
  texto(52, 197, sub, 19, SUAVE, 0, ocupado ? 900 : 1170);
  if (ocupado) {
    char b[16];
    snprintf(b, sizeof b, "%d%%", (int)(parte * 100));
    if (e.total > 0) texto(1230, 165, b, 40, QUENTE, 2);
    std::string t = tempo(e.seg);
    if (e.passo == COMPILANDO && e.feitos >= 4) t += "  -  faltam cerca de " + tempo((long)(e.seg_etapa * (1 - parte) / parte));
    texto(1230, 198, t, 17, FRACO, 2);
  }

  caixa(28, 228, 1224, 380, 14, 0x24354C, 0x172231, BORDA2);
  if (e.aba == ABA_JOGO) {
    for (int i = 0; i < 4; i++) {
      int y = 240 + i * 91, n = i + 1;
      bool feito = atual > n, agora = atual == n;
      caixa(40, y, 1200, 83, 10, 0x111A26, SEM, agora ? QUENTE : SEM);
      esfera(84, y + 41, 50, n, feito || agora);
      texto(128, y + 28, NOMES[i], 24, feito || agora ? TEXTO : SUAVE);
      texto(128, y + 58, DESCRICOES[i], 18, FRACO, 0, 800);
      std::string st = feito ? "Pronto" : "Esperando";
      uint32_t c = feito ? VERDE : APAGADO;
      if (agora) {
        st = e.passo == FALHOU ? "Falhou" : e.total > 0 ? std::to_string(e.feitos) + " de " + std::to_string(e.total) : "Trabalhando";
        c = e.passo == FALHOU ? VERMELHO : LARANJA;
      }
      texto(1216, y + 42, st, 22, c, 2);
      if (agora && ocupado) {
        caixa(940, y + 62, 276, 8, 4, 0x0D141E);
        caixa(940, y + 62, (int)(276 * parte), 8, 4, 0xFFCE3C, 0xF2900A);
      }
    }
  } else {
    caixa(44, 242, 1192, 22, 11, 0x0D141E, SEM, BORDA);
    float geral = e.passo == PRONTO ? 1 : atual > 0 ? um((atual - 1 + parte) / 4) : 0;
    if (geral > 0) caixa(46, 244, std::max(18, (int)(1188 * geral)), 18, 9, 0xFFE07A, 0xF2900A);
    int topo = 274;
    if (e.passo == COMPILANDO)
      for (size_t i = 0; i < e.nucleos.size() && i < 3; i++) {
        int x = 44 + (int)i * 400;
        caixa(x, 274, 392, 60, 10, 0x111A26, SEM, BORDA);
        esfera(x + 30, 304, 34, (int)i + 1, !e.nucleos[i].empty());
        texto(x + 56, 292, "Núcleo " + std::to_string(i + 1), 16, APAGADO);
        texto(x + 56, 316, e.nucleos[i].empty() ? "parado" : e.nucleos[i], 19, TEXTO, 0, 320);
        topo = 344;
      }
    caixa(44, topo, 1192, 596 - topo, 10, 0x0D141E, SEM, BORDA);
    int cabem = (596 - topo - 16) / 24, de = std::max(0, (int)e.log.size() - cabem);
    for (int i = de; i < (int)e.log.size(); i++)
      texto(60, topo + 20 + (i - de) * 24, e.log[i], 16, i + 1 == (int)e.log.size() ? TEXTO : FRACO, 0, 1160, SEM);
    if (e.log.empty()) texto(640, (topo + 596) / 2, "Aqui aparece cada passo da montagem do jogo.", 20, APAGADO, 1);
  }

  // botoes e rodape
  bool jogar = e.passo == PRONTO || (e.passo == PARADO && e.jogo);
  if (e.passo == PARADO && e.antigo && e.modo_jogo && e.tem_disco) {
    botao(BOTAO_A, "A", "Atualizar o jogo", true);
    botao(BOTAO_X, "X", "Jogar o atual", false);
  } else {
    if (jogar) botao(BOTAO_A, "A", "Jogar", true);
    else if (e.passo == PARADO && e.modo_jogo && e.tem_disco) botao(BOTAO_A, "A", "Montar o jogo", true);
    if (e.passo == PARADO && e.jogo && e.modo_jogo && e.tem_disco) botao(BOTAO_X, "X", "Montar do disco", false);
  }
  if (ocupado) texto(34, 648, "Deixe o Switch na tomada e não feche o DBLauncher.", 21, LARANJA);
  if (!ocupado && e.upd == UPD_HA) botao(BOTAO_Y, "Y", "Atualizar para " + e.nova, false);
  if (e.upd == UPD_BAIXANDO || e.upd == UPD_TROCAR)
    texto(1246, 648, "Baixando a versão " + e.nova + ": " + std::to_string(e.upd_pct) + "%", 21, LARANJA, 2);
  if (!e.upd_erro.empty() && e.upd == UPD_HA) texto(1246, 610, e.upd_erro, 16, VERMELHO, 2);
  caixa(28, 684, 1224, 1, 0, BORDA2);
  texto(34, 697, ocupado ? "L / R: trocar de aba" : "L / R: trocar de aba     +: sair", 16, FRACO, 0, 0, SEM);
  texto(1246, 697, "Versão " VERSAO, 16, FRACO, 2, 0, SEM);
}
