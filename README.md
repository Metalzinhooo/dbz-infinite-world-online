<div align="center">

# DBZ Infinite World Online

**Dragon Ball Z: Infinite World com modo online nativo, no PC e no Android.**

[![Versão](https://img.shields.io/github/v/release/Metalzinhooo/dbz-infinite-world-online?label=vers%C3%A3o&color=f29230)](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/Metalzinhooo/dbz-infinite-world-online/total?label=downloads&color=5638b0)](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases)
[![Licença](https://img.shields.io/badge/licen%C3%A7a-AGPL--3.0-2c62d8)](LICENSE)
![Plataformas](https://img.shields.io/badge/plataformas-Windows%20%7C%20Android-3c3c4a)

[**Baixar a versão mais nova**](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases/latest) · [Novidades](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases) · [Guia do online](ONLINE.md) · [Créditos](CREDITOS.md)

<img src="docs/prints/v16-mestre-kame.jpg" width="800" alt="Tela do Mestre Kame com Entrar, Criar Conta e Jogar Offline">

</div>

---

## O que é

Um launcher que recompila o **Dragon Ball Z: Infinite World** (PS2) a partir da **sua própria cópia** do jogo e gera um
executável nativo para Windows ou um `.apk` para Android. Além do jogo completo, ele traz um **modo ONLINE** dentro do
menu principal, com contas, partidas ranqueadas, lobbies, loja e save na nuvem.

> **Nenhum arquivo do jogo vem neste repositório nem nas versões publicadas.** Você precisa da sua `.iso` (versão USA,
> SLUS-21842). O executável e o `.apk` gerados são só para uso pessoal.

## Destaques

| | |
|---|---|
| 🌐 **Online de verdade** | Partida ranqueada, partida rápida, salas, lobbies com chat, espectadores e replays. |
| ☁️ **Save na nuvem** | Entre com a sua conta e o save (inclusive o modo história) fica no servidor, em qualquer PC. |
| 🏆 **Ranqueada** | 5 lutas de colocação, 13 patentes, temporadas, ranking e perfil. |
| 🛒 **Loja e recompensas** | Zeni a cada luta, presente diário, objetivos, skins, auras e códigos de resgate. |
| 📱 **PC e Android** | As duas versões jogam juntas, com a mesma conta. |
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
<td><img src="docs/prints/v15-loja-skins.jpg" alt="Loja de skins"></td>
</tr>
<tr>
<td align="center">Auras de ki nas lutas online</td>
<td align="center">Loja de skins</td>
</tr>
<tr>
<td><img src="docs/prints/v14-perfil.jpg" alt="Perfil"></td>
<td><img src="docs/prints/v15-recompensas.jpg" alt="Recompensas"></td>
</tr>
<tr>
<td align="center">Perfil do jogador</td>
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
- Um PC com Windows para gerar o `.apk` (uma vez)

## Instalação

### No PC
1. Baixe `DBZ-Infinite-World-Online-PC-vX.zip` na [página de versões](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases/latest) e extraia numa pasta nova.
2. Coloque a sua `.iso` na pasta `ISO`.
3. Abra `Iniciar.exe` e clique em **Compilar versão ONLINE**. A primeira vez leva alguns minutos; as próximas só recompilam o que mudou.
4. Clique em **Iniciar**.

O launcher mostra cada etapa e procura atualizações sozinho. O executável anterior fica guardado até o novo passar na validação.

### No celular
1. No PC, baixe `DBZ-Infinite-World-Online-Android-vX.zip`, extraia, coloque a `.iso` na pasta `ISO`, abra `Iniciar.exe` e clique em **Gerar .apk**.
2. Copie o `.apk` e a `.iso` para o celular, instale o `.apk` e escolha a `.iso` na primeira abertura.

O app tem launcher próprio, opções de vídeo e um editor para mover, aumentar ou esconder os botões da tela. Controle bluetooth também funciona.

> Os programas não são assinados, então o Windows pode mostrar um aviso na primeira vez.

## Como jogar

### Conta ou offline
Na tela do Mestre Kame (onde ficavam New Game e Load Game) aparecem três opções:

- **Entrar** ou **Criar Conta**: o save fica no servidor e é baixado ao entrar. O jogo vai direto para o menu principal, com todos os lutadores e mapas liberados. No primeiro acesso, a conta recebe uma cópia do save do computador.
- **Jogar Offline**: usa o save do computador, como no jogo original, sem o modo ONLINE.

A senha tem de 8 a 24 caracteres. Não existe recuperação por e-mail: guarde a sua senha e não use a de outro site.

### Modos online
| Modo | O que faz |
|---|---|
| **Ranqueada** | Procura um rival do seu nível. Vencer dá RP, perder tira, abandonar tira mais. |
| **Partida rápida** | Luta casual com quem estiver procurando. |
| **Salas** | Criar, procurar ou entrar com código ou senha. |
| **Lobbies** | Até 16 pessoas, estações de duelo e rei do morro, desafios e chat. |
| **Assistir** | Acompanha uma luta em andamento. |
| **Replays** | Revê as suas últimas lutas online, com avanço rápido. |
| **Loja** | Recompensas, skins, auras, títulos e o campo **Resgatar código**. |
| **Perfil** | Patente, ranking, amigos, conta e replays. |

### Regras do online
- Todos lutam com o mesmo progresso e todos os lutadores; o save não interfere.
- Cinco barras de vida, sem cápsulas de vida. Na ranqueada, sem cápsulas amarelas.
- O Aura Burst (L2) foi removido.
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
| F1 | Configurações |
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

Sim, contanto que os dois estejam na mesma versão da rede. O launcher avisa quando há atualização.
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
