JACKRAUBBIT FOR THE XBOX 360 (XELL / LIBXENON)
==============================================

Jackraubbit (a Lua recompilation of the DOS game Jazz Jackrabbit) built with
LibXenon, for an Xbox 360 that boots XeLL (RGH/JTAG, or BadUpdate + FreeMyXe
launching XeLL).

No game data is included. You need your own copy of Jazz Jackrabbit (the
shareware episode or the full game).

1. Copy this whole "jackraubbit" folder to the root of a FAT32 USB stick, so
   it holds  jackraubbit.elf32  and  scripts/ ...
2. Copy every file of your Jazz Jackrabbit folder (MENU.000, PANEL.000,
   BLOCKS.000, LEVEL0.000, SOUNDS.000, the .PSM songs and the rest) into
   jackraubbit/data/
3. Start XeLL with the stick plugged in and load jackraubbit.elf32.

Controls
--------
  Left stick / D-pad     run, look up and down; move in menus
  A                      jump (swim up); choose in menus
  X or right trigger     fire
  B or LB                change weapon; back in menus
  Y                      tag team: swap Jazz and Riff
  RB                     tag team: Jazz throws Riff
  START                  game menu (continue / quit game)

Two players: choose TWO PLAYERS after the difficulty; the second controller
plays Riff (stick or D-pad, A jump, X or right trigger fire, B change weapon).
  BACK                   choose in menus

If the data files aren't found, the screen says so and shows the folder it
looked in. A script error is shown on screen too (START exits). Both, and the
folders used, are written to jackraubbit.log in the jackraubbit folder.
