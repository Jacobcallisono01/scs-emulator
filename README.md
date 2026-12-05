# scs-emulator
This is the emulator for the Sakuriel Computer System. It is pretty much an SCS devkit by this point, but this emulator is currently in beta.


# What is the SCS emulator, and does it have a proper name?

The Sakuriel Computer System (SCS) emulator is an emulator for a console that is currently not in a physical package yet. Accordingly, it feels more like a devkit environment compared to a normal emulator. And if you are wondering if it has a proper name or not, then it actually does not.

# Is this emulator made with AI?

Well yes... it is. Just do not judge that, but it should work with you. And if it doesn't, then that's fine by me.



# How to make it runnable
To make the SCS emulator runnable, you should open your terminal application and run this, it's very easy:
```
make
```

If you are going to run the tests, then there are 6 you can run, including test:
```
make test
make test-image
make test-link
make test-audio
make test-gamepad
make test-state
```

# How to run
To run the emulator after you make it runnable using make, then you can type this:

```
./scs
```

Yeah... This emulator is designed for Linux.

# What are the tools that I can use for developing that are in the emulator files?

There are a number of tools you have at your disposal, including these:
| Name | Command | What's it used for? |
| --- | --- | --- |
| Image Converter | python3 scsimg.py | It's an image converter. You have different modes to choose from, and you can add --gui to launch the GUI version if you desire. |
| Compiler | python3 scsbuild.py | The compiler. You make your own app/game in 6502 assembly, and it will spit out the ROM(s). |
| Formatter* | python3 scsformat.py | Check below what the asterisk means |
| Audio converter | python3 sas_audio.py | Converts audio into SCS-compatible 2-bit DPCM audio for you to use on your SCS emulator.** |
| CPU* | python3 cpu.py | Check below what the asterisk means |

*Outputs nothing upon running, not even a file. Probably used by another tool.

**Unlike the image converter, this doesn't have a GUI.

# The available modes

There are 20 valid modes on the console:

| Hex | Resolution | Color depth | Cell size | Colors per cell | Grid size | Type |
| --- | --- | --- | --- | --- | --- | --- |
| $00 | 256x200 | 8bpp | 8x8 | 2 | 32x25 | Text |
| $01 | 256x200 | 8bpp | 6x8 | 2 | 40x25 | Text |
| $02 | 256x200 | 17 | 8x8 | 2 | 32x25 | Sprite |
| $03 | 256x200 | 49 | 8x8 | 4 | 32x25 | Sprite |
| $04 | 128x100 | 1bpp | N/A | N/A | N/A | GFX |
| $05 | 128x100 | 2bpp | N/A | N/A | N/A | GFX |
| $06 | 128x100 | 4bpp | N/A | N/A | N/A | GFX |
| $07 | 128x100 | 8bpp | N/A | N/A | N/A | GFX |
| $08 | 128x200 | 1bpp | N/A | N/A | N/A | GFX |
| $09 | 128x200 | 2bpp | N/A | N/A | N/A | GFX |
| $0A | 128x200 | 4bpp | N/A | N/A | N/A | GFX |
| $0B | 128x200 | 8bpp | N/A | N/A | N/A | GFX |
| $0C | 256x200 | 1bpp | N/A | N/A | N/A | GFX |
| $0D | 256x200 | 2bpp | N/A | N/A | N/A | GFX |
| $0E | 256x200 | 4bpp | N/A | N/A | N/A | GFX |
| $0F | 256x200 | 8bpp | N/A | N/A | N/A | GFX |
| $10 | 256x200 | 16bpp* | N/A | N/A | N/A | MIM |
| $11 | 256x100 | 16bpp* | N/A | N/A | N/A | MIM |
| $12 | 128x200 | 16bpp* | N/A | N/A | N/A | MIM |
| $13 | 128x100 | 16bpp* | N/A | N/A | N/A | MIM |

*Though 10-bit color, up to 65,536 can be on screen at once with natural limitations

# The color palette

The SCS color palette consists of 256 colors in the 16 main modes, each one is an NTSC color.
<img width="512" height="128" alt="master_256-ezgif com-resize" src="https://github.com/user-attachments/assets/35054356-b2b3-4117-8fa2-fbc07807fdc1" />

It is essentially literally just an NTSC palette with two contrast hues. Isn't that wonderful?

There is also an additional MIM palette consisting of 65,536 colors!
But I can't find that palette.

# What about the rest?
You can check the others in the docs folder.
