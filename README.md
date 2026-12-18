# pico-coco

A Tandy Color Computer 1 and 2 emulator for the ClockworkPi PicoCalc, on
a Raspberry Pi Pico 2 or a compatible board (RP2350). Boards based on the
RP2040 are not supported: they have too little SRAM for the emulator.

The Color Computer (Tandy, 1980) and the Color Computer 2 (1983) are
American home computers built around a Motorola MC6809E at 0.89 MHz, an
MC6883 SAM, an MC6847 VDG and two MC6821 PIAs. The emulator runs the
original BASIC ROMs on an emulated 6809, in real time, with sound, `.cas`
tapes, the RS-DOS disk controller with `.dsk` images, OS-9, the
Multi-Pak, snapshots, the keyboard joystick and game layouts.

> [!NOTE]
> The CoCo 3, the Dragon, PAL machines and the HD6309 are not emulated;
> [`docs/design.md`](docs/design.md) §2 and §20 give the reasons.

The CoCo is a 64K CoCo 2 with Extended Color BASIC 1.1 over Color BASIC
1.3. With the RS-DOS controller in the cartridge port, Disk Extended Color
BASIC 1.1 starts in its place.

## Documentation

- [Design](docs/design.md): the CoCo as emulated, the architecture,
  budgets, milestones, and every guest fact and how each was settled.
- [Milestones](docs/milestones.md): what each milestone verified, on
  which board and when.
- [PicoCalc hardware notes](docs/hardware-notes.md): the host platform.
- [Emulator lessons](docs/emulator-lessons.md): what this and earlier
  emulators on the same hardware taught.
- [Third-party material](THIRD-PARTY.md): what in here is not ours, and
  under what terms.

## ROM images

The CoCo's ROMs are copyrighted and are **not included**, neither in this
repository nor in the firmware. Put them on the SD card in `/coco/roms/`.
The emulator identifies each by its SHA-1, not by its name:

```
28b92bebe35fa4f026a084416d6ea3b1552b63d3  bas13.rom          Color BASIC 1.3
ad927fb4f30746d820cb8b860ebb585e7f095dea  extbas11.rom       Extended Color BASIC 1.1
10bdc5aa2d7d7f205f67b47b19003a4bd89defd1  disk11.rom         Disk Extended Color BASIC 1.1 (for disks)
cecb7c24ff1e0ab5836e4a7a8eb1b8e01f1fded3  bas11.rom          Color BASIC 1.1 (for a 4K CoCo)
7c17dcbc21757535ce0b3a9e1ce5ca61319d3606  pic-7040-510.bin   Speech/Sound Cartridge, its TMS7040
e60fcb5fa16ff3f3b69d36c7a6e955744d3feafc  sp0256-al2.bin     Speech/Sound Cartridge, its SP0256-AL2
6a20fee9c70b36a6435ac8378f31d5b626017df0  orch90.rom         Orchestra-90 CC
3fad25f3462a0b581b9c182ac11ad90c8fa08cb6  rs232.rom          Deluxe RS-232 Program Pak
```

Only the first two are needed to start; the rest are for what their
descriptions say. Check yours with `shasum`. If a ROM the machine needs
is missing, the emulator shows a page naming it rather than a blank
screen.

For development, the host tests look for the same files in `roms/` at the
top of this repository, which git ignores ([`roms/README.md`](roms/README.md)).

## Building and flashing

You need the Raspberry Pi Pico SDK (2.x) and `arm-none-eabi-gcc`. The
build script finds the newest under `~/.pico-sdk`, or uses
`PICO_SDK_PATH`:

```sh
tools/build.sh -DPICO_COCO_UART=OFF build/pico-release
```

This makes `build/pico-release/pico-coco.uf2`. Hold BOOTSEL on the Pico
while connecting it to a computer, and copy the `.uf2` onto the drive
that appears, or start it from the card with UF2 Loader. One image runs
on the Pico 2 and compatible boards.

## The SD card

Everything the emulator reads or writes is under `/coco/`:

```
/coco/
  coco.ini              the settings, read at power-on (below)
  roms/                 the ROMs (above)
  tapes/*.cas           tape images; CSAVE writes here too
  disks/*.dsk, *.jvc    disk images, in folders if you like
  carts/*.ccc, *.rom    cartridge images
  snaps/                the emulator's saved states, slots 1 to 4
  keymaps/*.map         game layouts (below)
  sounds/               step.wav and motor.wav, the drives' sounds (optional)
```

The folders are made as they are first needed; only `roms/` must be
there to start. Without `sounds/`, the drives' steps and motor are
synthesised; with `step.wav` and `motor.wav` there, your own recordings
are played instead. None is supplied: `tools/drive-sounds.py` cuts the
two from recordings of a drive.

> [!WARNING]
> The card must be formatted as FAT32, or FAT16 for small cards.

## Using it

The PicoCalc boots straight to Extended Color BASIC's `OK`. Type
`PRINT 2+3` and Enter, and it prints `5`.

### Keys

The PicoCalc's keys type what is printed on them, and the emulator
presses the CoCo keys that give the same character. The ones that differ:

