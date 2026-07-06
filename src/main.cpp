#include "app/App.h"

#include <windows.h>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    yutask::app::App app;
    if (!app.initialize(hInstance, nCmdShow)) {
        return 0;
    }
    return app.run();
}
