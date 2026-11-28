---
name: quinto
description: Implementa, valida, simula ou cria interfaces e bots para o modo de jogo "Quinto" (5 jogadores, baralho de 40 cartas, trunfos fixos Espadia/Basto/Mania, sistema de chamada de parceiro ou jogo solo "bater", pontuação individual a partir de 50 pontos e pote acumulado "postoroca"). Use sempre que o usuário pedir para programar, testar regras, criar lógica de servidor/cliente ou simular partidas do modo Quinto.
---

# Modo de Jogo: Quinto (5 Jogadores)

Esta skill fornece a especificação determinística completa para implementar o motor de regras (game engine), validadores de jogadas, máquina de estados e cálculo de pontuação individual do modo **Quinto**.

---

## Fluxo de Trabalho para Implementação

1. **Conformidade Estrita:** Siga rigorosamente a ordem anti-horária, a hierarquia variável das cartas (conforme o naipe de trunfo escolhido) e as regras de chamada de equipe descritas abaixo.
2. **Modelagem de Dados Recomendada:**
   - **Baralho (40 cartas):** Apenas `A`, `2`, `3`, `4`, `5`, `6`, `7`, `J` (Valete), `Q` (Dama), `K` (Rei) nos 4 naipes (`Espadas`, `Paus`, `Copas`, `Ouros`). *Não existem 8, 9 ou 10.*
   - **Assentos (0 a 4):** Indexados em **sentido anti-horário**.
   - **Estado da Mesa:** Deve persistir `scores` por jogador (iniciando em `50`), `dealer_index` (o **Pé**), `postoroca` (pote de pontos acumulados de empates) e `consecutive_ties`.
   - **Estado da Partida:** Deve persistir `pe_index` (quem embaralhou), `mao_index` (próximo anti-horário ao Pé, quem corta), `trump_suit` (naipe de trunfo), `is_solo_batida` (boolean), `caller_index` (quem escolheu o trunfo), `called_card` (Rei ou Espadia chamada), `teams` (equipe atacante vs. equipe defensora), `current_trick`, `captured_cards_count` (quantidade de cartas ganhas no monte por equipe) e `highest_trump_holders` (rastreio de quem detinha os trunfos mais altos na partida para desempate de resto da *postoroca*).
3. **Validações Críticas (Não Omitir):**
   - **Trunfos Fixos:** `Ás de Espadas` (**Espadia**) e `Ás de Paus` (**Basto**) pertencem **sempre** ao naipe de trunfo, independentemente do naipe escolhido.
   - **Bloqueio de Auto-Chamada:** O jogador que escolhe o trunfo **não pode** chamar uma carta que esteja em sua própria mão (nem um Rei que ele já possua, nem a Espadia no caso do Pé).
   - **Restrição da Espadia na Chamada:** O **Pé** só pode chamar a `Espadia` se `postoroca == 0`.
   - **Início de Vaza com Trunfo:** Apenas jogadores da equipe que definiu o trunfo podem abrir uma jogada (vaza) puxando trunfo, exceto se um jogador da equipe adversária possuir **exclusivamente** cartas de trunfo na mão.
   - **Isenção de Assistir Trunfo (Espadia, Mania e Basto):** Quando uma vaza é iniciada com trunfo, jogadores que possuem `Espadia`, `Mania` ou `Basto` **não são obrigados** a jogá-las, a menos que a vaza tenha sido iniciada por uma carta de trunfo de **força superior** àquela carta específica.

---

## Especificação Completa das Regras

### 1. Componentes, Jogadores e Estrutura
* **Baralho:** 40 cartas (`A, 2, 3, 4, 5, 6, 7, Q, J, K` nos 4 naipes).
* **Jogadores:** 5 jogadores individuais (`J0, J1, J2, J3, J4` em sentido anti-horário).
* **Pontuação Inicial:** Todos os jogadores começam a **Mesa** com **50 pontos**.
* **Hierarquia de Estrutura:**
  * **Jogada (Vaza):** Ciclo onde cada um dos 5 jogadores joga 1 carta da mão.
  * **Partida:** Conjunto de 8 jogadas (até esvaziar as 8 cartas de cada mão).
  * **Mesa:** Sessão contínua de partidas até a maioria dos jogadores (3 ou mais) decidir encerrar.

