# Modo ONLINE: como funciona

Tudo é código nativo compilado no executável. Não há overlay nem janela auxiliar. O servidor de salas é opcional.

## Peças

| Arquivo (`Conversor/kit/src`) | Papel |
|---|---|
| `runtime/discord.h` | o convite do Discord e o símbolo, no canto do menu principal (desenhado por `ui.c`; sem endereço, some) |
| `runtime/online_menu.c` | 7ª linha do menu principal, painel expandido, todas as páginas do ONLINE, início e fim da partida |
| `runtime/online_gfx.[ch]`, `runtime/online_text.c` | as imagens próprias (palavras, emblemas, setas, capa), numa textura no formato do jogo, desenhadas pelos sprites dele |
| `runtime/emblems.h`, `runtime/cover.h` | os 13 emblemas e a arte que esconde o oponente; gerados por `tools/emblemas.py` e `tools/capa.py` |
| `runtime/rematch.c` | o menu depois da luta, com as duas setas |
| `runtime/secret.c` | a seleção de personagens que não mostra (nem toca) o que o outro escolhe |
| `runtime/ui.c`, `thor/ui.h`, `thor/ui_draw.h`, `thor/ui_gl.h` | as telas próprias: configurações, loja e perfil (desenhadas em CPU, postas por cima do quadro); também o mouse |
| `runtime/config.c`, `thor/config.h` | `config.txt`: opções e botões de cada controle |
| `runtime/lang.c`, `thor/lang_table.h` | os textos nos seis idiomas; a chave é o texto em inglês |
| `runtime/balance.c` | as regras que são nossas (com `burst.h` e `comp.h`): Aura Burst, vida fixa, cápsulas fora |
| `runtime/replay.[ch]` | grava e lê os replays |
| `runtime/netses.c`, `thor/netses.h` | a sessão com o servidor: conta, perfil, ranking, amigos, lobbies, chat |
| `runtime/netplay.c`, `thor/netplay.h` | conexão da partida, troca de controles, votação, espectador, queda e volta, divergência |
| `runtime/netsync.c` | deixa iguais nos dois PCs o passo de tempo e o término das leituras de disco |
| `runtime/pad.c` | entrega ao jogo os controles combinados (1P = lado 0, 2P = lado 1) |
| `runtime/tasks.c` | a cada passo: estado da luta, resumo comparado, tempo da luta única, saída da partida |
| `thor/prepare_game.py`, `builder.py` | as funções do jogo que o código acima envolve (`ONLINE_WRAPPED`, `HOOKS`) |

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
   regiões, nesses tamanhos. Em partida do servidor o progresso enviado nem é usado: os dois jogos (e quem assiste)
   põem no lugar um progresso padrão idêntico (`ux_own_all`, em `ux.c`), com todos os lutadores. Cada um recebe o
   próprio progresso de volta ao voltar ao menu principal. Na sala da rede local valem as opções de quem criou, também com todos os lutadores e mapas, só durante a partida.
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

9. Nada que pare o outro jogo sai deste: START (pausa, na luta) e SELECT (o guia de botões) são tirados dos controles
   enviados. START segurado por 3 s desiste. Na seleção, a bandeja de cápsulas do outro sai da fila de sprites, e as
   listas do Skill Edit vêm do progresso padrão (`2b81f0`) quando os dois jogos são da 1.4 em diante (o byte final do
   nome no HELLO, repassado a espectadores e replays na primeira região).

### Por que atraso e não rollback

Rollback exige salvar e restaurar o jogo inteiro várias vezes por quadro. Aqui o estado são 32 MB de memória mais as
pilhas nativas das threads, a fila da placa de vídeo e o som, que não podem ser restaurados. Então é passo a passo
(lockstep) com atraso fixo: o servidor escolhe o atraso pelo ping típico dos dois, com três passos de folga (3 a 12 passos).

### Ligação direta (UDP)