| On the CoCo | On the PicoCalc |
|---|---|
| `ENTER` | `Enter` |
| `BREAK` | `Esc` |
| `CLEAR` | `Tab`, or `Ctrl` (OS-9's control key: `Ctrl`+`0` is its case lock) |
| ← | `Backspace` or `Del` |
| the arrows | the arrow keys |
| `SHIFT` with an arrow | `Shift` with the arrow on PKB2 firmware, or `Alt` with the arrow on either firmware |
| `SHIFT`+`0` (lower case) | `Alt`+`0` |
| ↑ | `^` |
| `SHIFT`+↑ | `_` |
| `SHIFT`+`@` (pause a listing) | `Alt`+`@` |

The CoCo has no `{`, `}`, `|`, `` ` `` or `~`, so those type nothing.

With the [PKB2 keyboard firmware](https://github.com/BlairLeduc/picocalc-pkb2)
in the PicoCalc, `Shift` works with every key as the CoCo's does, the
arrows included, and the keyboard is read 60 times a second instead of
30. The emulator finds it by itself. To try it in BASIC, open Setup with
`F4`, set `ARROWS` to `KEYS`, and return with `Esc`; type a few
characters, then hold `Shift` and tap Left: the line is erased. The stock
firmware works too, without `Shift`+← and `Shift`+→.

Use the following keys for the emulator itself:

| | |
|---|---|
| the emulator's menu | `Alt`+`M` |
| a menu page, then back to the CoCo | `F1` Tapes, `F2` Disks, `F3` Snapshots, `F4` Setup, `F5` Cartridge |
| help: these keys | `Alt`+`H` |
| the About page | `F10` |
| pause | `Alt`+`P` |
| soft reset: the CoCo's reset button (a warm start, program kept) | `Alt`+`K` |
| hard reset: power off and on (a cold start) | `Alt`+`O` |

A page opened with a function key or `Alt`+`H` goes back to the CoCo
when you leave it. In the menu the arrows move, `Enter` chooses, left
and right change a value, and `Esc` goes back a page, or to the CoCo
from the main page. The row at the bottom names the first problem the
emulator has found, if there is one, and the title row shows the
battery's charge. *Exit to shell* returns to the
[PicoCalc shell](https://github.com/BlairLeduc/picocalc-shell) when UF2
Loader started the emulator; otherwise the same row is *Power off*,
which turns the PicoCalc off a few seconds later.

**The lines above and below the screen.** The status line, along the
bottom, shows the tape while the deck is at work, and each disk drive
while its head is loaded. The perf line, along the top, shows the
emulator's own figures: how much of the PicoCalc's first core the CoCo
takes, the slowest screen update, snapshots dropped and sound underruns.
The *Status* page turns each on or off, MEDIA for the status line and
PERFORMANCE for the perf line; the status line starts on and the perf
line off.

### Tapes

Tapes are `.cas` files in `/coco/tapes/`. With the deck empty,
`CLOAD"NAME"` loads `NAME.CAS`, and `CSAVE"NAME"` adds to `NAME.CAS`,
making it if need be. The *Tapes*
page (`F1`) puts a tape in the deck, showing each tape's first file,
rewinds it, ejects it and makes a new one.

**Fast tape** is on unless you turn it off on the *Setup* page. With it
on, a load takes a fraction of a second. With it off, the CoCo reads and
writes the tape's signal, as a real one does, and the emulator runs as
fast as it can while the tape plays, without sound. A few titles load
through a loader of their own and need fast tape off.

### Disks

Choose DISK CONTROLLER for the cartridge on the *Cartridge* page (`F5`), with
`disk11.rom` on the card, and Disk Extended Color BASIC starts. The *Disks* page
(`F2`) puts an image in a drive: left and right choose the drive, 0 to
3, Enter opens a folder or inserts an image, Backspace goes up a folder,
and `Shift`+↑ and `Shift`+↓ page through a long list. `Tab` moves to
the buttons under the list, which empty the drive and make a new disk,
which `DSKINI` then formats: as on
a real CoCo, a blank disk gives `?IO ERROR` to `DIR` and everything else
until `DSKINI 0` (for drive 0) has formatted it. A
CoCo SDC card's tree can be copied into `/coco/disks/` whole.

Tandy OS-9 Level One and NitrOS-9 Level 1 boot from their disks with
`DOS`. Turn on the MC6847T1 on the *Setup* page (VDG) for OS-9's true
lower case.

### Cartridges and the Multi-Pak

The *Cartridge* page (`F5`) connects one cartridge, or a Multi-Pak with
four slots, each its own row, and the front switch, which chooses the
slot that starts. A cartridge is ROM CARTRIDGE, whose ROM row takes an
image from `/coco/carts/`, or one of the cartridges below. Under the
cartridge, or the slot last chosen, are its settings: the disk
controller's drive sounds (SNDS), the Orchestra-90's stereo and filter.
`Enter` on the cartridge or a slot goes into its settings and `Esc`
comes back out. They take effect at once; a change of cartridge is marked `*` and
takes effect with *Apply and restart*:

| In a slot | What it is | Needs |
|---|---|---|
| DISK CONTROLLER | the RS-DOS disk controller | `disk11.rom` |
| XT-RTC CLOCK | the DS1216 SmartWatch, for OS-9's `clock_bb` (Multi-Pak only) | nothing |
| SPEECH/SOUND | the Speech/Sound Cartridge | `pic-7040-510.bin`, `sp0256-al2.bin` |
| ORCHESTRA-90 | the Orchestra-90 CC, in stereo | `orch90.rom` |
| RS-232 PAK | the Deluxe RS-232 Program Pak | `rs232.rom`, for its terminal program |

The RS-232 pak's line is the PicoCalc's USB-C connector, at the rate and
format the CoCo sets. OS-9's drivers want the pak in slot 1. The
SmartWatch's time comes from the PicoCalc shell's clock, or from a
DS3231 on GP4 and GP5 if the board has one, and is 1 January 2000
otherwise.

*Apply* turns the CoCo off and on again as the new machine; the program
in memory is lost. To start as that machine every time, choose *Save
settings* afterwards.

### Snapshots

The *Snapshots* page (`F3`) saves the whole machine to one of four slots
in `/coco/snaps/`, and loads it back, with the tape and the disks that
were in. Loading one powers on as the machine that saved it, so the ROMs
and cartridges it needs must be on the card. Choose a slot with Up and
Down and press `Enter` to load it; `Tab` reaches *Save* and *Delete*.
Each slot shows the day it was saved if the PicoCalc knew the date then,
from the shell's clock or a DS3231.

### The joystick and game layouts

The CoCo's joysticks are analogue, and the PicoCalc has none. The
*Keys* row of the *Setup* page (`F4`) puts a keyboard joystick on the
arrows, with `]` as fire: `R DIGITAL` and `L DIGITAL` push a stick to
its ends and back to the centre, and `R ANALOG` and `L ANALOG` move it
while a key is held and leave it there, as a mouse moves a pointer.
Most games read the right stick.

Further layouts are text files in `/coco/keymaps/`, one key a line:

```
# a game that moves on A Z , . and fires with Space
name  = MYGAME
up    = A
down  = Z
left  = ,
right = .
tapes = mygame
```

On the left is a PicoCalc key: `left`, `right`, `up`, `down`, `space`,
`enter`, `backspace`, `tab`, `del`, `esc`, or any single character. On
the right is a CoCo key, `A`-`Z`, `0`-`9`, `@ : ; , - . /`, `ENTER`,
`CLEAR`, `BREAK`, `SHIFT`, `SPACE`, `LEFT`, `RIGHT`, `UP`, `DOWN`, or a
joystick's line, `JR-LEFT` to `JR-FIRE` for the right stick and
`JL-LEFT` to `JL-FIRE` for the left. `name` is what the menu shows. The
optional `tapes`, `disks` and `carts` lines name files, separated by
commas: putting one of them in chooses the layout. A file that does not
parse is left out, and the menu names the file and line.

### Settings

At power-on the emulator reads `/coco/coco.ini`, if the card has one.
Each line sets one thing, and anything the file leaves out keeps its
default. This file sets the common ones to their defaults:

```
# /coco/coco.ini
basic       = extended   # or color
ram         = 64         # 4, 16, 32 or 64
cart        =            # rsdos, ssc, orch90, rs232, a file in carts/, or mpi
slot1       =            # with cart = mpi: slot1 to slot4, as cart, or smartwatch
mpi_switch  = 4          # the Multi-Pak's front switch, 1 to 4
volume      = 8          # 0-8
layout      = standard   # or a layout's name, as the Setup page shows it
fast_tape   = on
vdg         = 6847       # or 6847t1, for true lower case
artifacts   = simple     # off, simple or full
artifact_phase = blue    # blue, red or random
background  = dark       # or black
disk_sounds = on         # the drives' steps and motor
stereo      = on         # the Orchestra-90's two DACs, one in each ear
orch90_filter = on       # the Orchestra-90 through its jacks' filter, or raw
boot_tape   =            # a tape in /coco/tapes/, in the deck at power-on
boot_disk   =            # a disk in /coco/disks/, in drive 0; boot_disk1-3 too
perf        = off
status      = on
```

Upper and lower case are the same, and `#` starts a comment. A line that
is wrong is skipped and the rest are used; the menu's bottom row names
the first problem. *Save settings* on the menu's first page writes what
is in force, editing the file in place: a line it changes keeps its
place and its comment. With no file on the card, it makes one.

### About

The *About* page (`F10`) shows the firmware's version, the board, the
chip and its clock, and whether each ROM in `/coco/roms/` was found.

## Related

pico-atom, an Acorn Atom emulator, and pico-oric, an Oric emulator, for
the same hardware by the same author, under the same licence. The MC6847
and the architecture are pico-atom's; the PicoCalc drivers, the menu and
the AY-3-8912 pico-oric's.

## Licence

GPL-3.0, in [`LICENSE`](LICENSE), except the material
[`THIRD-PARTY.md`](THIRD-PARTY.md) lists. The ROMs are not covered by it.