---

### 2. Papéis Iniciais e Distribuição
1. **Escolha do Pé:** Na 1ª partida da mesa, escolhe-se um jogador aleatório para embaralhar, nomeado **"Pé"**. *(Nas partidas seguintes, o Pé rotaciona em sentido anti-horário).*
2. **Corte (Mão):** O jogador imediatamente à direita do Pé (**sentido anti-horário**) corta o baralho e é nomeado **"Mão"**.
3. **Distribuição:** O Pé distribui as cartas de **4 em 4**, em **sentido anti-horário**, começando pela **Mão**, até que cada um dos 5 jogadores tenha **8 cartas** na mão.

---

### 3. Hierarquia e Naipe das Cartas
Não há pontuação individual por carta capturada no monte; o critério de vitória da partida é exclusivamente a **quantidade de cartas** acumuladas no monte. A força (rank) das cartas para vencer cada jogada varia conforme o **Naipe de Trunfo** definido:

#### A. Cartas Especiais de Trunfo (Sempre pertencem ao Naipe de Trunfo)
* **Espadia:** `Ás de Espadas` (sempre trunfo, mesmo se o naipe escolhido for Paus, Copas ou Ouros).
* **Basto:** `Ás de Paus` (sempre trunfo, mesmo se o naipe escolhido for Espadas, Copas ou Ouros).
* **Mania:**
  * Se o trunfo for **Espadas** ou **Paus**: a Mania é o **`2` do naipe de trunfo** (`2 de Espadas` ou `2 de Paus`).
  * Se o trunfo for **Copas** ou **Ouros**: a Mania é o **`7` do naipe de trunfo** (`7 de Copas` ou `7 de Ouros`).

#### B. Sequência de Força (Do Maior para o Menor)

| Contexto | Ordem de Força (Mais forte $\rightarrow$ Mais fraca) | Observações |
| :--- | :--- | :--- |
| **Trunfo = Espadas ou Paus** | `Espadia` > `Mania (2)` > `Basto` > `K` > `J` > `Q` > `7` > `6` > `5` > `4` > `3` | Total de 11 cartas de trunfo no baralho. |
| **Trunfo = Copas ou Ouros** | `Espadia` > `Mania (7)` > `Basto` > `A (trunfo)` > `K` > `J` > `Q` > `6` > `5` > `4` > `3` > `2` | Total de 12 cartas de trunfo no baralho. O `A` do trunfo é o 4º trunfo. |
| **Naipes Não-Trunfo** | `K` > `J` > `Q` > `7` > `6` > `5` > `4` > `3` > `2` > `A` | Para **Espadas** e **Paus**, o `A` não existe neste naipe (é sempre trunfo). Para **Copas** e **Ouros**, o `A` é a carta mais fraca. |

---

### 4. Fase de Preparação (Definição de Trunfo e Equipes)
Com as 8 cartas em mãos e antes da 1ª jogada, ocorre a fase de preparação em **sentido anti-horário**, iniciando pela **Mão**:

#### Etapa 1: Decisão de "Bater" (Jogo Solo 1 vs 4)
1. Em sentido anti-horário, começando pela **Mão** até o **Pé**, cada jogador decide se quer **"Bater"**.
2. Se um jogador optar por **Bater**:
   * Interrompe-se imediatamente a consulta aos demais.
   * Este jogador escolhe livremente o **naipe de trunfo** e jogará **sozinho (Equipe Atacante = 1 jogador)** contra os outros 4 jogadores **(Equipe Defensora = 4 jogadores)**.
   * Este jogador **iniciará a 1ª jogada** da partida, sendo **obrigado a jogar uma carta de trunfo** na saída.
3. Se ninguém optar por bater, avança-se para a Etapa 2.