Pelo túnel, um pacote perdido segura todos os que vêm depois (TCP): medido, 35 ms no normal e picos de 200 a 370 ms, e
nesses picos a luta parava. Por isso cada controle vai por dois caminhos: pelo servidor, como sempre (ele confere tudo e
guarda para quem assiste), e direto ao outro jogador por UDP, junto com os últimos que ainda não foram confirmados. Vale
o que chegar primeiro. Os endereços se descobrem por STUN (Cloudflare e Google) e vão ao rival pela conexão da partida
(`M_PEER`, só se o servidor disser que repassa: bit 8 do GO). Roteadores que não deixam: continua só pelo servidor.
Um jogo nunca passa mais de 30 passos do que o servidor já tem, para as decisões dele chegarem a tempo.

A ligação direta usa também o IPv6, quando os dois aparelhos têm (no Switch, não): muitas operadoras dividem um IPv4 entre
várias casas, e aí por ele ela pode não abrir. O endereço vai num segundo `M_PEER`, de 18 bytes, que jogos antigos ignoram e
servidores antigos repassam. Se um dos caminhos cai na luta, o outro assume. No fim de cada partida, o registro do servidor diz em
quantos % dos passos houve ligação direta. Para testes: `IW_NET_NO_IPV4`, `IW_NET_NO_IPV6`.

O atraso do servidor vale para o caminho por ele. Se a ligação direta abre antes da luta, o dono da partida mede o ping dela e diz
o HELLO de novo com um atraso menor (metade do ping de 9 em 10 medidas, mais 12 ms; no mínimo 2 passos), se o servidor
aceitar (bit 16 do GO); o do servidor vale para quem assiste. Exemplo medido: ping 76 ms, de 6 passos para 4. Se ela não abre, ou
fecha, o jogo tenta de novo com outra porta. Os dois jogos se mantêm no mesmo passo mudando o próprio relógio em até 0,5 ms
por quadro (`g_net_nudge_us`). Com ela aberta, os controles vão ao servidor de 6 em 6, numa mensagem
só (PADS: de cada passo, um byte e, só se o controle mudou, o controle). O servidor diz que a aceita com 32 no GO e só a manda a
quem já mandou uma, mesmo vazia: a um jogo de antes, repassa os controles um a um.

O rival recebe o IP do jogador. Desliga em ONLINE > SETTINGS > DIRECT LINK (`direct=0` em online.txt). Teste em rede
simulada (17 ms por trecho, travadas de TCP): 42 a 58 passos/s sem, 59 a 60 com, mesmo perdendo 5% dos pacotes UDP.
O registro diz se abriu ("the direct way ... is open") e, no fim, quantos passos esperaram.

### Queda e volta

Quem cai tem 20 s para voltar à mesma luta (a partida espera). Não voltou: perde por abandono. Caíram os dois, ou o
servidor parou: a luta é anulada, sem punição. No menu depois da luta a queda só encerra a partida.

## Seleção de personagens escondida

Cada jogo desenha a tela inteira, mas cobre o lado do oponente com uma arte própria, não desenha o lutador dele e não
toca os sons dele, até os dois confirmarem. É só imagem e som: a simulação continua igual nos dois. Quem assiste vê os
dois lados. 

## Votação do mapa

Na tela dos mapas, cada jogador vota no seu (`runtime/stagevote.c`). Votos iguais: vai esse. Diferentes: um dos dois é sorteado, igual nos
dois jogos. Nada novo passa pela rede: os dois já têm os controles dos dois a cada passo e chegam ao mesmo resultado. Só vale quando os dois
jogos conhecem a votação; quem assiste e os replays veem a mesma.

## Regras da luta

- **As mesmas regras em toda luta online**, casual ou ranqueada (`runtime/comp.h`): as de campeonato. A mecânica é a do disco.
- **Sem L2 (Aura Burst).** Fora do online, a História tem o original e o Versus e o treino, o que estiver em Configurações
  (`runtime/burst.h`: Clássico, Novo ou Desligado). Ele é um passo da árvore de golpes do lutador (marca `0x4000`).
- **5 barras de vida** para os dois. A linha Health Bars some da seleção de personagens.
- **Sem cápsulas**: as seis de cada lutador (equipamento, itens e vida; tabela do jogo em `0x473b40`) são retiradas ao
  preparar a luta. Golpes especiais e transformações não são cápsulas dessas e continuam.
