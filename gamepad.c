#define _POSIX_C_SOURCE 200809L
#include "gamepad.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/joystick.h>

/* SDL2 is loaded at runtime, just like the optional audio backend.  Using its
   GameController API normalizes the common Xbox, PlayStation, Switch Pro,
   8BitDo and other mapped controllers without requiring SDL development headers. */
typedef struct SDL_GameController SDL_GameController;
typedef struct SDL_Joystick SDL_Joystick;

typedef struct {
    void *lib;
    int (*init_subsystem)(uint32_t);
    void (*quit_subsystem)(uint32_t);
    void (*quit)(void);
    int (*num_joysticks)(void);
    int (*is_game_controller)(int);
    SDL_GameController *(*gamecontroller_open)(int);
    void (*gamecontroller_close)(SDL_GameController *);
    int (*gamecontroller_attached)(SDL_GameController *);
    const char *(*gamecontroller_name)(SDL_GameController *);
    SDL_Joystick *(*gamecontroller_joystick)(SDL_GameController *);
    uint8_t (*gamecontroller_button)(SDL_GameController *, int);
    int16_t (*gamecontroller_axis)(SDL_GameController *, int);
    SDL_Joystick *(*joystick_open)(int);
    void (*joystick_close)(SDL_Joystick *);
    int (*joystick_attached)(SDL_Joystick *);
    int (*joystick_instance)(SDL_Joystick *);
    int (*joystick_device_instance)(int);
    const char *(*joystick_name)(SDL_Joystick *);
    int (*joystick_num_axes)(SDL_Joystick *);
    int (*joystick_num_buttons)(SDL_Joystick *);
    int (*joystick_num_hats)(SDL_Joystick *);
    uint8_t (*joystick_button)(SDL_Joystick *, int);
    int16_t (*joystick_axis)(SDL_Joystick *, int);
    uint8_t (*joystick_hat)(SDL_Joystick *, int);
    void (*gamecontroller_update)(void);
    int (*set_hint)(const char *, const char *);
    void (*pump_events)(void);
    int initialized;
} SDLGamepadAPI;

static SDLGamepadAPI api;

#define SDL_INIT_JOYSTICK         0x00000200u
#define SDL_INIT_GAMECONTROLLER   0x00002000u
#define SDL_INIT_GAMEPAD_FLAGS    (SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER)
#define SDL_CONTROLLER_AXIS_LEFTX 0
#define SDL_CONTROLLER_AXIS_LEFTY 1
#define SDL_CONTROLLER_BUTTON_A       0
#define SDL_CONTROLLER_BUTTON_B       1
#define SDL_CONTROLLER_BUTTON_X       2
#define SDL_CONTROLLER_BUTTON_BACK    4
#define SDL_CONTROLLER_BUTTON_START   6
#define SDL_CONTROLLER_BUTTON_DPAD_UP    11
#define SDL_CONTROLLER_BUTTON_DPAD_DOWN  12
#define SDL_CONTROLLER_BUTTON_DPAD_LEFT  13
#define SDL_CONTROLLER_BUTTON_DPAD_RIGHT 14
#define SDL_HAT_UP       0x01
#define SDL_HAT_RIGHT    0x02
#define SDL_HAT_DOWN     0x04
#define SDL_HAT_LEFT     0x08
#define STICK_THRESHOLD  16000

void scs_gamepad_encode(const SCSGamepadLogical *p, unsigned player,
                        uint8_t *pad_bits, uint8_t *heart_bit) {
    uint8_t bits = 0;
    if (p) {
        bits = (uint8_t)((!!p->up) | (!!p->down << 1) |
                         (!!p->left << 2) | (!!p->right << 3) |
                         (!!p->a << 4) | (!!p->b << 5) |
                         (!!p->start << 6) | (!!p->select << 7));
    }
    if (pad_bits) *pad_bits = bits;
    if (heart_bit) *heart_bit = (uint8_t)((player == 0 && p && p->x) ? 1 : 0);
}