#### Etapa 2: Escolha do Trunfo e Chamada de Parceiro (2 vs 3)
1. Em sentido anti-horário, começando pela **Mão**, cada jogador decide se deseja **escolher o trunfo** ou passar a vez.
2. **Obrigatoriedade do Pé:** Se os 4 primeiros jogadores passarem, o **Pé é obrigado** a escolher o trunfo.
3. **Regras de Chamada (Formação das Equipes):**
   * **Se quem escolheu NÃO for o Pé:**
     * Escolhe o naipe de trunfo.
     * Deve escolher uma carta de **Rei (`K`)** que **não seja do naipe de trunfo** e que **não esteja na sua própria mão**.
   * **Se quem escolheu FOR o Pé:**
     * Escolhe o naipe de trunfo.
     * Pode escolher uma carta de **Rei (`K`)** que não seja do naipe de trunfo (e não esteja na sua mão) **OU** escolher a carta **Espadia** (desde que não esteja na sua mão e **não haja pontos na `postoroca`**).
4. **Definição Oculta/Revelada das Equipes:**
   * O jogador que possuir a carta chamada (`Rei` específico ou `Espadia`) será o parceiro oculto de quem escolheu o trunfo (**Equipe Atacante = 2 jogadores**).
   * Os outros 3 jogadores formam a **Equipe Defensora (3 jogadores)**.
   * **Início da Partida:** Neste caso (sem batida), quem inicia a 1ª jogada é sempre a **Mão**.

---

### 5. Dinâmica das Jogadas (Vazas)
1. **Abertura da Jogada (`lead_suit`):**
   * Na 1ª jogada: inicia o jogador que **bateu** (obrigado a sair com trunfo) ou a **Mão** (caso não tenha havido batida).
   * Nas jogadas 2 a 8: inicia o jogador que venceu a jogada anterior.
   * **Restrição para puxar Trunfo:** Apenas jogadores da **Equipe Atacante** (quem bateu ou quem escolheu o trunfo + seu parceiro chamado) podem iniciar uma jogada com carta do naipe de trunfo. Jogadores da **Equipe Defensora** só podem abrir uma jogada com trunfo se tiverem **apenas cartas de trunfo** na mão.
   * *Nota:* Lembre-se que `Espadia`, `Basto` e `Mania` são cartas do naipe de trunfo; portanto, se jogadas primeiro, definem que o `lead_suit` da vaza é **Trunfo**.
2. **Seguir o Naipe (Follow-Suit) e Exceção dos Trunfos Maiores:**
   * Os demais jogadores (em sentido anti-horário) devem jogar uma carta do mesmo naipe da carta inicial (`lead_suit`). Se não tiverem cartas desse naipe, podem jogar qualquer carta.
   * **Regra Especial (`Espadia`, `Mania` e `Basto`):** Quando a jogada é iniciada com **Trunfo**, o jogador que possui `Espadia`, `Mania` ou `Basto` **não é obrigado** a jogá-las, **a menos** que a carta que iniciou a jogada seja um trunfo de **força superior** à sua:
     * `Espadia`: nunca é obrigada a ser jogada (nenhuma carta é maior que ela).
     * `Mania`: só é obrigada a ser jogada se a vaza foi aberta com `Espadia` (e o jogador não tiver outro trunfo comum para jogar).
     * `Basto`: só é obrigada a ser jogada se a vaza foi aberta com `Espadia` ou `Mania` (e o jogador não tiver outro trunfo comum para jogar).
     * *(O jogador pode, opcionalmente, jogar Espadia, Mania ou Basto a qualquer momento em que seguir trunfo ou cortar outro naipe).*
3. **Vencedor da Jogada:**
   * Se houver uma ou mais cartas de **Trunfo** na vaza: vence quem jogou o trunfo de maior força.
   * Caso contrário: vence quem jogou a carta de maior força do `lead_suit`.
   * As 5 cartas da vaza vão para o monte da equipe vencedora (apenas membros da própria equipe podem consultar o monte).

---