- **Sem o palco World Tournament** no voto nem no sorteio (`runtime/stagevote.c`).
- A troca é feita igual nos dois jogos e em quem assiste. As regras têm um número (`RULES` em `runtime/netplay.c`): suba-o a cada
  mudança que uma luta mostraria. Entre jogos de números diferentes valem as do disco.

## Replays

Toda partida online jogada ou assistida fica em `replays/AAAAMMDD-HHMMSS.iwr`, na pasta de dados do jogo; as 100 mais
novas são mantidas. O arquivo não é vídeo: tem o estado inicial, os controles dos dois a cada passo, os resumos do
estado e as decisões do menu (uns 30 KB por luta). Ver um replay é assistir à partida de novo, calculada pelo jogo e
conferida com os resumos. Por isso só abre na mesma versão (`NP_VERSION`), e o arquivo pode ser enviado a outra pessoa.
R1 segurado acelera; START segurado sai. Luta com menos de 5 s não é guardada.

## Menu depois da luta

Um menu só, com uma seta para cada jogador (1P azul, 2P vermelha). A janela é a do menu "Continue" do jogo; as quatro
linhas e as setas são nossas. O que cada um faz vai ao servidor (`decisao.py`), que devolve o mesmo quadro aos dois.

| Escolhas | Resultado |
|---|---|
| REMATCH + REMATCH | a luta recomeça na hora |
| CHANGE + CHANGE, ou REMATCH + CHANGE | seleção de personagens; o último personagem já vem marcado, e cada um confirma |
| LOBBY + qualquer uma, menos MAIN | os dois voltam ao lobby (sem lobby: à página ONLINE; ranqueada: ao resultado) |
| MAIN + qualquer uma | a partida acaba; quem escolheu MAIN vai ao menu principal, o outro é avisado |
| Tempo esgotado (45 s; 15 s depois que alguém confirma uma saída) | a partida acaba; nunca começa revanche sozinha |

- Confirmar trava a seta; dá para cancelar (círculo) enquanto o outro não confirmou.
- A escolha grava as duas palavras que o jogo lê ao sair da luta: o menu (`+ 0x10c4`) e o fim da luta (`gp-0x737c`). As duas apontam o mesmo destino. Revanche e troca de personagem deixam o fim da luta no caminho dos personagens. Lobby e menu principal gravam 2. Uma partida nova zera essa palavra antes da seleção.
- Cada menu tem um número próprio: pedido repetido, velho ou de outro menu é ignorado. Só existe pedido para a própria
  seta. A decisão traz o passo em que vale, então os dois jogos mudam de tela no mesmo passo.
- Ranqueada: uma única continuação por confronto (REMATCH ou CHANGE), contada pelo servidor. Cada luta tem o seu
  registro (`matches.id` é o confronto, `matches.fight` a luta). Casual: sem limite. Tudo em `config.json`, `revanche`.
- Rei do morro não usa este menu: a estação já chama o próximo da fila.
- Sala da rede local, sem servidor: o jogo de quem criou a sala aplica as mesmas regras.

## Ranqueada

- Rating Glicko-2 (escondido) e RP (visível), só no servidor. O jogo manda quem venceu; vale se os dois disserem o
  mesmo e o resultado for possível. Se discordarem, a luta é anulada e fica anotada.
- 5 lutas de colocação; a primeira patente começa no máximo em 3000 RP.
- Ganho de 8 a 60 RP, perda de 5 a 45, conforme a diferença de rating e o quanto o RP está longe do rating. Passar da
  linha sobe de nível ou de patente; cair abaixo dela desce.
- Abandono: derrota e mais 15 RP, com espera que cresce (2, 10, 30, 120, 720 min). Os mesmos dois no mesmo dia: valor
  inteiro em 3 lutas, metade até a 5ª, depois nada. Dois jogadores do mesmo endereço não se enfrentam em ranqueada.
- Temporada de 60 dias. Na virada fica o histórico, os títulos são dados e RP e rating são parcialmente mantidos (60%).

