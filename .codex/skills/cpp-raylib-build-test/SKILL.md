---
name: cpp-raylib-build-test
description: Compilação do projeto C++ com Raylib e execução de testes. Use após modificar qualquer arquivo .cpp ou .h para garantir que o código compila sem erros.
---

# Build e Verificação
Sempre que alterar código C++, execute no terminal:
1. `cmake -B build && cmake --build build` (ajuste para seu comando g++/Makefile se necessário).
2. Se houver erros de compilação ou warnings graves, corrija imediatamente antes de finalizar a tarefa.

