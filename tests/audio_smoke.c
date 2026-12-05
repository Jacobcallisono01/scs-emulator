#include "scs.h"
#include "gamepad.h"
#include <stdio.h>
static SCS m;
int main(void){
 if(!audio_open())return 1;
 /* Mirror the frontend lifecycle: SDL audio first, then gamepad subsystem. */
 SCSGamepadSystem gamepads;
 scs_gamepad_init(&gamepads);
 m.sas.count=800;
 audio_flush(&m,1);
 if(m.sas.count){audio_pause();audio_close();scs_gamepad_shutdown(&gamepads);return 2;}
 audio_pause();
 audio_close();
 scs_gamepad_shutdown(&gamepads);
 puts("PASS: SDL2 dummy audio open, queue, pause, close and shared SDL shutdown");
 return 0;
}