| Patente | RP dos níveis III, II, I |
|---|---|
| RECRUTA DA TERRA | 0, 200, 400 |
| DISCIPULO DO MESTRE KAME | 600, 800, 1000 |
| GUERREIRO Z | 1200, 1400, 1600 |
| ELITE SAIYAJIN | 1800, 2000, 2200 |
| SUPER SAIYAJIN | 2400, 2600, 2800 |
| SUPER SAIYAJIN 2 | 3000, 3200, 3400 |
| SUPER SAIYAJIN 3 | 3600, 3800, 4000 |
| SUPER SAIYAJIN GOD | 4200, 4450, 4700 |
| SUPER SAIYAJIN BLUE | 5000, 5300, 5650 |
| INSTINTO SUPERIOR | 6000, 6400, 6800 |
| DEUS DA DESTRUICAO | 7200, 7600, 8050 |
| ANJO | 8500, 9000, 9500 |
| LENDARIO GUERREIRO | 10000, 11000, 12000 |

## Lobbies e espectadores

Lobbies públicos ou privados (por código), com até 16 pessoas e 5 estações. Estação: duelo, ranqueada ou rei do morro.
Há desafios, convites, amigos, bloqueio e chat (80 letras, com limite de ritmo). Lutas de lobby em duelo e rei do
morro não mexem no RP. Assistir é um terceiro jogo que recebe os controles dos dois e calcula a mesma luta, com o
resumo comparado; em ranqueada, com 30 s de atraso. Lobby vazio some; quem cai do lobby tem 60 s para voltar.

## Servidor

`Servidor/` usa só a biblioteca padrão do Python (3.9+), uma porta (TCP 7780, com WebSocket na mesma).

| Arquivo | Papel |
|---|---|
| `salas.py` | conexões, salas, busca de oponente, partidas em andamento (é o que se roda) |
| `sessao.py`, `lobby.py` | comandos do menu; lobbies, estações, desafios e chat |
| `partida.py`, `decisao.py` | a partida (repasse, resultado, queda, espectadores); o menu depois da luta |
| `banco.py`, `ranque.py` | SQLite em `dados/online.db`; rating, RP e patentes |
| `rede.py`, `legado.py` | WebSocket e leitura; a versão 1.0 do jogo continua jogando |
| `loja.py` | Zeni, presente diário, objetivos, loja (a conta de cada moeda fica em `ledger`) |
| `comandos.py` | os botões que cada lado apertou em cada luta, e o castigo de quem trapaceia |
| `esferas.py`, `robo.py` | os prêmios que vêm do bot do Discord: a chave das 7 esferas e o que o dono solta nos canais |
| `controle.py`, `correio.py` | o que o dono muda com o servidor ligado; as cartas entre o dono e os jogadores |
| `painel.py` | os pedidos do app do dono |
| `avisos.py` | as denúncias e os avisos que o app busca com ele fechado |
| `versao.py` | a versão publicada, lida do GitHub a cada 10 minutos, e quem ainda pode jogar online |
| `config.json` | todos os limites e regras; `moedas` e `loja` (itens: `id`, `cat`, `nome`, `preco`, e `de`/`ate` opcionais) |
| `admin.py` | ver conta, avisos, banir, liberar, senha nova, encerrar temporada, restaurar uma cópia |
| `teste_salas.py`, `carga.py`, `cliente.py` | testes, carga e o cliente simulado deles |

- O endereço fica em `server=` no `online.txt` da pasta do jogo (o launcher edita): `host:porta`, ou `wss://host`.
  Sem a linha, vale `NP_SERVER` (`thor/netplay.h`). Vazio: só a rede local.
- `IW_NET_NO_LAN=1` ignora a rede local, para testar só o servidor.

### Contas

Antes do menu principal o jogo pede LOG IN, CREATE ACCOUNT ou PLAY OFFLINE. Depois de entrar uma vez, aquele PC lembra.

- O nome é a conta: único, e o mesmo que os outros veem (troca uma vez por dia em PLAYER PROFILE). Senha de 4 a 24
  caracteres. Conta, patente, RP, histórico e amigos ficam só no servidor (SQLite, no celular).
