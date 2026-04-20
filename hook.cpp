#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <iostream>
#include <winuser.h>
#include <random>
#include <wingdi.h>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#define HOOK_SIZE 5  
//memory offsets from static analysis 
//(maybe shouldve made variables but whatev)
#define COLLISION_OFFSET 0x0000101b
#define COLLISION_HELPER_OFFSET 0x00001000
#define APPLE_OFFSET 0x00003000




void draw_apple_on(HDC hdc);
LRESULT CALLBACK overlay_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
//collided function
//checks if the coordinate x,y intersects the snake
//useful for generating apple coords
typedef int(__cdecl* collided_t)(int x, int y);
//hook struct, simplifies code
typedef struct {
    uintptr_t  target;
    uint8_t    original_bytes[HOOK_SIZE];
    uint8_t    trampoline[HOOK_SIZE + 5]; 
    BOOL       installed;
} Hook;

static Hook collision_helper_hook;
static int* apple;
//1,1 is safe becase normal apple always starts at 2,2
static int apple2[2] = { 1,1 };
static collided_t collided;

static void write_jmp(uint8_t* dst, uintptr_t from, uintptr_t to) {
    dst[0] = 0xE9;
    *(int32_t*)(dst + 1) = (int32_t)(to - from - HOOK_SIZE);
}

BOOL hook_install(Hook* h, uintptr_t target, uintptr_t detour) {
    h->target = target;
    h->installed = FALSE;

    memcpy(h->original_bytes, (void*)target, HOOK_SIZE);
    puts("saved original instructions");
    memcpy(h->trampoline, h->original_bytes, HOOK_SIZE);
    write_jmp(h->trampoline + HOOK_SIZE,
        (uintptr_t)(h->trampoline + HOOK_SIZE),
        target + HOOK_SIZE);
    puts("built trampoline");

    DWORD old;
    VirtualProtect(h->trampoline, sizeof(h->trampoline),
        PAGE_EXECUTE_READWRITE, &old);

    VirtualProtect((void*)target, HOOK_SIZE, PAGE_EXECUTE_READWRITE, &old);
    write_jmp((uint8_t*)target, target, detour);
    VirtualProtect((void*)target, HOOK_SIZE, old, &old);
    puts("overwrote instructions");

    FlushInstructionCache(GetCurrentProcess(), (void*)target, HOOK_SIZE);
    h->installed = TRUE;
    return TRUE;
}
//remove hook
void hook_remove(Hook* h) {
    if (!h->installed) return;
    DWORD old;
    VirtualProtect((void*)h->target, HOOK_SIZE, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void*)h->target, h->original_bytes, HOOK_SIZE);
    VirtualProtect((void*)h->target, HOOK_SIZE, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)h->target, HOOK_SIZE);
    h->installed = FALSE;
}



//creates overlagy
HWND create_overlay(HWND target) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = overlay_wndproc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = L"OverlayClass";
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); // BLACK = transparent key
    RegisterClassExW(&wc);

    RECT r;
    GetWindowRect(target, &r);

    HWND overlay = CreateWindowExW(
        WS_EX_TOPMOST |   
        WS_EX_LAYERED |   
        WS_EX_TRANSPARENT,   
        L"OverlayClass",
        NULL,
        WS_POPUP,              
        r.left, r.top,
        r.right - r.left,
        r.bottom - r.top,
        NULL, NULL,
        GetModuleHandleA(NULL),
        NULL
    );

    SetLayeredWindowAttributes(overlay, RGB(0, 0, 0), 0, LWA_COLORKEY);

    ShowWindow(overlay, SW_SHOW);
    return overlay;
}
//overlay window proces
LRESULT CALLBACK overlay_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        //HBRUSH black = CreateSolidBrush(RGB(0, 0, 0));
        //FillRect(hdc, &ps.rcPaint, black);
        //DeleteObject(black);

        draw_apple_on(hdc);

        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
