CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -std=c11
scs: main.c cpu.c video.c raster.c cart.c sas.c hostaudio.c gamepad.c gamepad.h link.c link.h state.c scs.h font.h palette.h
	$(CC) $(CFLAGS) main.c cpu.c video.c raster.c cart.c sas.c hostaudio.c gamepad.c link.c state.c -o scs -lX11 -lm -ldl
.PHONY: test test-image test-gamepad clean
test: scs tests/gamepad_test tests/gamepad_sdl_virtual tests/gamepad_sdl_generic tests/state_test
	./scs --test
	./tests/state_test
	python3 tests/test_charrom.py
	python3 tests/test_scsimg.py
	./tests/gamepad_test
	./tests/gamepad_sdl_virtual
	./tests/gamepad_sdl_generic
	./scs --list-gamepads
tests/image_cart_test: tests/image_cart_test.c cpu.c video.c raster.c cart.c sas.c link.c scs.h link.h font.h palette.h
	$(CC) $(CFLAGS) -I. tests/image_cart_test.c cpu.c video.c raster.c cart.c sas.c link.c -o $@ -lm
test-image: tests/image_cart_test
	python3 tests/test_scsimg.py
	./tests/image_cart_test
clean:
	rm -f scs tests/link_probe tests/audio_smoke tests/image_cart_test tests/state_test tests/gamepad_test tests/gamepad_sdl_virtual tests/gamepad_sdl_generic

.PHONY: test-link
tests/link_probe: tests/link_probe.c cpu.c video.c raster.c cart.c sas.c link.c scs.h link.h font.h palette.h
	$(CC) $(CFLAGS) -I. tests/link_probe.c cpu.c video.c raster.c cart.c sas.c link.c -o $@ -lm
test-link: tests/link_probe
	python3 tests/test_link.py $(SPS_DIR)

.PHONY: test-audio
tests/audio_smoke: tests/audio_smoke.c hostaudio.c gamepad.c gamepad.h scs.h
	$(CC) $(CFLAGS) -I. tests/audio_smoke.c hostaudio.c gamepad.c -o $@ -ldl
test-audio: tests/audio_smoke
	SDL_AUDIODRIVER=dummy SCS_AUDIO_BACKEND=sdl ./tests/audio_smoke

.PHONY: test-gamepad
tests/gamepad_test: tests/gamepad_test.c gamepad.c gamepad.h
	$(CC) $(CFLAGS) -I. tests/gamepad_test.c gamepad.c -o $@ -ldl
tests/gamepad_sdl_virtual: tests/gamepad_sdl_virtual.c gamepad.c gamepad.h
	$(CC) $(CFLAGS) -I. tests/gamepad_sdl_virtual.c gamepad.c -o $@ -ldl
tests/gamepad_sdl_generic: tests/gamepad_sdl_generic.c gamepad.c gamepad.h
	$(CC) $(CFLAGS) -I. tests/gamepad_sdl_generic.c gamepad.c -o $@ -ldl
test-gamepad: scs tests/gamepad_test tests/gamepad_sdl_virtual tests/gamepad_sdl_generic
	./tests/gamepad_test
	./tests/gamepad_sdl_virtual
	./tests/gamepad_sdl_generic
	./scs --list-gamepads

.PHONY: test-state
tests/state_test: tests/state_test.c cpu.c video.c raster.c cart.c sas.c state.c scs.h font.h palette.h link.c link.h
	$(CC) $(CFLAGS) -I. tests/state_test.c cpu.c video.c raster.c cart.c sas.c state.c link.c -o $@ -lm
test-state: tests/state_test
	./tests/state_test