### 6. Encerramento da Partida e Pontuação
Ao final das 8 jogadas (40 cartas jogadas), conta-se o **número de cartas** no monte de cada equipe:
* **Vitória:** Equipe com maior quantidade de cartas no monte (ex: 21 a 19).
* **Empate:** Ambas as equipes terminam com exatamente **20 cartas** no monte.
* **Capote / Lavada (0 cartas):** Ocorre quando a equipe perdedora termina a partida com **0 cartas** no monte (a vencedora capturou todas as 40 cartas).

#### Tabela de Transferência de Pontos

| Cenário da Partida | Resultado | Equipe Atacante (Fez o Trunfo) | Equipe Defensora (Adversários) |
| :--- | :--- | :--- | :--- |
| **Com Batida (1 vs 4)** | **Atacante Vence** (normal) | **+20 pontos** | **-5 pontos** cada (4 jog.) |
| **Com Batida (1 vs 4)** | **Atacante Vence** (adversários com 0 cartas) | **+24 pontos** | **-6 pontos** cada (4 jog.) |
| **Com Batida (1 vs 4)** | **Atacante Perde** (normal) | **-20 pontos** | **+5 pontos** cada (4 jog.) |
| **Com Batida (1 vs 4)** | **Atacante Perde** (atacante com 0 cartas) | **-24 pontos** | **+6 pontos** cada (4 jog.) |
| **Sem Batida (2 vs 3)** | **Atacante Vence** (normal) | Quem escolheu trunfo: **+5 pts**<br>Parceiro chamado: **+4 pts** | **-3 pontos** cada (3 jog.) |
| **Sem Batida (2 vs 3)** | **Atacante Vence** (defensores com 0 cartas) | Quem escolheu trunfo: **+9 pts**<br>Parceiro chamado: **+9 pts** | **-6 pontos** cada (3 jog.) |
| **Sem Batida (2 vs 3)** | **Atacante Perde** (normal) | Quem escolheu trunfo: **-5 pts**<br>Parceiro chamado: **-4 pts** | **+3 pontos** cada (3 jog.) |
| **Sem Batida (2 vs 3)** | **Atacante Perde** (atacantes com 0 cartas) | Quem escolheu trunfo: **-9 pts**<br>Parceiro chamado: **-9 pts** | **+6 pontos** cada (3 jog.) |

---

### 7. Regras de Empate e "Postoroca"
1. **Penalidade de Empate (20 x 20 cartas):**
   * A **Equipe Atacante** (que fez o trunfo) perde **10 pontos**, divididos igualmente entre seus integrantes:
     * *Sem batida (2 jogadores):* **-5 pontos** para cada um dos 2 jogadores da equipe atacante.
     * *Com batida (1 jogador):* **-10 pontos** para o jogador que bateu.
   * Os **10 pontos retirados** são adicionados ao pote acumulado chamado **`postoroca`**.
   * Em caso de empates consecutivos, os novos 10 pontos somam-se ao saldo já existente na `postoroca`.
2. **Distribuição da `Postoroca` na Próxima Vitória:**
   * Quando houver um vencedor em uma partida subsequente, o valor total da `postoroca` é dividido igualmente entre **todos os jogadores que ganharam pontos** naquela partida (os vencedores).
   * **Regra do Resto (Divisão Não Exata):** Se o total da `postoroca` não for divisível exatamente pelo número de jogadores vencedores (ex: 10 pontos divididos entre 3 vencedores = 3 pontos para cada e sobra `1 ponto` de resto), os pontos de resto (1 ponto por jogador, em ordem decrescente de importância do trunfo) são entregues aos jogadores que possuíam na partida as **cartas de trunfo de maior importância** (ex: quem detinha a `Espadia`; se houver 2 pontos de resto, para quem detinha `Espadia` e quem detinha `Mania`, e assim por diante).
   * Após a distribuição, a `postoroca` é zerada (`0`).

---

### 8. Fim da Mesa
* Quando a maioria dos jogadores (3, 4 ou 5 jogadores) decidir encerrar a Mesa ao término de uma partida, vence a Mesa o jogador que possuir o **maior saldo individual de pontos**.