#define LOAD(member, symbol) do { \
    *(void **)(&api.member) = dlsym(api.lib, symbol); \
    if (!api.member) goto fail; \
} while (0)

static int sdl_load(void) {
    const char *names[] = {"libSDL2-2.0.so.0", "libSDL2.so", "libSDL2-2.0.so", NULL};
    for (int i = 0; names[i] && !api.lib; ++i)
        api.lib = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
    if (!api.lib) return 0;
    LOAD(init_subsystem, "SDL_InitSubSystem");
    LOAD(quit_subsystem, "SDL_QuitSubSystem");
    LOAD(quit, "SDL_Quit");
    LOAD(num_joysticks, "SDL_NumJoysticks");
    LOAD(is_game_controller, "SDL_IsGameController");
    LOAD(gamecontroller_open, "SDL_GameControllerOpen");
    LOAD(gamecontroller_close, "SDL_GameControllerClose");
    LOAD(gamecontroller_attached, "SDL_GameControllerGetAttached");
    LOAD(gamecontroller_name, "SDL_GameControllerName");
    LOAD(gamecontroller_joystick, "SDL_GameControllerGetJoystick");
    LOAD(gamecontroller_button, "SDL_GameControllerGetButton");
    LOAD(gamecontroller_axis, "SDL_GameControllerGetAxis");
    LOAD(joystick_open, "SDL_JoystickOpen");
    LOAD(joystick_close, "SDL_JoystickClose");
    LOAD(joystick_attached, "SDL_JoystickGetAttached");
    LOAD(joystick_instance, "SDL_JoystickInstanceID");
    LOAD(joystick_device_instance, "SDL_JoystickGetDeviceInstanceID");
    LOAD(joystick_name, "SDL_JoystickName");
    LOAD(joystick_num_axes, "SDL_JoystickNumAxes");
    LOAD(joystick_num_buttons, "SDL_JoystickNumButtons");
    LOAD(joystick_num_hats, "SDL_JoystickNumHats");
    LOAD(joystick_button, "SDL_JoystickGetButton");
    LOAD(joystick_axis, "SDL_JoystickGetAxis");
    LOAD(joystick_hat, "SDL_JoystickGetHat");
    LOAD(gamecontroller_update, "SDL_GameControllerUpdate");
    LOAD(pump_events, "SDL_PumpEvents");
    *(void **)(&api.set_hint) = dlsym(api.lib, "SDL_SetHint");
    if (api.set_hint) {
        api.set_hint("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS", "1");
        /* Preserve the face-button letters printed on the pad (important for
           Nintendo-style layouts whose A/B positions differ from Xbox). */
        api.set_hint("SDL_GAMECONTROLLER_USE_BUTTON_LABELS", "1");
    }
    if (api.init_subsystem(SDL_INIT_GAMEPAD_FLAGS) < 0) goto fail;
    api.initialized = 1;
    return 1;
fail:
    if (api.initialized && api.quit_subsystem)
        api.quit_subsystem(SDL_INIT_GAMEPAD_FLAGS);
    api.initialized = 0;
    if (api.lib) dlclose(api.lib);
    memset(&api, 0, sizeof api);
    return 0;
}
#undef LOAD

static void device_close(SCSGamepadDevice *d) {
    if (!d) return;
    if (d->is_gamecontroller && d->controller)
        api.gamecontroller_close((SDL_GameController *)d->controller);
    else if (d->joystick)
        api.joystick_close((SDL_Joystick *)d->joystick);
    memset(d, 0, sizeof *d);
    d->instance = -1;
}

