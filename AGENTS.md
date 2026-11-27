# AGENTS.md - Jogo de Sueca (C++ & Raylib)

## Visão Geral do Projeto
Jogo de cartas **Sueca** (4 jogadores, 2 duplas) desenvolvido em **C++17/20** utilizando a biblioteca **Raylib 5.x** para renderização 2D, áudio e entrada do usuário.

---

## Arquitetura e Estrutura de Pastas
Siga estritamente a separação de responsabilidades abaixo:

```text
├── assets/          # Texturas, fontes e sons (carregados apenas pela camada ui/)
├── src/
│   ├── core/        # Lógica pura da Sueca (SEM dependências de Raylib)
│   ├── ai/          # Inteligência artificial dos bots (lê apenas o estado de core/)
│   ├── ui/          # Renderização Raylib, animações, hitboxes e telas
│   └── main.cpp     # Ponto de entrada, janela principal e loop do jogo
├── tests/           # Testes unitários da lógica (core/ e ai/)
└── .codex/skills/   # Skills específicas do projeto
```

---

## Regras Inegociáveis de Código
1. **Isolamento Total (`core/` vs `ui/`):** Arquivos dentro de `src/core/` e `src/ai/` **NUNCA** devem incluir `raylib.h`. Toda a lógica do baralho, vazas, trunfo e pontuação deve funcionar em C++ padrão puro (`<vector>`, `<array>`, `<optional>`, etc.).
2. **Gerenciamento de Memória (RAII):** Evite `new` e `delete` manuais. Use `std::unique_ptr` ou alocação na pilha. Todo recurso da Raylib (`Texture2D`, `Font`, `Sound`) carregado com `Load*` deve ter um `Unload*` correspondente no destrutor ou encerramento.
3. **Máquina de Estados Explícita:** O fluxo da partida deve ser controlado por estados claros (ex: `Menu`, `Dealing`, `PlayerTurn`, `BotTurn`, `TrickResolution`, `RoundEnd`, `MatchEnd`), evitando flags booleanas espalhadas.
4. **Validação de Jogadas:** A interface (`ui/`) nunca decide se uma carta pode ser jogada; ela apenas envia a intenção para `core/`, que valida a regra de assistir ao naipe.

---

## Convenções de Estilo (C++)
- **Classes e Structs:** `PascalCase` (ex: `Card`, `TrickEvaluator`, `GameScreen`)
- **Funções e Métodos:** `camelCase` (ex: `isValidMove()`, `calculatePoints()`)
- **Variáveis e Membros:** `camelCase` (ex: `trumpSuit`, `currentPlayer`)
- **Constantes e Enums:** `PascalCase` para `enum class` e seus valores (ex: `Suit::Spades`, `Rank::Ace`)

---

## Fluxo de Trabalho e Skills
- Antes de escrever código complexo, consulte as skills em `.codex/skills/`:
  - `$sueca-rules-engine`: Ao criar ou modificar regras, pontuação ou estado da partida.
  - `$raylib-cpp-ui-builder`: Ao desenhar cartas, animações ou tratar cliques/hover.
  - `$cpp-raylib-build-test`: Obrigatório após alterar qualquer arquivo `.cpp` ou `.h`.
- **Critério de Conclusão:** Nunca finalize uma tarefa sem compilar o projeto e garantir que não há erros de build nem warnings críticos.

