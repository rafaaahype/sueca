---
name: sueca-regional
description: Implementa, valida, simula ou cria interfaces e bots para um jogo de cartas de vazas em duplas (4 jogadores) com baralho de 40 cartas, sistema de trunfo escolhido no corte ("toco") e pontuação baseada em fichas (toco, rela e limpa). Use sempre que o usuário pedir para programar, testar regras, criar lógica de servidor/cliente ou simular partidas deste jogo de baralho específico.
---

# Jogo de Cartas em Duplas (Sistema de Toco, Rela e Limpa)

Esta skill fornece a especificação determinística completa para implementar o motor de regras (game engine), validadores de jogadas, cálculo de pontuação e fluxo de estado de uma **Mesa** e suas **Partidas**.

## Diretrizes de Implementação para o Codex

1. **Modelagem de Dados Recomendada:**
   - **Baralho (40 cartas):** Apenas `A`, `2`, `3`, `4`, `5`, `6`, `7`, `J` (Valete), `Q` (Dama), `K` (Rei) nos 4 naipes. *Nota: 8, 9 e 10 não existem neste baralho.*
   - **Assentos (0 a 3):** Indexados em **sentido anti-horário**. Equipe 0 = assentos `{0, 2}`; Equipe 1 = assentos `{1, 3}`.
   - **Estado da Mesa:** Deve persistir `dealer_index` (quem embaralha), `toco_counters` por equipe (0 a 3) e `tokens` (fichas de `toco`, `rela` e `limpa`) por equipe.
   - **Estado da Partida:** Deve persistir `trump_suit` (naipe trunfo), `trick_leader` (quem inicia a vaza), `current_trick` (cartas jogadas na rodada atual) e `captured_piles` (monte de cartas ganhas por cada equipe).
2. **Validações Críticas (Não Omitir):**
   - **Assistir ao naipe (Follow-suit):** Um jogador só pode jogar uma carta de naipe diferente do naipe puxado na vaza se não possuir nenhuma carta daquele naipe na mão.
   - **Ordem de Distribuição e Jogo:** Toda rotação de turno, corte e distribuição ocorre estritamente no **sentido anti-horário**.
   - **Prioridade de Regra no Fim da Partida:** A regra de atingir 4 contadores de toco (que passa o embaralhamento para o parceiro no sentido anti-horário) **sobrescreve** a regra padrão de rotação de embaralhamento por vitória/derrota.

---

## 1. Componentes e Configuração
* **Baralho:** 40 cartas (4 naipes × 10 valores: `A, 2, 3, 4, 5, 6, 7, Q, J, K`).
* **Jogadores:** 4 jogadores divididos em 2 equipes de 2 (`Equipe 0` e `Equipe 1`).
* **Posicionamento:** Parceiros sentam-se frente a frente.
  * Ordem anti-horária dos assentos: `J0 (Eq 0) -> J1 (Eq 1) -> J2 (Eq 0) -> J3 (Eq 1) -> J0`.
* **Hierarquia de Estrutura:**
  * **Jogada (Vaza):** Ciclo onde cada um dos 4 jogadores joga 1 carta da mão.
  * **Partida:** Conjunto de 10 jogadas (até esvaziar as mãos).
  * **Mesa:** Sessão contínua de múltiplas partidas até a maioria dos jogadores decidir encerrar.

---

## 2. Valor e Hierarquia das Cartas
A força (importância) da carta para vencer uma jogada segue a tabela abaixo (da mais forte para a mais fraca). **Atenção:** O `7` é mais forte que Rei, Valete e Dama.

| Carta | Pontos | Força (Rank) |
| :--- | :---: | :---: |
| **Ás (A)** | 11 | 10 (Mais forte) |
| **7** | 10 | 9 |
| **Rei (K)** | 4 | 8 |
| **Valete (J)** | 3 | 7 |
| **Dama (Q)** | 2 | 6 |
| **6** | 0 | 5 |
| **5** | 0 | 4 |
| **4** | 0 | 3 |
| **3** | 0 | 2 |
| **2** | 0 | 1 (Mais fraca) |

*Total de pontos no baralho: 120 pontos (30 por naipe).*

---

## 3. Início da Mesa (Sorteio do Primeiro Embaralhador)
1. Cada jogador retira 1 carta aleatória do baralho.
2. Vence quem tirar a carta de maior **Força (Rank)**.
3. **Desempate:** Se houver empate na maior força entre dois ou mais jogadores, apenas os empatados retiram novas cartas até haver um único vencedor.
4. O vencedor será o primeiro **Embaralhador (`dealer`)** da Mesa.

---

## 4. Preparação de Cada Partida
1. **Embaralhar:** O `dealer` atual embaralha as 40 cartas.
2. **Toco e Corte:** O jogador imediatamente à direita do `dealer` (**sentido anti-horário**) está no **"toco"**.
   * Este jogador corta o baralho.
   * Após cortar, este jogador **escolhe livremente um dos 4 naipes** para ser o **Trunfo (`trump_suit`)** da partida.