- A senha nunca é gravada: o servidor guarda um scrypt com sal. Ao entrar, o PC recebe uma chave própria; o servidor
  guarda só o SHA-256 dela, e o PC a guarda em `online-id.txt` cifrada pelo Windows (DPAPI): o arquivo não serve em
  outro PC. Até 5 aparelhos; chave sem uso por 120 dias vence.
- Trocar a senha (PLAYER PROFILE, PASSWORD) tira a conta dos outros aparelhos. LOG OUT apaga a chave nos dois lados.
- Dez senhas erradas por endereço ou vinte por conta em 15 min: espera. Cinco contas novas por endereço por hora.
- Não há e-mail: senha esquecida só o dono do servidor troca (`admin.py senha NOME`).
- Contas da versão anterior (sem senha) continuam no PC delas; crie a senha em PLAYER PROFILE, PASSWORD, com OLD vazio.
- Protocolo 6: `REG 6 NOME|SENHA`, `LOGIN 6 NOME|SENHA` (respondem `ID id chave` e `WELCOME`), `HELLO 6 ID CHAVE`;
  na sessão, `PASSWD velha|nova` e `LOGOUT`.

### Contra trapaça

| Tentativa | O que acontece |
|---|---|
| Mudar RP, patente ou vitórias no PC | não existem no PC: só no banco do servidor |
| Save modificado, tudo no máximo, golpes trocados | o save não entra na luta: os dois usam o progresso padrão |
| Mudar vida, dano ou velocidade na memória | a luta sai diferente da do outro: anulada e anotada |
| Dizer que venceu sem vencer | os dois jogos precisam dizer o mesmo: anulada e anotada |
| Divergir de propósito para não perder | quem tem mais disputas com rivais diferentes perde 20 RP; na 3ª em 7 dias, 24 h sem ranqueada |
| Fechar o jogo ou puxar o cabo para não perder | 20 s para voltar; depois, derrota, mais 15 RP e espera |
| Ficar conectado sem mandar os controles | 20 s; depois, como abandono |
| Fugir do rival antes da luta | 2 por dia sem custo; depois, espera que cresce |
| Travar na seleção de personagens | 180 s em ranqueada |
| Perder de propósito para um amigo | mesmo par vale inteiro em 3 lutas por dia, metade até a 5ª, depois nada; mesmo endereço não se enfrenta |
| Adivinhar senha, usar conta alheia | limite de erros; chaves por aparelho |
| Botão proibido (L2), controle turbo, macro ou jogo alterado | lido dos controles, em toda luta online: um aviso, depois 30 minutos banido, o dobro a cada vez (até 30 dias) |

A leitura (`comandos.py`) conta uma luta como trapaça quando há 3 usos de um botão proibido; o mesmo botão 40 vezes
seguidas a mais de 20 por segundo; a mesma sequência de 12 toques, no quadro exato, 5 vezes; SELECT, que o jogo certo
nunca envia; ou os dois jogos divergindo logo depois de só um lado usar um botão proibido. O dono escolhe os botões, se
a luta continua, é anulada ou dá derrota, e os dias. O que cada um apertou fica guardado por 30 dias.

Não dá para impedir: alguém que altere o executável para ver a escolha do oponente na própria memória (os dois jogos
precisam saber as duas escolhas), robôs que imitam o ritmo de uma pessoa e dois jogadores combinados acima do limite. O save
offline fica no PC de cada um e pode ser mexido; só muda o jogo offline dele.

### Hospedar num VPS (Linux)

1. Copie os `.py` e o `config.json` para `/opt/iw` e crie um usuário sem privilégios, dono da pasta.
2. `/etc/systemd/system/iw.service`: `[Service]` com `User=iw`, `WorkingDirectory=/opt/iw`,
   `ExecStart=/usr/bin/python3 -u salas.py --port 7780`, `Restart=always`; `[Install]` com `WantedBy=multi-user.target`.
3. `systemctl enable --now iw` e libere a TCP 7780 no firewall.
4. Para cifrar, ponha um proxy HTTPS na frente (Caddy: `seu.dominio { reverse_proxy localhost:7780 }`) e use
   `wss://seu.dominio` no launcher.
