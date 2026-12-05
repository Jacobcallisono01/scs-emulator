#ifndef SCS_GAMEPAD_H
#define SCS_GAMEPAD_H
#include <stdint.h>

#define SCS_GAMEPAD_PORTS 2

typedef struct {
    int up, down, left, right;
    int a, b, x, start, select;
} SCSGamepadLogical;

typedef struct {
    void *controller;
    void *joystick;
    int instance;
    int is_gamecontroller;
    int axes, buttons, hats;
    char name[128];
} SCSGamepadDevice;

typedef struct {
    SCSGamepadDevice devices[SCS_GAMEPAD_PORTS];
    unsigned frame_counter;
    int sdl_active;
    int js_fallback;
    struct {
        int fd;
        int device_index;
        int hat_x_axis, hat_y_axis;
        int16_t axis_x, axis_y, hat_x, hat_y;
        uint8_t buttons;
        char name[128];
    } js[SCS_GAMEPAD_PORTS];
} SCSGamepadSystem;

/* SCS PAD register: U,D,L,R,A,B,START,SELECT in bits 0 through 7.
   The separate player-one heart input is PAD1_HEART bit 0. */
void scs_gamepad_encode(const SCSGamepadLogical *logical, unsigned player,
                        uint8_t *pad_bits, uint8_t *heart_bit);
void scs_gamepad_init(SCSGamepadSystem *system);
void scs_gamepad_poll(SCSGamepadSystem *system, uint8_t pad_bits[2],
                      uint8_t *heart_bit);
void scs_gamepad_shutdown(SCSGamepadSystem *system);
int scs_gamepad_list(void);

#endif
