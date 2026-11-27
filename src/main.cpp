#include "ui/App.h"

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 800, "Sueca");
    if (!IsWindowReady()) return 1;
    SetWindowMinSize(720, 450);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    {
        sueca::App app;
        while (!WindowShouldClose()) app.frame();
    }
    CloseWindow();
}
