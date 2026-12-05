#define _POSIX_C_SOURCE 200809L
#include "../gamepad.h"
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

/* SDL_JOYSTICK_TYPE_UNKNOWN is zero in SDL2. This virtual device deliberately
   has no GameController mapping, exercising the generic raw joystick path. */
typedef struct SDL_Joystick SDL_Joystick;
#define INIT_JOYSTICK 0x00000200u
#define INIT_GAMECONTROLLER 0x00002000u
#define HAT_CENTERED 0x00
#define HAT_UP 0x01
#define HAT_RIGHT 0x02
#define HAT_DOWN 0x04
#define HAT_LEFT 0x08
#define LOAD(dst, name) do { *(void **)(&dst) = dlsym(lib, name); if (!(dst)) goto skip; } while (0)

static int expect(const char *name, int ok) {
    if (!ok) { fprintf(stderr, "FAIL: %s\n", name); return 1; }
    printf("PASS: %s\n", name);
    return 0;
}

int main(void) {
    void *lib = dlopen("libSDL2-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!lib) lib = dlopen("libSDL2.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) { puts("SKIP: SDL2 runtime not installed"); return 0; }

    int (*init_subsystem)(uint32_t) = NULL;
    int (*attach_virtual)(int,int,int,int) = NULL;
    int (*detach_virtual)(int) = NULL;
    SDL_Joystick *(*joystick_open)(int) = NULL;
    void (*joystick_close)(SDL_Joystick *) = NULL;
    int (*is_game_controller)(int) = NULL;
    int (*set_button)(SDL_Joystick *,int,uint8_t) = NULL;
    int (*set_hat)(SDL_Joystick *,int,uint8_t) = NULL;
    int (*set_axis)(SDL_Joystick *,int,int16_t) = NULL;
    void (*quit_subsystem)(uint32_t) = NULL;
    void (*quit)(void) = NULL;

    LOAD(init_subsystem, "SDL_InitSubSystem");
    LOAD(attach_virtual, "SDL_JoystickAttachVirtual");
    LOAD(detach_virtual, "SDL_JoystickDetachVirtual");
    LOAD(joystick_open, "SDL_JoystickOpen");
    LOAD(joystick_close, "SDL_JoystickClose");
    LOAD(is_game_controller, "SDL_IsGameController");
    LOAD(set_button, "SDL_JoystickSetVirtualButton");
    LOAD(set_hat, "SDL_JoystickSetVirtualHat");
    LOAD(set_axis, "SDL_JoystickSetVirtualAxis");
    LOAD(quit_subsystem, "SDL_QuitSubSystem");
    LOAD(quit, "SDL_Quit");

    if (init_subsystem(INIT_JOYSTICK | INIT_GAMECONTROLLER) < 0) goto skip;
    int device = attach_virtual(0, 2, 15, 1);
    if (device < 0) goto skip_quit;
    if (is_game_controller(device)) {
        fprintf(stderr, "FAIL: virtual generic joystick unexpectedly has a GameController mapping\n");
        detach_virtual(device);
        quit_subsystem(INIT_JOYSTICK | INIT_GAMECONTROLLER);
        quit();
        dlclose(lib);
        return 1;
    }
    SDL_Joystick *setter = joystick_open(device);
    if (!setter) { detach_virtual(device); goto skip_quit; }

    SCSGamepadSystem gp;
    scs_gamepad_init(&gp);
    uint8_t pads[2] = {0}, heart = 0;
    set_button(setter, 0, 1); /* conventional South=A */
    set_button(setter, 1, 1); /* conventional East=B */
    set_button(setter, 2, 1); /* conventional West=X / heart */
    set_button(setter, 6, 1); /* Select */
    set_button(setter, 7, 1); /* Start */
    set_hat(setter, 0, HAT_UP | HAT_RIGHT | HAT_DOWN | HAT_LEFT);
    scs_gamepad_poll(&gp, pads, &heart);

    int failed = 0;
    failed |= expect("unmapped generic SDL joystick uses conventional A/B/X and Start/Select buttons",
                     (pads[0] & 0xf0) == 0xf0 && heart == 1);
    failed |= expect("unmapped generic SDL joystick reads all four D-pad hat directions",
                     (pads[0] & 0x0f) == 0x0f);

    set_button(setter, 0, 0); set_button(setter, 1, 0); set_button(setter, 2, 0);
    set_button(setter, 6, 0); set_button(setter, 7, 0);
    set_hat(setter, 0, HAT_CENTERED);
    set_axis(setter, 0, -32767); /* left */
    set_axis(setter, 1, 32767);  /* down */
    scs_gamepad_poll(&gp, pads, &heart);
    failed |= expect("unmapped generic SDL joystick reads left-stick axes as D-pad fallback",
                     pads[0] == 0x06 && heart == 0);

    detach_virtual(device);
    scs_gamepad_poll(&gp, pads, &heart);
    failed |= expect("generic joystick disconnect clears controller inputs",
                     pads[0] == 0 && heart == 0);
    joystick_close(setter);
    scs_gamepad_shutdown(&gp);
    dlclose(lib);
    return failed ? 1 : 0;

skip_quit:
    quit_subsystem(INIT_JOYSTICK | INIT_GAMECONTROLLER);
    quit();
skip:
    dlclose(lib);
    puts("SKIP: SDL2 virtual generic joystick API unavailable");
    return 0;
}
