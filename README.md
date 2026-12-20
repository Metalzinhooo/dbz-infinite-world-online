# DBZ: Infinite World — Launcher com modo ONLINE

Launcher para Windows que recompila *Dragon Ball Z: Infinite World* (PS2, USA, SLUS-21842) a partir da **sua própria
cópia** em `.iso` e gera um executável nativo, com uma opção **ONLINE** nova no menu principal.

> **Nenhum arquivo do jogo está aqui**: nem `.iso`, nem executável compilado, nem imagens, sons ou código do jogo.
> Você precisa ter a sua cópia. Não peça nem compartilhe a `.iso` ou o executável gerado.

## Como usar

1. Baixe em [**Releases**](https://github.com/Metalzinhooo/dbz-infinite-world-online/releases/latest) o pacote **PC** e extraia numa pasta.
2. Ponha a sua `.iso` (versão USA) na pasta `ISO`.
3. Abra `Iniciar.exe` e clique em **Compilar versão ONLINE**. O primeiro build leva vários minutos.
4. Clique em **Iniciar jogo**.

Requisitos: Windows 10/11 de 64 bits, processador x64 com SSE4.2 e 4 GB livres. Os programas não são assinados, então
o Windows pode mostrar um aviso.

## No celular (Android 9 ou mais novo, arm64)

Baixe em Releases o pacote **Android**: ele roda no PC e gera o `.apk`. Ponha a sua `.iso` na pasta `ISO`, abra `Iniciar.exe` e
clique em **Gerar .apk**. Copie para o celular o `Infinite World Online.apk` (fica em `Jogo Online`) e a sua `.iso`, instale e
escolha a `.iso` na primeira vez. Botões na tela com desenho de soco, chute, ki e esquiva, que você
move, aumenta ou esconde no editor do app, ou um controle bluetooth. Conta e partidas são as mesmas do PC, e os dois jogam entre si.

O `.apk` não é publicado aqui porque leva o código do jogo: cada um gera o seu, e ele também não deve ser compartilhado.

## Modo online

- **Conta** com nome e senha: o jogo pede antes do menu principal (dá para jogar offline).
- **RANKED MATCH**: 13 patentes com três níveis, temporadas, ranking e perfil.
- **QUICK MATCH, salas e LOBBIES**: estações de duelo e rei do morro, desafios, chat, amigos e espectadores.
- Toda luta online tem cinco barras de vida. Cápsulas de vida não valem, nem as amarelas na ranqueada.
- **REPLAYS**: as últimas 100 lutas online ficam guardadas para rever.
- Depois da luta, um menu para os dois, com uma seta para cada jogador.
- Só os controles viajam pela rede: os dois jogos calculam a mesma luta (lockstep). Não precisa abrir portas no roteador.
- O save não conta no online: os dois jogam com o mesmo progresso, com todos os lutadores.
- Os dois precisam da mesma versão.
- O servidor padrão é pequeno, mantido por voluntário e sem garantia. Não há recuperação de senha por e-mail: guarde a
  sua, e não use uma que você usa em outro lugar. Para ter o seu servidor, veja [`Servidor/`](Servidor/LEIA-ME.txt) e troque
  o endereço na página Online do launcher.

O poder do L2 (Aura Burst) foi tirado do jogo inteiro.

Testado entre cópias do jogo no mesmo PC, inclusive passando pela internet, e entre um celular e o PC; ainda não entre duas
casas.
Detalhes em [ONLINE.md](ONLINE.md).

## O que está neste repositório

| Pasta ou arquivo | O quê |
|---|---|
| `launcher.py`, `builder.py` | A janela e as etapas do build |
| `Conversor/kit/src` | O port: runtime, tradutor do código e o modo ONLINE |
| `Servidor` | Servidor de contas, ranqueada, lobbies e salas (Python, só biblioteca padrão) e instalação em Android |

O conversor e o compilador zig são grandes e vêm só no `.zip` de Releases.

## Créditos e licença

Trabalho derivado, sob a [AGPL-3.0](LICENSE), com modificações feitas em dezembro de 2026 (modo ONLINE, servidor de
salas e launcher):

- [DBZ-Infinite-World-Vita](https://github.com/arielxflores/DBZ-Infinite-World-Vita), de arielxflores: o port de origem.
- [dragon-ball-z-infinite-world](https://github.com/aynthor-recomps/dragon-ball-z-infinite-world) v1.1, de aynthor-recomps: o conversor
  (`DBZ Converter.exe`, com o código-fonte lá) e o port em que este se baseia.
- Demais componentes e licenças: [THIRD_PARTY.md](Conversor/kit/src/THIRD_PARTY.md).

Projeto de fãs, sem ligação com os donos de Dragon Ball ou do jogo, e sem fins lucrativos.

**English:** Windows launcher that recompiles your own copy of the game (USA `.iso`) and adds a native ONLINE menu. A second package builds an Android `.apk` on your PC, for your own use only. No
game files are included. Get the `.zip` from Releases, put your `.iso` in `ISO`, run `Iniciar.exe`.