static int device_open(SCSGamepadDevice *d, int index) {
    memset(d, 0, sizeof *d);
    d->instance = -1;
    if (api.is_game_controller(index)) {
        SDL_GameController *gc = api.gamecontroller_open(index);
        if (!gc) return 0;
        SDL_Joystick *joy = api.gamecontroller_joystick(gc);
        if (!joy) { api.gamecontroller_close(gc); return 0; }
        d->controller = gc;
        d->joystick = joy;
        d->is_gamecontroller = 1;
        const char *name = api.gamecontroller_name(gc);
        snprintf(d->name, sizeof d->name, "%s", name ? name : "SDL game controller");
    } else {
        SDL_Joystick *joy = api.joystick_open(index);
        if (!joy) return 0;
        d->joystick = joy;
        const char *name = api.joystick_name(joy);
        snprintf(d->name, sizeof d->name, "%s", name ? name : "Unmapped joystick");
    }
    SDL_Joystick *joy = (SDL_Joystick *)d->joystick;
    d->instance = api.joystick_instance(joy);
    d->axes = api.joystick_num_axes(joy);
    d->buttons = api.joystick_num_buttons(joy);
    d->hats = api.joystick_num_hats(joy);
    if (d->instance < 0) { device_close(d); return 0; }
    return 1;
}

static int device_attached(const SCSGamepadDevice *d) {
    if (!d || !d->joystick) return 0;
    if (d->is_gamecontroller)
        return api.gamecontroller_attached((SDL_GameController *)d->controller);
    return api.joystick_attached((SDL_Joystick *)d->joystick);
}

static void sdl_scan(SCSGamepadSystem *s, int announce) {
    /* The frontend uses X11 rather than SDL's event loop, so explicitly pump
       SDL's device events to keep real plug/unplug enumeration current. */
    api.pump_events();
    int count = api.num_joysticks();
    for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p) {
        if (s->devices[p].joystick && !device_attached(&s->devices[p])) {
            if (announce) fprintf(stderr, "[gamepad] Player %d disconnected\n", p + 1);
            device_close(&s->devices[p]);
        }
    }
    for (int i = 0; i < count; ++i) {
        int instance = api.joystick_device_instance(i);
        if (instance < 0) continue;
        int already_open = 0;
        for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p)
            if (s->devices[p].joystick && s->devices[p].instance == instance)
                already_open = 1;
        if (already_open) continue;
        int slot = -1;
        for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p)
            if (!s->devices[p].joystick) { slot = p; break; }
        if (slot < 0) break;
        if (device_open(&s->devices[slot], i) && announce)
            fprintf(stderr, "[gamepad] Player %d: %s (%s mapping)\n", slot + 1,
                    s->devices[slot].name,
                    s->devices[slot].is_gamecontroller ? "SDL GameController" : "generic joystick");
    }
}

static int js_open_one(int index, int *fd, int *hat_x_axis, int *hat_y_axis,
                       char *name, size_t name_size) {
    char path[64];
    snprintf(path, sizeof path, "/dev/input/js%d", index);
    int f = open(path, O_RDONLY | O_NONBLOCK);
    if (f < 0) return 0;
    char n[128] = "Linux joystick";
    if (ioctl(f, JSIOCGNAME(sizeof n), n) < 0) snprintf(n, sizeof n, "Linux joystick %d", index);
    *hat_x_axis = *hat_y_axis = -1;
    uint8_t axes[ABS_CNT] = {0};
    uint8_t axis_count = 0;
    if (ioctl(f, JSIOCGAXES, &axis_count) == 0 && ioctl(f, JSIOCGAXMAP, axes) == 0) {
        for (int a = 0; a < axis_count; ++a) {
            if (axes[a] == ABS_HAT0X) *hat_x_axis = a;
            else if (axes[a] == ABS_HAT0Y) *hat_y_axis = a;
        }
    }
    *fd = f;
    snprintf(name, name_size, "%s", n);
    return 1;
}

