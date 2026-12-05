#define _POSIX_C_SOURCE 200809L
#include "../gamepad.h"
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct SDL_Joystick SDL_Joystick;
typedef struct { uint8_t data[16]; } SDL_JoystickGUID;

#define INIT_JOYSTICK 0x00000200u
#define INIT_GAMECONTROLLER 0x00002000u
#define JOYSTICK_TYPE_GAMECONTROLLER 1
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
    SDL_Joystick *(*joystick_open)(int) = NULL;
    void (*joystick_close)(SDL_Joystick *) = NULL;
    SDL_JoystickGUID (*device_guid)(int) = NULL;
    void (*guid_string)(SDL_JoystickGUID,char *,int) = NULL;
    int (*add_mapping)(const char *) = NULL;
    int (*num_joysticks)(void) = NULL;
    int (*is_gamecontroller)(int) = NULL;
    int (*set_button)(SDL_Joystick *,int,uint8_t) = NULL;
    int (*set_hat)(SDL_Joystick *,int,uint8_t) = NULL;
    void (*quit_subsystem)(uint32_t) = NULL;
    void (*quit)(void) = NULL;
    const char *(*get_hint)(const char *) = NULL;

    LOAD(init_subsystem, "SDL_InitSubSystem");
    LOAD(attach_virtual, "SDL_JoystickAttachVirtual");
    LOAD(joystick_open, "SDL_JoystickOpen");
    LOAD(joystick_close, "SDL_JoystickClose");
    LOAD(device_guid, "SDL_JoystickGetDeviceGUID");
    LOAD(guid_string, "SDL_JoystickGetGUIDString");
    LOAD(add_mapping, "SDL_GameControllerAddMapping");
    LOAD(num_joysticks, "SDL_NumJoysticks");
    LOAD(is_gamecontroller, "SDL_IsGameController");
    LOAD(set_button, "SDL_JoystickSetVirtualButton");
    LOAD(set_hat, "SDL_JoystickSetVirtualHat");
    LOAD(quit_subsystem, "SDL_QuitSubSystem");
    LOAD(quit, "SDL_Quit");
    LOAD(get_hint, "SDL_GetHint");

    if (init_subsystem(INIT_JOYSTICK | INIT_GAMECONTROLLER) < 0) goto skip;
    int device = attach_virtual(JOYSTICK_TYPE_GAMECONTROLLER, 2, 8, 1);
    if (device < 0) goto skip_quit;
    int total = num_joysticks();
    if (device >= total) goto skip_quit;
    char guid[64] = {0};
    guid_string(device_guid(device), guid, sizeof guid);
    char mapping[512];
    snprintf(mapping, sizeof mapping,
             "%s,SCS virtual pad,a:b0,b:b1,x:b2,back:b6,start:b7,"
             "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,leftx:a0,lefty:a1,",
             guid);
    if (add_mapping(mapping) < 0 || !is_gamecontroller(device)) goto skip_quit;
    SDL_Joystick *setter = joystick_open(device);
    if (!setter) goto skip_quit;

    SCSGamepadSystem gp;
    scs_gamepad_init(&gp);
    uint8_t pads[2] = {0}, heart = 0;
    int failed = 0;
    const char *labels = get_hint("SDL_GAMECONTROLLER_USE_BUTTON_LABELS");
    failed |= expect("SDL face-button label mode is enabled", labels && strcmp(labels, "1") == 0);
    int second_device = attach_virtual(JOYSTICK_TYPE_GAMECONTROLLER, 2, 8, 1);
    if (second_device < 0 || second_device >= num_joysticks() || !is_gamecontroller(second_device)) {
        joystick_close(setter); scs_gamepad_shutdown(&gp); goto skip_quit;
    }
    SDL_Joystick *setter2 = joystick_open(second_device);
    if (!setter2) { joystick_close(setter); scs_gamepad_shutdown(&gp); goto skip_quit; }
    set_button(setter, 0, 1); /* A */
    set_button(setter, 1, 1); /* B */
    set_button(setter, 2, 1); /* X / heart */
    set_button(setter, 6, 1); /* Select / Back */
    set_button(setter, 7, 1); /* Start */
    set_hat(setter, 0, HAT_UP | HAT_RIGHT | HAT_DOWN | HAT_LEFT);
    set_button(setter2, 1, 1); /* P2 B */
    set_button(setter2, 2, 1); /* P2 X should not become P1 heart */
    /* Wait through the 30-frame hot-plug scan interval. */
    for (int frame = 0; frame < 31; ++frame) scs_gamepad_poll(&gp, pads, &heart);
    failed |= expect("P1 SDL mapping sends A/B, Start/Select, D-pad and X-heart",
                     pads[0] == 0xff && heart == 1);
    failed |= expect("hot-plugged second controller is independently assigned to SCS PAD2",
                     pads[1] == 0x20);

    set_button(setter, 0, 0); set_button(setter, 1, 0); set_button(setter, 2, 0);
    set_button(setter, 6, 1); set_button(setter, 7, 1); set_hat(setter, 0, HAT_CENTERED);
    set_button(setter2, 0, 1); set_button(setter2, 1, 1);
    set_button(setter2, 6, 0); set_button(setter2, 7, 1);
    set_button(setter2, 2, 1); set_hat(setter2, 0, HAT_RIGHT);
    scs_gamepad_poll(&gp, pads, &heart);
    failed |= expect("P1 Back/Start map to Select/Start without stale heart or D-pad bits",
                     pads[0] == 0xc0 && heart == 0);
    failed |= expect("P2 A/B/Start/D-pad map independently and its X cannot set P1 heart",
                     pads[1] == 0x78 && heart == 0);

    joystick_close(setter);
    joystick_close(setter2);
    scs_gamepad_shutdown(&gp);
    dlclose(lib);
    return failed ? 1 : 0;

skip_quit:
    quit_subsystem(INIT_JOYSTICK | INIT_GAMECONTROLLER);
    quit();
skip:
    dlclose(lib);
    puts("SKIP: SDL2 virtual joystick/GameController API unavailable");
    return 0;
}