//draw the new apple in red to show diff functionality
void draw_apple_on(HDC hdc) {
    HBRUSH brush = CreateSolidBrush(RGB(255, 0, 0));   
    HPEN   pen = (HPEN)GetStockObject(8);

    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, brush);
    HPEN   oldPen = (HPEN)SelectObject(hdc, pen);
    //had to tweak some values from original because the "hitbox" wasn't lining up
    Rectangle(hdc,
        apple2[0] * 0x28 + 5,
        apple2[1] * 0x28 + 25,
        apple2[0] * 0x28 + 0x23,
        apple2[1] * 0x28 + 0x23 + 20);
    
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
    
    DeleteObject(brush);

}
//thread of the transparent overlay window
DWORD WINAPI overlay_thread(LPVOID) {
    HWND game = FindWindowW(L"SNAKE", L"SNAKE");
    if (!game) return 1;

    HWND overlay = create_overlay(game);

    MSG msg;
    while (true) {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) return 0;
        }

        if (!IsWindow(game)) {
            DestroyWindow(overlay);
            return 0;
        }
        //make sure that the overlay window is always on top of the actual game window.
        RECT r;
        GetWindowRect(game, &r);
        SetWindowPos(overlay, HWND_TOPMOST,
            r.left, r.top,
            r.right - r.left, r.bottom - r.top,
            SWP_NOACTIVATE);

        InvalidateRect(overlay, NULL, TRUE);
        Sleep(50); // match game refresh rate 
    }
    return 0;
}


int __cdecl collision_helper(int x1, int y1, int x2, int y2) {
   
    //printf("apple2 coords: %d %d\n", apple2[0], apple2[1]);
    //if we are checking for the apple coords, we check for our coords as well
    if (x2 == apple[0] && y2 == apple[1]) {
        int hitapple1 = x1 == x2 && y1 == y2;
        if (hitapple1) {
            return 1;
        }
        int hitapple2 = x1 == apple2[0] && y1 == apple2[1];
        if (hitapple2) {
            puts("hit apple2");
            //generate apple coords and make sure it doesnt collide with the other apple or the snake
            do {
                std::random_device rd;  
                std::mt19937 gen(rd()); 
                std::uniform_int_distribution<> distr(1, 100);
                apple2[0] = distr(gen) % 15;
                apple2[1] = distr(gen) % 11;
                if (apple2[0] == 0) apple2[0] = !apple2[0];
                if (apple2[1] == 0) apple2[1] = !apple2[1];


            } while (!collided(apple2[0], apple2[1]) && apple2[0]!=apple[0] && apple2[1]!=apple[1]);
            return 1;
        }
        return 0;
        
        
    }
    //if we aren't chacking for the apple, check normally 
    //note im not using a trampoline here because i didn't want to patch the relative jumps in the binary
    if (x1 == x2 && y1 == y2) {
        return 1;
    }
    return 0;
    /*
    __try {
        MoveSnake_t original = (MoveSnake_t)(uintptr_t)collision_helper_hook.trampoline;
        return original(x1, y1, x2, y2);
    }
    __except (filter(GetExceptionCode(), GetExceptionInformation())) {
        puts("catching exception, returning 0");
        return 0;
    }
    */
}
BOOL WINAPI DllMain(HINSTANCE hDll, DWORD reason, LPVOID reserved) {

    if (reason == DLL_PROCESS_ATTACH) {
        CreateThread(NULL, 0, overlay_thread, NULL, 0, NULL);
        //debug stuff
        /*
        FreeConsole();
        AllocConsole();
        FILE* f;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONOUT$", "w", stderr);
        printf("injected dll\n");
        */
        DisableThreadLibraryCalls(hDll);
        

        uintptr_t base = (uintptr_t)GetModuleHandleA(NULL);
        apple = (int *)(base + (uintptr_t)APPLE_OFFSET);
        uintptr_t target = base + COLLISION_HELPER_OFFSET; 
        printf("computed target addr: %p\n", (void*)target);
        collided = (collided_t)(base + COLLISION_OFFSET);
        hook_install(&collision_helper_hook, target, (uintptr_t)collision_helper);

        puts("installed hook");
    }
    if (reason == DLL_PROCESS_DETACH) {
        hook_remove(&collision_helper_hook);
    }
    return TRUE;
}