5. Cópia de segurança: `sqlite3 dados/online.db ".backup copia.db"`.
   O app do dono leva uma cópia por dia para o celular dele. Para usar uma, com o servidor desligado: `python admin.py restaurar ARQUIVO.db.gz`.

**Denúncias.** `REPORT n ID` (n: 0 trapaça, 1 foge das lutas, 2 ofensas, 3 nome, 4 outro) → `OK REPORT`, `NO REPORTED` (a mesma pessoa, no mesmo dia) ou `NO REPORTS` (5 por dia).
Vão junto a última luta dos dois em 24 horas e o que a pessoa acabou de escrever no lobby. No chat vale `DENUNCIAR NOME MOTIVO`.

No celular Android (Termux): `Servidor/LEIA-ME.txt`.

## Testes

- `python Servidor/teste_salas.py`: 75 testes do servidor (clientes simulados). `python Servidor/carga.py`: carga.
- Com dois e três jogos reais no mesmo PC: ranqueada, revanche única, sala, lobby, rei do morro, chat e desafio,
  espectador com o estado conferido a cada 60 passos, queda durante a luta e durante o menu, desistência, rede local,
  saves diferentes e uma luta inteira pelo servidor do celular via internet.
- Ainda não feito: dois PCs em casas diferentes, e as lutas reais foram com roteiros (não com uma luta disputada longa).

## Limites conhecidos

- Com o servidor fora do ar: pela internet, quem cria a sala precisa redirecionar a TCP 7777 ou usar VPN.
- O atraso dos controles é fixo durante a partida (escolhido antes dela). Com ping acima de ~2 x delay x 16 ms, o jogo engasga esperando.
- Só `wss://` é cifrado: num servidor em `host:porta`, a senha passa aberta pela rede. Pela rede local, qualquer um com o endereço e a porta entra na sala sem senha.
- Os resultados vêm dos jogos dos dois: dois jogadores combinados podem mentir juntos (há limite por dia e avisos).
- O túnel grátis (ngrok) tem 1 GB de saída por mês: cada luta gasta uns 2 MB por hora entre dois jogos da 1.6.1 (conta de simulação), e uns
  8 com jogos de antes.
- O chat e os nomes só têm letras sem acento.
- Os dois precisam da mesma versão compilada.

## Diagnóstico

Variáveis de ambiente: `IW_NET_TRACE=arquivo` grava um resumo da memória por passo (compare os dos dois PCs);
`IW_NET_DUMP=passo,passo` grava a memória inteira nesses passos; `IW_NET_BLOCKS=arquivo` grava um resumo por bloco; `IW_DATA=pasta` separa os dados de duas cópias
rodando no mesmo PC.

## Skins e auras (loja)

`runtime/skins.c` troca a cor das roupas na textura já decodificada, reconhecida pelo hash do envio. `runtime/skins3d.c`
acrescenta peças 3D (`runtime/suit.h`): no caminho das palavras VIF, esconde as tiras do cabelo (`k_mesh`, por hash) e põe as
do capacete e do traje depois das da camisa, nos ossos daquele quadro. Os programas do próprio jogo desenham tudo, com
sombreado, contorno e sombra. É só desenho; a luta e a sincronia não mudam.

- Skins (`runtime/skins.h`), só na primeira roupa: 1 preto e dourado, 4 Goku e 5 Piccolo na autoescola (`casual.h`), 6 Trunks
  raposa do deserto (`fox.h`), 7 Kuririn monge, 8 Goku nômade, 9 Goku jaqueta do sol, 10 Vegeta casaco real (`robes.h`).
- Pacotes, para os 42 lutadores e com um visual em cada forma: 2 astronauta, 3 demônio, 11 deserto, 12 cyberpunk, 13 druida, 15 Natal. As cores de
  cada um estão em `packs_paint.h` (uma linha por lutador e forma; a que falta herda a anterior, mais forte), as peças em
  `demons.h` e `packs.h` (as comuns), `space.h`, `desert.h`, `cyber.h`, `druid.h` e `fiends.h` (uma função por lutador). As peças são
  escritas nas medidas do Goku e ajustadas ao corpo de cada um por `demon_size()`. `roster.h` e `roster_cloth.h` (medidas dos
  corpos, o que é pele, camisa, calça em cada textura) são gerados dos modelos do disco.
