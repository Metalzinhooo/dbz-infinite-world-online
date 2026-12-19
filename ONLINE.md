# Modo ONLINE: como funciona

Tudo é código nativo compilado no executável. Não há overlay nem janela auxiliar. O servidor de salas é opcional.

## Peças

| Arquivo (`Conversor/kit/src`) | Papel |
|---|---|
| `runtime/online_menu.c` | 7ª linha do menu principal, painel expandido, páginas do ONLINE, início e fim da partida |
| `runtime/online_text.c` | desenha as palavras (contorno, cores e degradê do jogo) numa textura no formato AMT do próprio jogo |
| `runtime/netplay.c`, `thor/netplay.h` | salas, conexão, troca de controles passo a passo, detecção de queda e de divergência |
| `runtime/netsync.c` | deixa iguais nos dois PCs o passo de tempo e o término das leituras de disco |
| `runtime/pad.c` | entrega ao jogo os controles combinados (1P = quem criou a sala, 2P = quem entrou) |
| `thor/prepare_game.py` | `ONLINE_WRAPPED`: as funções do jogo que o código acima envolve |

## Menu

As funções originais continuam rodando; o código novo só as envolve (`__wrap_F_x` chama `__real_F_x`):

- `F_002c58a0` (entrada) e `F_002c5800` (desenho) do menu principal, `F_002c64f0` (criação).
- As seis linhas originais ficam como estavam, inclusive `??????`. As linhas passam de 40 para 38 de distância e o
  painel cresce 25, em três fatias, para os cantos não deformarem.
- As palavras novas entram na fila de sprites do jogo, então recebem o mesmo brilho, realce e transições.

## Partida

1. Um TCP (porta 7777) liga os dois jogos. Salas na rede local são achadas por UDP 7776.
2. Os dois param no mesmo ponto do menu. Quem criou a sala envia o que precisa ser igual: progresso e opções
   (`0x5c0c90`, 0x4070 bytes), os dois geradores aleatórios e o estado dos controles. O convidado só aceita essas
   regiões, nesses tamanhos, e recebe o próprio progresso de volta ao voltar ao menu principal.
3. Os dois abrem a tela 6 (DRAGON DUEL) com argumento 1: seleção de personagens, 1P VS 2P, sem escolher modo.
4. A cada passo (60 por segundo) cada jogo envia seus botões e espera os do outro. O que se aperta vale `delay`
   passos depois (3 por padrão, 50 ms; quem cria a sala decide, de 1 a 8).
5. Só os controles trafegam. Posição, golpes, colisão, vida e tempo são calculados igualmente pelos dois jogos.
6. A cada 60 passos o estado dos lutadores é resumido e comparado. Se divergir, a partida termina com aviso, em vez
   de seguir com duas lutas diferentes.
7. Silêncio de 8 s ou conexão fechada: a partida termina, a luta pausa (START), o controle 2 continua "ligado" e parado
   (senão o jogo esperaria por ele para sempre) e o menu ONLINE diz o motivo.
8. Durante a partida o modo de 60 quadros intermediários fica desligado: a câmera é atualizada nas tarefas de desenho,
   e desenhar em ritmos diferentes separaria as duas lutas.

## Servidor de salas (opcional)

`Servidor/salas.py` (só a biblioteca padrão do Python, TCP 7780) guarda a lista de salas e liga os dois jogadores. Os
dois se conectam a ele, então ninguém abre porta no próprio roteador; depois ele só repassa os bytes da mesma conversa
de uma conexão direta. O protocolo está no início do arquivo; os testes em `Servidor/teste_salas.py`.

- O endereço fica em `server=` no `online.txt` da pasta do jogo: `host:porta`, ou `wss://host` para passar por HTTPS.
  Sem a linha, vale `NP_SERVER` (`thor/netplay.h`), o servidor no celular. Vazio: só a rede local.
- `wss://` leva os mesmos bytes dentro de um WebSocket, feito pelo próprio Windows (WinHTTP). É o que permite usar o
  túnel grátis do ngrok, que sem cartão só aceita HTTPS. Limites do plano: 1 GB e 20.000 pedidos por mês.
- Pelo servidor, o atraso é de no mínimo 5 passos (`NET_DELAY`).
- CREATE ROOM abre a sala nos dois lugares; vale quem chegar primeiro. FIND MATCH junta as duas listas (até 32 salas,
  com rolagem); sala que aparece nas duas usa o caminho direto.
- `IW_NET_NO_LAN=1` ignora a rede local, para testar só o servidor.
- `Servidor/celular/`: instalação num Android com Termux. `servico novo NOME "COMANDO"` cria outros servidores lá.

## Limites conhecidos

- Com o servidor fora do ar: pela internet, quem cria a sala precisa redirecionar a TCP 7777 ou usar VPN.
- O servidor não tem senha: quem souber o endereço dele vê e entra nas salas.
- O atraso dos controles é fixo durante a partida. Com ping acima de ~2 x delay x 16 ms, o jogo engasga esperando.
- O tráfego não é cifrado nem autenticado: qualquer um com o endereço e a porta pode entrar na sala aberta.
- Os dois precisam da mesma versão compilada.

## Diagnóstico

Variáveis de ambiente: `IW_NET_TRACE=arquivo` grava um resumo da memória por passo (compare os dos dois PCs);
`IW_NET_DUMP=passo,passo` grava a memória inteira nesses passos; `IW_NET_BLOCKS=arquivo` grava um resumo por bloco; `IW_DATA=pasta` separa os dados de duas cópias
rodando no mesmo PC.
