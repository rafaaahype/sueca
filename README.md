# Sueca Vieira

Jogo de quatro lugares em duplas ou seis lugares em dois trios, com mesa em Raylib e as regras regionais descritas na skill do projeto.

## Compilar e executar

O projeto usa C++17, Raylib, GNU Make e `pkg-config`. Com essas dependências instaladas e o Raylib visível em `pkg-config --modversion raylib`, execute na raiz do projeto:

```sh
make
./build/sueca
make test
```

No Windows, use o terminal MSYS2 com GCC, Make, pkg-config e Raylib no mesmo ambiente. Execute `./build/sueca.exe` após compilar. Para copiar a compilação para outro computador, mantenha a pasta `assets` ao lado do executável e inclua as DLLs exigidas pelo seu build, se houver.

## Como jogar

- Digite seu nome e escolha **4 jogadores** ou **6 jogadores**. **Jogar com bots** abre a configuração de cada bot em **Fácil**, **Médio** ou **Difícil**. O anfitrião também pode escolher esses níveis para lugares vagos no lobby LAN e ajustá-los entre partidas. Os bots são sorteados de uma lista de 16 nomes a cada mesa, sem repetição entre os bots da mesma mesa.
- Na mesa de seis lugares, os trios ocupam assentos alternados. Retiram-se os quatro 2, deixando 36 cartas. A distribuição em dois giros de três cartas dá seis cartas a cada jogador. São seis vazas de seis cartas, com 120 pontos em disputa.
- Em **Jogar com pessoas**, o anfitrião seleciona o tamanho e clica em **Criar mesa LAN**. Os convidados podem escolher uma mesa na lista **Mesas na rede local** ou usar **Entrar pelo IP** com o IPv4 do anfitrião. Todos devem usar a mesma versão do jogo. No firewall do anfitrião, libere a porta **45321 TCP** para jogar e **45321 UDP** para a descoberta na rede local. Em redes e VPNs que filtram broadcast, use o IPv4 manual.
- Uma mesa em andamento exibe os lugares de bots disponíveis para reserva. O convidado espera enquanto o bot termina a partida e assume seu lugar se a mesa iniciar outra partida. O anfitrião pode expulsar convidados e remover reservas em **Gerenciar mesa**, ou expulsar diretamente pelo lobby. Se o assento já estiver em jogo, um bot assume a partida.
- Aguarde os nomes aparecerem antes de iniciar a mesa. Lugares vagos são preenchidos por bots. Um bot também assume o lugar de um convidado que desconectar durante a partida.
- O jogador do toco escolhe onde cortar e depois seleciona o trunfo. Clique em uma carta quando for sua vez. O jogo valida a obrigação de assistir ao naipe.
- No nível Fácil, o bot usa regras simples para avaliar a mão, a vaza atual e as cartas altas que já saíram. Médio e Difícil usam também os naipes que os jogadores deixaram de seguir para inferir mãos possíveis e simular o restante da partida. Difícil avalia mais cenários.
- O **Chat** fica no canto inferior esquerdo nas mesas LAN e contra bots. Clique no campo ou aperte Enter para começar a digitar. Aperte Enter para enviar. Use a roda do mouse sobre o chat para percorrer o histórico. Gabriel, Daniel e Henrique podem provocar se estiverem na equipe vencedora e dobrar os pontos da equipe perdedora ainda não for suficiente para vencê-la. A frase sobre mesa limpa só sai de um desses bots na equipe perdedora quando ela escapa da limpa com uma ou duas vazas. O bot diz **Era seco** quando é obrigado a assistir ao naipe com um sete que era sua única carta daquele naipe e um ás adversário vence a vaza.
- **Ver meu monte**, abaixo do placar, mostra as cartas capturadas pela sua equipe. Rela, limpa e ficha de quarto toco exibem um aviso animado para todos na mesa enquanto o jogo segue.
- Ao fim da partida, vote para continuar ou encerrar. A mesa exige maioria de votos para encerrar (três votos na mesa de quatro ou quatro votos na mesa de seis). Com bots, eles acompanham a decisão de encerrar quando todos os humanos votam pelo encerramento e votam para continuar quando algum humano prefere jogar mais.

## Quinto

Selecione **Quinto · 5 jogadores** no menu principal. Em **Jogar com 4 bots**, você joga sozinho com quatro lugares controlados pelo computador.

Em **Jogar online**, alguém cria a mesa e os convidados entram com o IPv4 do anfitrião. Use uma rede local, uma VPN compartilhada ou um IPv4 público com encaminhamento da porta **TCP 45322** para o computador anfitrião. Libere a porta no firewall do anfitrião. Lugares vazios e jogadores desconectados são assumidos por bots.

Cada jogador começa com 50 pontos. Depois do corte, todos têm a chance de **bater** e jogar solo. Se todos passarem, quem definir o trunfo chama um Rei de outro naipe ou, nas condições permitidas ao Pé, a Espadia. As equipes são reveladas e identificadas por cores assim que a chamada é confirmada, antes da primeira vaza. Vence a partida a equipe que captura mais cartas nas oito vazas. Os empates alimentam a **postoroca**, distribuída aos vencedores na próxima partida sem empate. Três votos encerram a mesa e o maior saldo individual determina o vencedor.

## Créditos

- As 40 faces das cartas vêm do [Vector Playing Cards](https://github.com/notpeter/Vector-Playing-Cards), baseado no baralho de domínio público de Byron Knoll. As imagens foram convertidas de SVG para PNG.
- As fontes Noto Sans e Noto Serif são distribuídas com a [licença incluída](assets/fonts/LICENSE).
