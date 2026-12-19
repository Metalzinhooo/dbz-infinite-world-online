# DBZ: Infinite World — Launcher com modo ONLINE

Launcher para Windows que recompila *Dragon Ball Z: Infinite World* (PS2, USA, SLUS-21842) a partir da **sua própria
cópia** em `.iso` e gera um executável nativo, com uma opção **ONLINE** nova no menu principal.

> **Nenhum arquivo do jogo está aqui**: nem `.iso`, nem executável compilado, nem imagens, sons ou código do jogo.
> Você precisa ter a sua cópia. Não peça nem compartilhe a `.iso` ou o executável gerado.

## Como usar

1. Baixe o `.zip` em **Releases** e extraia numa pasta.
2. Ponha a sua `.iso` (versão USA) na pasta `ISO`.
3. Abra `Iniciar.exe` e clique em **Compilar versão ONLINE**. O primeiro build leva vários minutos.
4. Clique em **Iniciar jogo**.

Requisitos: Windows 10/11 de 64 bits, processador x64 com SSE4.2 e 4 GB livres. Os programas não são assinados, então
o Windows pode mostrar um aviso.

## Modo online

- Partidas 1 contra 1 na rede local ou pela internet, sem abrir portas no roteador.
- **CREATE ROOM** em um jogo e **FIND MATCH** no outro. Os dois precisam da mesma versão.
- Só os controles viajam pela rede: os dois jogos calculam a mesma luta (lockstep).
- O servidor padrão é pequeno, mantido por voluntário, sem garantia e sem senha. Para ter o seu, veja
  [`Servidor/`](Servidor/LEIA-ME.txt) e troque o endereço na página Online do launcher.

Testado entre duas cópias do jogo no mesmo PC, inclusive passando pela internet. Detalhes em [ONLINE.md](ONLINE.md).

## O que está neste repositório

| Pasta ou arquivo | O quê |
|---|---|
| `launcher.py`, `builder.py` | A janela e as etapas do build |
| `Conversor/kit/src` | O port: runtime, tradutor do código e o modo ONLINE |
| `Servidor` | Servidor de salas (Python, só biblioteca padrão) e instalação em Android |

O conversor e o compilador zig são grandes e vêm só no `.zip` de Releases.

## Créditos e licença

Trabalho derivado, sob a [AGPL-3.0](LICENSE), com modificações feitas em dezembro de 2026 (modo ONLINE, servidor de
salas e launcher):

- [DBZ-Infinite-World-Vita](https://github.com/arielxflores/DBZ-Infinite-World-Vita), de arielxflores: o port de origem.
- [dragon-ball-z-infinite-world](https://github.com/aynthor-recomps/dragon-ball-z-infinite-world) v1.1, de aynthor-recomps: o conversor
  (`DBZ Converter.exe`, com o código-fonte lá) e o port em que este se baseia.
- Demais componentes e licenças: [THIRD_PARTY.md](Conversor/kit/src/THIRD_PARTY.md).

Projeto de fãs, sem ligação com os donos de Dragon Ball ou do jogo, e sem fins lucrativos.

**English:** Windows launcher that recompiles your own copy of the game (USA `.iso`) and adds a native ONLINE menu. No
game files are included. Get the `.zip` from Releases, put your `.iso` in `ISO`, run `Iniciar.exe`.