3. **Distribuição:** O `dealer` distribui as cartas em pacotes de **5 em 5**, no **sentido anti-horário**, começando pelo jogador que cortou (o jogador do toco).
   * Ao final de 2 rodadas de distribuição, cada jogador terá **10 cartas**.

---

## 5. Dinâmica das Jogadas (Vazas)
1. **Início:** Na 1ª jogada da partida, o jogador que cortou (toco) joga a primeira carta. Nas jogadas seguintes (2ª à 10ª), inicia o jogador que venceu a jogada anterior.
2. **Naipe da Jogada (`lead_suit`):** Definido pela primeira carta jogada na vaza.
3. **Obrigação de Seguir Naipe:** Os jogadores seguintes (em **sentido anti-horário**) devem jogar uma carta do `lead_suit`.
   * *Exceção:* Se o jogador não possuir nenhuma carta do `lead_suit` na mão, pode jogar qualquer carta (inclusive trunfo ou descarte de outro naipe).
4. **Resolução do Vencedor da Jogada:**
   * Se **houver** uma ou mais cartas do `trump_suit` na mesa: vence a equipe que jogou a carta do `trump_suit` de maior **Força (Rank)**.
   * Se **não houver** cartas do `trump_suit`: vence a equipe que jogou a carta do `lead_suit` de maior **Força (Rank)**.
   * *(Cartas de outros naipes que não sejam `trump_suit` nem `lead_suit` nunca vencem a jogada).*
5. **Monte de Cartas:** As 4 cartas da jogada vão para o monte da equipe vencedora. Apenas integrantes da própria equipe podem consultar as cartas já ganhas no seu monte durante a partida.

---

## 6. Eventos Especiais e Fichas (Pontuação da Mesa)
A pontuação global da Mesa é contabilizada em **Fichas** (divididas em categorias: *Toco*, *Rela* e *Limpa*, todas com peso igual na contagem final de fichas).

### A. Ficha de Rela (Durante a Partida)
* **Condição:** Na mesma jogada (vaza), o **Ás de Trunfo** e o **7 de Trunfo** são jogados por jogadores de **equipes adversárias**.
* **Recompensa:** A equipe que jogou o **Ás de Trunfo** ganha imediatamente **1 Ficha de Rela**.
* *Exceção:* Se o Ás de Trunfo e o 7 de Trunfo forem jogados por parceiros (mesma equipe), nenhuma ficha é atribuída.

### B. Encerramento da Partida e Vitória
Ao final das 10 jogadas, somam-se os pontos das cartas no monte de cada equipe:
* **Vitória:** Equipe com maior pontuação (ex: 61+ pontos).
* **Empate:** Ambas as equipes terminam com exatamente **60 pontos**.

### C. Ficha de Limpa (Fim da Partida)
* **Condição:** Uma equipe termina a partida com **0 pontos** no monte (note: ganhar vazas contendo apenas cartas de valor 0 como `2, 3, 4, 5, 6` ainda resulta em 0 pontos).
* **Recompensa:** A equipe adversária ganha **1 Ficha de Limpa**.

### D. Contadores e Ficha de Toco (Fim da Partida)
Avalia-se o desempenho da **equipe do jogador que estava no toco** (quem cortou e escolheu o trunfo):
* **Se a equipe do toco VENCER a partida:** Os contadores de toco dessa equipe são **zerados (`0`)**.
* **Se a partida EMPATAR (60x60):** Os contadores de toco permanecem inalterados.
* **Se a equipe do toco PERDER a partida:** A equipe do toco recebe **+1 Contador de Toco**.
  * **Gatilho de 4 Contadores:** Quando uma equipe atinge **4 Contadores de Toco**:
    1. A equipe adversária ganha **1 Ficha de Toco**.
    2. Os contadores de toco da equipe perdedora são **zerados (`0`)**.
    3. Ativa-se a **Regra Prioritária de Rotação** (ver Seção 7).

---

## 7. Rotação do Embaralhador (Próxima Partida)
Ao preparar a partida seguinte, determine o novo `dealer` seguindo esta ordem estrita de prioridade:

1. **PRIORIDADE 1 (Regra dos 4 Contadores de Toco):**
   * Se alguma equipe acabou de atingir 4 contadores de toco nesta partida, o próximo `dealer` será o **parceiro do `dealer` atual** (o próximo jogador da *mesma equipe* no sentido anti-horário, ou seja, `(dealer_atual + 2) % 4`).
2. **PRIORIDADE 2 (Regra Padrão - caso a Prioridade 1 não ocorra):**
   * **Se a equipe do `dealer` atual VENCEU ou EMPATOU:** O mesmo jogador continua como `dealer` na próxima partida.
   * **Se a equipe do `dealer` atual PERDEU:** O baralho passa para o próximo jogador no **sentido anti-horário** (`(dealer_atual + 1) % 4`).

---

## 8. Fim da Mesa
* Quando a maioria dos jogadores (3 ou 4 jogadores) decidir encerrar a Mesa após o término de uma partida, somam-se todas as fichas acumuladas por cada equipe (`Fichas de Toco + Fichas de Rela + Fichas de Limpa`).
* Vence a Mesa a equipe com o **maior número total de fichas**.