- Natal (`natal.h`, cores em `natal_paint.h` e `looks_natal.h`): roupa inteira própria. `natal_mesh.h` diz que malhas do lutador somem
  por baixo dela e que peças soltas (cabelo, ombreiras, capa) não se desenham ou entram no gorro. As soltas só aparecem no jogo, nunca na prévia.
- O número da skin tem 4 bits no protocolo: até 15.
- Loja: a aba Skins tem uma sub-aba por lutador (`k_whose` em `ui.c`), dez por página, e a prévia mostra as formas dele.
- Auras: a chama do próprio jogo em outras cores (`aura_tasks` em `tasks.c`; cores em `k_aura`, `skins.h`: a da borda e a do meio), por isso
  aparece e some com ela. `runtime/gpu/aura.h` só desenha os raiozinhos de algumas; `thor/ui_items.h` faz a chama da vitrine da loja.
- Cada conta tem o que comprou e o que veste no servidor (`owned`, `worn`); a partida leva as duas escolhas nas marcas
  da luta (`GO`), então o adversário vê o mesmo. A luta com marcas diferentes continua igual nos dois lados.
- Preços em `Servidor/config.json` (`loja`); mais caro quanto mais detalhado.

## Versão e atualização

Há dois números. O do protocolo (`NP_VERSION` em `runtime/netplay.c`, `PROTO` em `Servidor/salas.py` e em `launcher.py`) só muda quando os
dois lados deixam de se entender. O da versão (`VERSION` em `launcher.py`, `GAME_VERSION` em `thor/netplay.h`, sempre iguais) muda a cada
lançamento.

- O servidor vê a versão publicada no GitHub (`versao.py`) e guarda a última que soube. Sem internet ele não bloqueia ninguém a mais.
- O jogo diz a sua ao entrar: `HELLO 6:1.7 ID CHAVE`. Quem não diz é de até a 1.6.1.
- `LATEST`, sem conta, responde `LATEST 1.8 1` (1: só essa joga online).
- Com uma versão mais nova publicada, a antiga ouve `ERR VERSION`: não entra em fila, sala, lobby nem plateia. Quem está numa luta termina,
  e o save da conta continua sendo lido e gravado.
- O launcher baixa o `.exe` novo do GitHub, confere o SHA-256 que o GitHub informa e troca a pasta; se algo falhar, volta ao que era. No
  Android, o instalador faz o mesmo com o `.apk` e refaz o jogo (`android/java/.../Update.java`).
- No jogo, a tela "Nova versão disponível" abre no menu principal uma vez e sempre que se escolhe ONLINE. O launcher mostra uma faixa, e o do
  Android, um botão.
- O dono pode desligar a exigência no app: Ajustes do jogo, "Só a versão mais nova joga online" (`versao.exigir` no `config.json`).
- Contra um servidor de antes da 1.7, o jogo repete a entrada só com o número do protocolo.

## Quem joga: conta ou offline

Na tela do Mestre Kame (antes de New Game / Load Game) o próprio menu do jogo mostra Entrar, Criar Conta e Jogar Offline
(`runtime/who.c`). As linhas do jogo saem da fila de desenho e as nossas entram com a letra no estilo delas (`OT_KAME`).

- **Jogar Offline**: o cartão de memória deste computador (`mc0`), New Game / Load Game como sempre, e sem ONLINE no menu principal.
- **Entrar / Criar Conta**: o cartão da conta fica no servidor (`saves` no banco; comandos `SAVEGET` e `SAVEPUT`, só os três
  arquivos do jogo, tudo ou nada, um envio a cada 3 s por conta). Fica só na memória do jogo, nunca no disco: é baixado ao
  entrar, o jogo lê e grava nele ali (`runtime/mc.c` com `runtime/cloud.c`), e ele volta ao servidor pouco depois de cada
  gravação e quando o jogo fecha. Na primeira vez, uma conta sem save recebe uma cópia do deste computador.
  Jogar com conta precisa de internet; se o jogo for fechado à força, o último segundo antes do envio pode se perder.
  Depois de entrar, o jogo carrega esse save sozinho e vai direto ao menu principal. Tudo liberado é só no ONLINE: História e Versus seguem o progresso de cada um.
