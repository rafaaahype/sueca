---
name: raylib-cpp-ui-builder
description: Padrões de renderização 2D, texturas, animações e hitboxes de cartas usando Raylib em C++. Use ao criar telas, menus ou desenhar a mesa.
---

# Padrões Visuais Raylib (C++)
- Use `DrawTexturePro` para escalar cartas mantendo a proporção.
- Detecte hover e cliques do mouse usando `GetMousePosition()` com `CheckCollisionPointRec()`.
- Anime o movimento das cartas usando interpolação linear (`Lerp`) baseada em `GetFrameTime()`.
- Sempre libere texturas e fontes com `UnloadTexture()` e `UnloadFont()` antes de fechar a janela (`CloseWindow()`).
