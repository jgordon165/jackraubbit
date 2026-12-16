JACKRAUBBIT FOR THE XBOX 360 (.XEX)
===================================

Jackraubbit (a Lua recompilation of the DOS game Jazz Jackrabbit) built as
an Xbox 360 title (jackraubbit.xex) with xsdk (openpak/x360-sdk). It runs on
a console that runs unsigned code: BadUpdate with FreeMyXe (or XeUnshackle),
an RGH or a JTAG. Launch it from the dashboard, Aurora or a file manager.

No game data is included. You need your own copy of Jazz Jackrabbit (the
shareware episode or the full game).

1. Copy this whole "jackraubbit" folder to a USB stick (FAT32) or the hard
   drive, so it holds  jackraubbit.xex  and  scripts/ ...
2. Copy every file of your Jazz Jackrabbit folder (MENU.000, PANEL.000,
   BLOCKS.000, LEVEL0.000, SOUNDS.000, the .PSM songs and the rest) into
   jackraubbit/data/
3. Launch jackraubbit.xex.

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

To leave, choose EXIT GAME on the main menu. The title stops its sound and
ends.

By default EXIT GAME goes back to whatever started Jackraubbit, wherever it
lives and whatever its .xex is called. The console keeps no path for that,
only its title ID (Aurora runs as title 0). So when Jackraubbit starts it
reads the header of every .xex on the USB sticks and the hard drive (a few
folders deep) and keeps the one with that ID, leaving out DLLs such as
Aurora's plugins; where one folder has more than one, its default.xex goes
first. jackraubbit.log lists every .xex it saw, with its ID, and which one
EXIT GAME will start.

To leave somewhere else, give it exit commands, tried in order: "back" (what
started Jackraubbit, found at start-up), "launch <path>" starts that .xex
(any homebrew .xex while BadUpdate / FreeMyXe's patches are in place; a
missing file moves on to the next command) and "dashboard" ends the title
(on BadUpdate the stock dashboard, where the softmod is gone). They come
from jackraubbit.xex's command line if whatever starts it passes one:
    jackraubbit.xex --exit "launch Usb0:\Aurora\default.xex; dashboard"
or else from dashboard.txt next to jackraubbit.xex, one command per line (a
line with just a path still means "launch" it). Drives: Usb0:, Usb1:, Usb2:,
Hdd:, game: (the jackraubbit folder) or a full \Device\... path.

If EXIT GAME doesn't get to Aurora, jackraubbit.log (next to jackraubbit.xex)
has the story: the command line, the commands, which title started
Jackraubbit and where its .xex was found, each launch tried, and whether the
console refused it ("came back: not launched").

Settings (volumes, difficulty) and the saved game (the level reached) are
kept next to jackraubbit.xex.

Aurora art
----------
The aurora/ folder has Jackraubbit's own pictures at Aurora's asset sizes:
icon.png (64x64), banner.png (420x96), boxart.png (900x600) and
background.png (1280x720), drawn from scratch (no game art). Jackraubbit has
its own title ID (4A415A5A, "JAZZ"), so in Aurora you can give it these as
its assets (from the game's asset options, loading the images from the USB
stick) without them showing on other homebrew titles.

If something goes wrong
-----------------------
If the data files aren't found, the screen says so and shows the folder it
looked in. A script error is shown on screen too (START exits). Both, and the
folders used, are written to jackraubbit.log next to jackraubbit.xex.