- O que o jogo manda nunca muda conta, moedas, ranque ou itens: só o cartão da própria conta.

## Códigos de presente

Na loja, aba Recompensas: "Resgatar código". Quem cria é o dono do servidor, no celular servidor:

    python admin.py codigo ASTRONAUT 50               (um item da loja; 50 contas podem usar; vale 30 dias)
    python admin.py codigo 1000 1 --dias 7            (1000 Zeni para uma conta, por 7 dias)
    python admin.py codigo DIVINE 100 --texto GOKU2026 (um código escolhido, de 6 a 20 letras e números)
    python admin.py codigos                           (os criados e quantos já usaram)

O código aparece só na hora: o banco guarda o resumo SHA-256, não o texto. Cada conta usa um código uma vez; cinco erros
seguidos e a conta espera. Um item com `"so_codigo": true` no `config.json` não aparece na loja nem se compra: só por código
(quem já tem continua vendo e vestindo).

## Mouse

`runtime/pointer.c` transforma o mouse em apertos de botão para qualquer tela do jogo (menus, rodas de lutadores, mapa,
missões, pausa, opções, cartão de memória) e nunca escreve na memória do jogo: é só um controle a mais, então não muda a
sincronia. Clique do meio = próxima roupa. O cursor (`thor/cursor.h`) é uma seta de aço com borda dourada e brilho de ki.
No celular o toque faz o mesmo. Para testes: `point X Y` e `click X Y` em `IW_PAD_CMD`.

## Celular (Android)

Saem dois pacotes: o do PC vai sem `Conversor/kit/android`, o do Android sem `Conversor/kit/win` nem `Servidor`, e o launcher
se adapta ao que encontra (`FAZ_APK`, `SO_APK`). Com as duas pastas, como aqui, faz os dois.

`builder.BuildApk` (launcher: Config > Launcher > Gerar .apk; sem janela: `--build --apk`) compila o mesmo código traduzido
para arm64 e assina `Jogo Online/Infinite World Online.apk`. O .apk leva o código do jogo: é só de quem tem o disco, nunca
se publica.

- A nossa parte vem pronta em `Conversor/kit/android` (`infinite-world.apk`: Java e manifesto; `libinfinite-world.a`: o
  runtime em C). **Mudou algo em `runtime/`, `thor/` ou `thor/android/`? Refaça-a** antes do .apk:
  `python Conversor/kit/src/thor/android/android_kit.py r8.jar "C:/Program Files/Java/jdk-27"`. Não precisa de NDK nem SDK:
  os cabeçalhos são os da musl do zig mais `thor/android/include`, e o Java compila com as declarações de `stubs.txt`.
  O R8 vem de dl.google.com/dl/android/maven2/com/android/tools/r8/8.7.18.
- O launcher do celular é `Home.java` (páginas) com as peças de `Look.java`. Opção nova do jogo: mais uma linha em
  `Options.ALL`; do app: mais um `row()` na página. `Editor.java` move, aumenta e esconde botões, no launcher ou por cima
  do jogo; as posições ficam nas preferências, medidas em alturas da tela a partir do lado mais próximo.
- `Pad.java` desenha e lê os botões (direcional fixo, 8 lados, os retos mais largos); `MainActivity.java` abre o disco, o
  teclado (enquanto `g_ses_typing`) e o menu do Voltar; `Net.java` faz o WebSocket com TLS e cifra a chave da conta no cofre do Android (no PC: WinHTTP e DPAPI).
- O jogo desenha na altura da tela (no máximo 1080). Um controle bluetooth ou USB também funciona.
- `Android/data/io.github.metalzinhooo.infiniteworld/files` guarda saves, replays, `log.txt` e, para testes, `env.txt`
  (linhas `IW_...=valor`).

Conferido num realme Note 50 (2024, de entrada): 60 quadros nos menus e na luta; ranqueada inteira contra o PC com o
mesmo estado final nos dois (ARM e x86 calculam igual).