static void js_scan(SCSGamepadSystem *s, int announce) {
    for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p) {
        if (s->js[p].fd >= 0) continue;
        int used[32] = {0};
        for (int q = 0; q < SCS_GAMEPAD_PORTS; ++q)
            if (s->js[q].fd >= 0 && s->js[q].device_index >= 0 && s->js[q].device_index < 32)
                used[s->js[q].device_index] = 1;
        for (int i = 0; i < 32; ++i) {
            if (used[i]) continue;
            if (js_open_one(i, &s->js[p].fd, &s->js[p].hat_x_axis,
                            &s->js[p].hat_y_axis, s->js[p].name, sizeof s->js[p].name)) {
                s->js[p].device_index = i;
                if (announce) fprintf(stderr, "[gamepad] Player %d: %s (Linux joystick fallback)\n", p + 1, s->js[p].name);
                break;
            }
        }
    }
}

static void js_poll_one(SCSGamepadSystem *s, int p, uint8_t *pad, uint8_t *heart) {
    struct js_event e;
    ssize_t n;
    while ((n = read(s->js[p].fd, &e, sizeof e)) == (ssize_t)sizeof e) {
        unsigned type = e.type & (unsigned)~JS_EVENT_INIT;
        if (type == JS_EVENT_AXIS) {
            if (e.number == 0) s->js[p].axis_x = e.value;
            else if (e.number == 1) s->js[p].axis_y = e.value;
            else if (e.number == s->js[p].hat_x_axis) s->js[p].hat_x = e.value;
            else if (e.number == s->js[p].hat_y_axis) s->js[p].hat_y = e.value;
        } else if (type == JS_EVENT_BUTTON) {
            unsigned logical = e.number == 0 ? 0 : e.number == 1 ? 1 :
                               e.number == 2 ? 2 : e.number == 6 ? 3 :
                               e.number == 7 ? 4 : 8;
            if (logical < 8) {
                if (e.value) s->js[p].buttons |= (uint8_t)(1u << logical);
                else s->js[p].buttons &= (uint8_t)~(1u << logical);
            }
        }
    }
    if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
        close(s->js[p].fd);
        s->js[p].fd = -1;
        s->js[p].device_index = -1;
        s->js[p].axis_x = s->js[p].axis_y = s->js[p].hat_x = s->js[p].hat_y = 0;
        s->js[p].hat_x_axis = s->js[p].hat_y_axis = -1;
        s->js[p].buttons = 0;
        return;
    }
    SCSGamepadLogical v = {0};
    v.a = !!(s->js[p].buttons & (1u << 0));
    v.b = !!(s->js[p].buttons & (1u << 1));
    v.x = !!(s->js[p].buttons & (1u << 2));
    v.select = !!(s->js[p].buttons & (1u << 3));
    v.start = !!(s->js[p].buttons & (1u << 4));
    v.left = s->js[p].axis_x < -STICK_THRESHOLD || s->js[p].hat_x < -STICK_THRESHOLD;
    v.right = s->js[p].axis_x > STICK_THRESHOLD || s->js[p].hat_x > STICK_THRESHOLD;
    v.up = s->js[p].axis_y < -STICK_THRESHOLD || s->js[p].hat_y < -STICK_THRESHOLD;
    v.down = s->js[p].axis_y > STICK_THRESHOLD || s->js[p].hat_y > STICK_THRESHOLD;
    scs_gamepad_encode(&v, (unsigned)p, pad, heart);
}

