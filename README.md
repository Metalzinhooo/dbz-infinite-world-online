<div align="center">

# DBZ Infinite World Online

**Dragon Ball Z: Infinite World com modo online nativo, no PC, no Android e no Nintendo Switch.**

[![Versão](https://img.shields.io/github/v/release/Metalzinhooo/dbz-infinite-world-online?label=vers%C3%A3o&color=f29230)](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/Metalzinhooo/dbz-infinite-world-online/total?label=downloads&color=5638b0)](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases)
[![Licença](https://img.shields.io/badge/licen%C3%A7a-AGPL--3.0-2c62d8)](LICENSE)
![Plataformas](https://img.shields.io/badge/plataformas-Windows%20%7C%20Android%20%7C%20Switch-3c3c4a)

[**Baixar a versão mais nova**](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases/latest) · [Novidades](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases) · [Guia do online](ONLINE.md) · [Créditos](CREDITOS.md)

<img src="docs/prints/v20-luta.jpg" width="800" alt="Seleção, tela de VS e luta na versão 2.0">

</div>

---

## O que é

Um launcher que recompila o **Dragon Ball Z: Infinite World** (PS2) a partir da **sua própria cópia** do jogo e gera um
executável nativo para Windows ou o jogo nativo para Android, feito no próprio celular. Além do jogo completo, ele traz um **modo ONLINE** dentro do
menu principal, com contas, partidas ranqueadas, lobbies, loja e save na nuvem.

> **Nenhum arquivo do jogo vem neste repositório nem nas versões publicadas.** Você precisa da sua `.iso` (versão USA,
> SLUS-21842). O executável e o `.apk` gerados são só para uso pessoal.

## Destaques

| | |
|---|---|
| 🌐 **Online de verdade** | Partida ranqueada, partida rápida, salas com chat, convite de amigos, espectadores e replays com os comandos. |
| ☁️ **Save na nuvem** | Entre com a sua conta e o save (inclusive o modo história) fica no servidor, em qualquer PC. |
| 🏆 **Ranqueada** | 5 lutas de colocação, 13 patentes, temporadas, ranking e perfil. |
| 🛒 **Loja e recompensas** | Zeni a cada luta, presente diário, objetivos e códigos de resgate. |
| 👕 **Skins, auras e magias** | Cinco pacotes de skins para os 42 lutadores, auras e cores de magia, com prévia em 3D na loja. |
| 📱 **PC, Android e Switch** | A mesma conta vale nos três. A versão de Switch é nova e está em teste. |
| 🖱️ **Mouse, teclado e controle** | Mouse em todos os menus, botões trocáveis e suporte a gamepad. |
| 🗣️ **Seis idiomas** | Português, inglês, espanhol, francês, alemão e italiano. |

## Galeria

<table>
<tr>
<td><img src="docs/prints/v16-menu-principal.jpg" alt="Menu principal"></td>
<td><img src="docs/prints/v14-online.jpg" alt="Menu online"></td>
</tr>
<tr>
<td align="center">Menu principal com o modo ONLINE</td>
<td align="center">Menu ONLINE com a patente da temporada</td>
</tr>
<tr>
<td><img src="docs/prints/v15-auras.jpg" alt="Auras em luta"></td>
<td><img src="docs/prints/v17-loja.jpg" alt="Loja de skins com prévia em 3D"></td>
</tr>
<tr>
<td align="center">Auras de ki nas lutas online</td>
<td align="center">Loja de skins, separada por lutador</td>
</tr>
<tr>
<td><img src="docs/prints/v17-perfil.jpg" alt="Perfil com o lutador em 3D"></td>
<td><img src="docs/prints/v15-recompensas.jpg" alt="Recompensas"></td>
</tr>
<tr>
<td align="center">Perfil com o lutador em 3D</td>
<td align="center">Presente diário e objetivos</td>
</tr>
<tr>
<td><img src="docs/prints/v11-lobby.jpg" alt="Lobby"></td>
<td><img src="docs/prints/v14-pos-luta.jpg" alt="Menu depois da luta"></td>
</tr>
<tr>
<td align="center">Lobby com estações de duelo</td>
<td align="center">Menu depois da luta, com uma seta para cada jogador</td>
</tr>
</table>

## Requisitos

**PC**
- Windows 10 ou 11, 64 bits
- Processador com SSE4.2
- 4 GB livres em disco
- A sua `.iso` do jogo (USA, SLUS-21842)

**Android**
- Android 9 ou mais novo, arm64
- Cerca de 1,5 GB livres, além da `.iso`
- A sua `.iso` do jogo (USA, SLUS-21842)

**Nintendo Switch** (em teste)
- Console com o menu homebrew
- A sua `.iso` do jogo (USA, SLUS-21842)

## Instalação

### No PC
1. Baixe `DBZ-Infinite-World-Online-vX-windows-x64.exe` na [página de versões](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases/latest) e abra. Ele cria a pasta `DBZ Infinite World Online` ao lado dele e abre o launcher.
2. Coloque a sua `.iso` na pasta `ISO`, dentro dela.
3. No launcher, clique em **Compilar versão ONLINE**. A primeira vez leva alguns minutos; as próximas só recompilam o que mudou.
4. Clique em **Iniciar**.

O launcher mostra cada etapa. Quando sai uma versão nova, ele baixa, confere e instala por cima com um clique, sem mexer nos saves. O executável anterior fica guardado até o novo passar na validação.

### No celular
1. Copie a sua `.iso` para o celular.
2. Baixe `DBZ-Infinite-World-Online-vX-android-arm64.apk`, instale e abra o **Instalador Infinite World**.
3. Escolha a `.iso` e espere. O jogo é feito no próprio celular: demora mais em aparelhos simples, então deixe carregando.
4. Toque em **Instalar** e, na primeira abertura do jogo, escolha a `.iso`.

Prefere usar o PC? O launcher também tem o botão **Gerar .apk**. O Android não deixa trocar o jogo feito num lugar pelo feito no outro: atualize sempre por onde instalou.

Quando sai uma versão nova, o jogo e o instalador avisam: toque em **Atualizar agora** e confirme quando o Android perguntar. O jogo é feito de novo sozinho.

O app tem launcher próprio, opções de vídeo e um editor para mover, aumentar ou esconder os botões da tela. Controle bluetooth também funciona.

### No Nintendo Switch (em teste)
1. Baixe `DBZ-Infinite-World-Online-vX-switch.nro` e copie para a pasta `switch/DBLauncher` do cartão, junto com a sua `.iso`.
2. Abra o menu homebrew segurando **R** em cima de um jogo e escolha o **DBLauncher**.
3. Aperte **A** para montar o jogo. A primeira vez leva cerca de 4 horas: deixe o console na tomada.

Quando sai uma versão nova, aperte **Y** para atualizar o launcher e depois **A** para atualizar o jogo. Os saves continuam. O código está em [Switch](Switch).

> Os programas não são assinados, então o Windows pode mostrar um aviso na primeira vez.

## Como jogar

### Conta ou offline
Na tela do Mestre Kame (onde ficavam New Game e Load Game) aparecem três opções:

- **Entrar** ou **Criar Conta**: o save fica no servidor e é baixado ao entrar. O jogo vai direto para o menu principal. No online, todos os lutadores e mapas estão liberados; no modo História e no Versus vale o seu progresso. No primeiro acesso, a conta recebe uma cópia do save do computador.
- **Jogar Offline**: usa o save do computador, como no jogo original, sem o modo ONLINE.

A senha tem de 4 a 24 caracteres. Não existe recuperação por e-mail: guarde a sua senha e não use a de outro site.

### Modos online
| Modo | O que faz |
|---|---|
| **Ranqueada** | Procura um rival do seu nível. Vencer dá RP, perder tira, abandonar tira mais. |
| **Partida rápida** | Luta casual com quem estiver procurando. |
| **Salas** | Criar, procurar ou entrar com código ou senha. |
| **Lobbies** | Até 16 pessoas, estações de duelo e rei do morro, desafios e chat. |
| **Assistir** | Acompanha uma luta em andamento. |
| **Replays** | Revê as suas últimas lutas online, com avanço rápido. |
| **Loja** | Recompensas, inventário, skins, auras, magias, títulos e o campo **Resgatar código**. |
| **Perfil** | Patente, ranking, amigos, conta e replays. |

### Regras do online
- Todos lutam com o mesmo progresso e todos os lutadores; o save não interfere.
- As regras são as mesmas na ranqueada, na partida rápida, nas salas e nos lobbies: regras do server.
- Cinco barras de vida, sem itens nem cápsulas de equipamento. Golpes especiais e transformações continuam. As cápsulas de reviver só valem no casual.
- Sem Aura Burst (L2) e sem o palco World Tournament.
- Fora do online, o L2 é o original na História e pode ser Clássico, Novo ou Desligado no Versus e no treino (nas Opções).
- Não há pausa. Segurar START por 3 segundos desiste da luta.
- Se a conexão cair, há 20 segundos para voltar à mesma luta.
- A seleção do adversário fica escondida até a luta começar.

### Controles (teclado)
| Tecla | Função |
|---|---|
| Setas | Direcional |
| W A S D | Analógico esquerdo |
| I / L / K / J | Triângulo / Círculo / X / Quadrado |
| Q / E | L1 / R1 |
| U / O | L2 / R2 |
| Enter / Backspace | START / SELECT |
| F11 | Tela cheia |
| Mouse | Clique escolhe, botão direito volta |

Tudo pode ser trocado em **Configurações > Controles**. Gamepads funcionam como controle de PS2.

## Perguntas frequentes

<details>
<summary><b>Preciso ter o jogo?</b></summary>

Sim. O launcher só converte a sua `.iso` (versão USA, SLUS-21842). Nada do jogo é distribuído aqui.
</details>

<details>
<summary><b>PC e celular jogam juntos?</b></summary>

Sim, contanto que os dois tenham a versão mais nova: o servidor só aceita ela. O jogo e o launcher avisam quando sai uma atualização.
</details>

<details>
<summary><b>O meu save fica onde?</b></summary>

Com conta, no servidor: ele fica só na memória enquanto o jogo roda e volta ao servidor a cada gravação. No modo
offline, na pasta do jogo, como sempre.
</details>

<details>
<summary><b>O jogo travou ou a compilação falhou.</b></summary>

Clique em **Ver log** no launcher: a pasta `logs` tem a saída completa. Abra uma
[issue](https://github.com/Metalzinhooo/dbz-infinite-world-online/issues) com o que aparece lá.
</details>

<details>
<summary><b>O Windows bloqueou o programa.</b></summary>

Os programas não são assinados. Em "O Windows protegeu o computador", clique em **Mais informações > Executar assim
mesmo**. Na primeira vez online, permita o jogo no firewall.
</details>

## Para quem quer mexer no código

| Pasta | Conteúdo |
|---|---|
| `launcher.py`, `builder.py` | O launcher e as etapas de compilação |
| `Conversor/kit/src/runtime` | O runtime do port: online, menus, skins, auras, save na nuvem |
| `Servidor/` | O servidor de salas (Python + SQLite) e os testes |
| [`ONLINE.md`](ONLINE.md) | Como o online funciona por dentro |

## Créditos e licença

Projeto de fãs, sem fins lucrativos e sem ligação com os donos de Dragon Ball ou do jogo. Baseado no trabalho de
[arielxflores](https://github.com/arielxflores/DBZ-Infinite-World-Vita) e
[aynthor-recomps](https://github.com/aynthor-recomps/dragon-ball-z-infinite-world). Detalhes em [CREDITOS.md](CREDITOS.md).

Distribuído sob a [AGPL-3.0](LICENSE).