static void sdl_poll_one(SCSGamepadDevice *d, int player,
                         uint8_t *pad, uint8_t *heart) {
    SCSGamepadLogical v = {0};
    if (!d->joystick || !device_attached(d)) return;
    if (d->is_gamecontroller) {
        SDL_GameController *gc = (SDL_GameController *)d->controller;
        v.a = api.gamecontroller_button(gc, SDL_CONTROLLER_BUTTON_A);
        v.b = api.gamecontroller_button(gc, SDL_CONTROLLER_BUTTON_B);
        v.x = api.gamecontroller_button(gc, SDL_CONTROLLER_BUTTON_X);
        v.select = api.gamecontroller_button(gc, SDL_CONTROLLER_BUTTON_BACK);
        v.start = api.gamecontroller_button(gc, SDL_CONTROLLER_BUTTON_START);
        v.up = api.gamecontroller_button(gc, SDL_CONTROLLER_BUTTON_DPAD_UP);
        v.down = api.gamecontroller_button(gc, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        v.left = api.gamecontroller_button(gc, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        v.right = api.gamecontroller_button(gc, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        int16_t ax = api.gamecontroller_axis(gc, SDL_CONTROLLER_AXIS_LEFTX);
        int16_t ay = api.gamecontroller_axis(gc, SDL_CONTROLLER_AXIS_LEFTY);
        v.left |= ax < -STICK_THRESHOLD; v.right |= ax > STICK_THRESHOLD;
        v.up |= ay < -STICK_THRESHOLD; v.down |= ay > STICK_THRESHOLD;
    } else {
        SDL_Joystick *joy = (SDL_Joystick *)d->joystick;
        /* Conventional HID/USB fallback: South=A, East=B, West=X,
           Back=button 6, Start=button 7. Mapped devices use SDL's database. */
        v.a = d->buttons > 0 && api.joystick_button(joy, 0);
        v.b = d->buttons > 1 && api.joystick_button(joy, 1);
        v.x = d->buttons > 2 && api.joystick_button(joy, 2);
        v.select = d->buttons > 6 && api.joystick_button(joy, 6);
        v.start = d->buttons > 7 && api.joystick_button(joy, 7);
        if (d->hats > 0) {
            uint8_t hat = api.joystick_hat(joy, 0);
            v.up |= !!(hat & SDL_HAT_UP); v.right |= !!(hat & SDL_HAT_RIGHT);
            v.down |= !!(hat & SDL_HAT_DOWN); v.left |= !!(hat & SDL_HAT_LEFT);
        }
        if (d->buttons > 14) {
            v.up |= api.joystick_button(joy, 11); v.down |= api.joystick_button(joy, 12);
            v.left |= api.joystick_button(joy, 13); v.right |= api.joystick_button(joy, 14);
        }
        if (d->axes > 0) { int16_t ax = api.joystick_axis(joy, 0); v.left |= ax < -STICK_THRESHOLD; v.right |= ax > STICK_THRESHOLD; }
        if (d->axes > 1) { int16_t ay = api.joystick_axis(joy, 1); v.up |= ay < -STICK_THRESHOLD; v.down |= ay > STICK_THRESHOLD; }
    }
    scs_gamepad_encode(&v, (unsigned)player, pad, heart);
}

static int js_any_open(const SCSGamepadSystem *s) {
    return s->js[0].fd >= 0 || s->js[1].fd >= 0;
}

static int sdl_any_open(const SCSGamepadSystem *s) {
    return s->devices[0].joystick || s->devices[1].joystick;
}

static void sdl_to_js_fallback(SCSGamepadSystem *s) {
    for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p) device_close(&s->devices[p]);
    if (api.initialized) {
        api.quit_subsystem(SDL_INIT_GAMEPAD_FLAGS);
        api.initialized = 0;
    }
    /* Keep SDL loaded until final emulator shutdown: hostaudio may share the
       same SDL runtime, so SDL_Quit() must not run during a live session. */
    s->sdl_active = 0;
    s->js_fallback = 1;
    js_scan(s, 1);
    if (!getenv("SCS_GAMEPAD_SILENT"))
        fprintf(stderr, "[gamepad] SDL2 could not access a controller; using Linux js devices\n");
}

void scs_gamepad_init(SCSGamepadSystem *s) {
    if (!s) return;
    memset(s, 0, sizeof *s);
    for (int i = 0; i < SCS_GAMEPAD_PORTS; ++i) {
        s->devices[i].instance = -1;
        s->js[i].fd = -1;
        s->js[i].device_index = -1;
        s->js[i].hat_x_axis = s->js[i].hat_y_axis = -1;
    }
    const char *forced = getenv("SCS_GAMEPAD_BACKEND");
    if ((!forced || strcmp(forced, "linux-js")) && sdl_load()) {
        s->sdl_active = 1;
        sdl_scan(s, 1);
        /* SDL2 normally reads /dev/input/event*. Some Linux setups expose only
           /dev/input/js*, so retain that legacy path as an automatic fallback. */
        if (!sdl_any_open(s)) {
            js_scan(s, 1);
            if (js_any_open(s)) {
                for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p) device_close(&s->devices[p]);
                if (api.initialized) {
                    api.quit_subsystem(SDL_INIT_GAMEPAD_FLAGS);
                    api.initialized = 0;
                }
                s->sdl_active = 0;
                s->js_fallback = 1;
            }
        }
    } else {
        s->js_fallback = 1;
        js_scan(s, 1);
        if (!getenv("SCS_GAMEPAD_SILENT"))
            fprintf(stderr, "[gamepad] SDL2 GameController unavailable/disabled; using Linux js devices\n");
    }
}

void scs_gamepad_poll(SCSGamepadSystem *s, uint8_t pad_bits[2], uint8_t *heart_bit) {
    if (!s || !pad_bits) return;
    pad_bits[0] = pad_bits[1] = 0;
    if (heart_bit) *heart_bit = 0;
    if (s->sdl_active) {
        api.pump_events();
        api.gamecontroller_update();
        if ((++s->frame_counter % 30u) == 0u) sdl_scan(s, 1);
        if (!sdl_any_open(s) && s->frame_counter % 120u == 0u) {
            js_scan(s, 1);
            if (js_any_open(s)) { sdl_to_js_fallback(s); return; }
        }
        for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p) {
            uint8_t hb = 0;
            sdl_poll_one(&s->devices[p], p, &pad_bits[p], &hb);
            if (p == 0 && heart_bit) *heart_bit = hb;
        }
    } else if (s->js_fallback) {
        if ((++s->frame_counter % 120u) == 0u) js_scan(s, 1);
        for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p) {
            if (s->js[p].fd >= 0) {
                uint8_t hb = 0;
                js_poll_one(s, p, &pad_bits[p], &hb);
                if (p == 0 && heart_bit) *heart_bit = hb;
            }
        }
    }
}

void scs_gamepad_shutdown(SCSGamepadSystem *s) {
    if (!s) return;
    if (s->sdl_active)
        for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p) device_close(&s->devices[p]);
    if (api.initialized) api.quit_subsystem(SDL_INIT_GAMEPAD_FLAGS);
    /* Called after hostaudio_close() in the emulator. This final global SDL
       cleanup also releases SDL's joystick database and enumeration state. */
    if (api.quit) api.quit();
    if (api.lib) dlclose(api.lib);
    memset(&api, 0, sizeof api);
    for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p) {
        if (s->js[p].fd >= 0) close(s->js[p].fd);
        s->js[p].fd = -1;
        s->js[p].device_index = -1;
        s->js[p].hat_x_axis = s->js[p].hat_y_axis = -1;
    }
    s->sdl_active = s->js_fallback = 0;
}

int scs_gamepad_list(void) {
    SCSGamepadSystem s;
    scs_gamepad_init(&s);
    if (s.sdl_active) {
        api.pump_events();
        int total = api.num_joysticks();
        printf("SDL2 GameController backend active; %d joystick device(s) detected.\n", total);
        for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p) {
            if (s.devices[p].joystick)
                printf("SCS Player %d <- %s [%s]\n", p + 1, s.devices[p].name,
                       s.devices[p].is_gamecontroller ? "standard mapped layout" : "generic raw layout");
        }
        if (!s.devices[0].joystick && !s.devices[1].joystick)
            puts("No controller connected. Connect one and run this command again.");
    } else {
        puts("Linux joystick fallback active.");
        for (int p = 0; p < SCS_GAMEPAD_PORTS; ++p)
            if (s.js[p].fd >= 0) printf("SCS Player %d <- %s\n", p + 1, s.js[p].name);
        if (s.js[0].fd < 0 && s.js[1].fd < 0)
            puts("No /dev/input/js* controllers found.");
    }
    scs_gamepad_shutdown(&s);
    return 0;
}
