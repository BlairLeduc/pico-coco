# Milestone log

What each milestone verified, on which board, on what date, and what was
not checked, newest first. `design.md` §17 holds each milestone's scope
and done-when criteria; this file keeps the full record (EL §14.3).

## The menus redesigned, and the keyboard with PKB2

On branch `menus`, to 2026-12-18 (`docs/menus.txt`; `design.md` §11.1,
`hardware-notes.md` §6.4). On the owner's Plus 2 W, in a PicoCalc with
PKB2 keyboard firmware, the UART0 build.

- **The keyboard, over SWD**, 2026-12-17, 20 s at a time at the prompt,
  scrolling and in PMODE 4. The longest poll and polls a second: without
  PKB2 support, the control, 4.9 ms and 30; with the bitmap read at
  every poll (#28), 17.9 ms and 30; from the FIFO alone, 4.9 ms and 60;
  the same with a direction simulated as held, 17.9 ms and 59. The last
  two presented 59.8 to 59.9 frames a second.
- **By the owner's hands**, 2026-12-18, at `188734d`, the screen and the
  counters recorded (`out/pkb2/`, not committed), `ARROWS` at `KEYS`:
  Shift+Left erased a line, Left a character, a program line typed at
  speed arrived whole, and Up and Shift+Up each gave one character
  however long they were held, as the CoCo has no repeat. 326 events,
  none lost, no I²C errors, no direction left down. The longest poll was
  27.8 ms, two events and the bitmap together, and four frames were
  dropped in 15 s of typing and holding.
- **The bitmap kept to a poll that read no event**, at `92b3180`, and
  the owner typing and holding chords again the same day: 708 events,
  none lost, no I²C errors, the longest poll 17.9 ms, nothing left down,
  and one frame dropped in the recording.
- `test_pkb2` fails with each of these planted: the bitmap read after
  events in the same poll, after one event, and a bitmap that is due put
  off by each event. The host suite passes, 46 of 46, and the UART0 and
  release builds are clean.
- **The menus**, 2026-12-18: Tab and Shift+Tab between Setup's groups
  work, by the owner's report, and the owner tried all the new pages on
  the board and reported no fault.

**Not checked:** the new keyboard code on a board with the stock keyboard
firmware; the release build on a board; which of the pages' commands the
owner ran.

## M16: the release

On branch `m16`, 2026-11-25 to 2026-11-28 (`design.md` §17, §12.6).
**Done: built, checked on the host, and checked on the owner's two
boards.** Of §17's row: the README, attribution, Page Up and Page Down
in the Disks page's list, the release build on a second board, the
owner's Plus 2, and a fresh card set up from the README alone (all
2026-11-28 for the last two).

- **The README** rewritten for someone setting up a card: the ROMs by
  SHA-1 and which are needed, the build and flashing, the card's
  folders, the keys, tapes, disks and OS-9, the cartridges and the
  Multi-Pak, snapshots, the joystick and layouts, and the settings file.
  Each claim was checked against the source on 2026-11-25: the menu's
  labels (`menu.c`), the settings' keys and defaults (`settings.c`), the
  layouts' key names (`keymap_picocalc.c`) and the tape trap's rules
  (`tapeio.h`).
- **Attribution.** `sp0256.c` carries two tables from Zbiciak's SP0256
  model, BSD-3-Clause by way of MAME, and pointed at `THIRD-PARTY.md`,
  which had no entry for them; one was added, with the licence's text,
  which the PIO UART programs' entry now shares, since both are in the
  firmware. Entries were added too for MAME as a tool (its files fetched
  into `reference/mame`, `sp0256.cpp` linked into `test_sp0256` alone,
  MAME 0.289 run for `test_tms7000`'s trace) and for Westcott's
  public-domain AY amplitudes. The tree was searched for `Copyright`,
  `SPDX`, `verbatim` and `MAME`; nothing else is another's.
- **Page Up and Page Down** in the Disks page (the owner, 2026-11-24):
  Shift+Up and Shift+Down move the selection and the list a screen
  each, the selection keeping its row, and stop at the ends
  (`menu.c`). Checked on the owner's Plus 2 W, 2026-11-25, in the
  release build at `9d10ea0` started from the card by UF2 Loader: the
  owner paged the disk selector both ways.
- The release build, `-DPICO_COCO_UART=OFF`, is clean: 289,836 text,
  427,652 bss.
- **The PWM's quantisation, noise-shaped** (the owner's report,
  2026-11-28: the Orchestra-90 had noise and static; `design.md` §10,
  `hardware-notes.md` §5.12). On the host the overture at the board's
  36,621 Hz matched MAME's recording band for band, within 3 dB from
  60 Hz to 24 kHz, the bus at 0 and neither ear clipping; the audio
  path was unchanged since M18. The fault was `audio.c` truncating each
  sample toward zero to 11 bits, after the volume. The queue now holds
  samples and the refill shapes each of a frame's two periods
  (`pwmshape.h`): second order, half a code of dither, the error fed
  back clamped. Modelled on the overture at volume 4, the error below
  4 kHz fell 39 dB and from 4 to 10 kHz 10 dB. `test_pwmshape` (new)
  and `test_audio_port` (its exact words replaced by a frame's two
  periods averaging to the sample within 2 codes, and a check that each
  period is shaped) pass, with their controls failing; planted, each
  failed: the error's clamp removed, the dither dropped, the second
  term dropped, the error's sign flipped, both ears on one state, a
  frame's second period copied from its first, the mute ignored, the
  volume ignored. The host suite passes, 44 of 44. The release build
  is 290,092 text, 427,672 bss, 264 and 20 bytes more; `audio_irq`
  stays in SRAM with the shaper inlined and no calls. On the owner's
  Plus 2 W, 2026-11-28, the UART0 build at the BASIC prompt with the
  RS-232 pak and the disk controller fitted: core 0 26.8% busy against
  25.9% for the build without the shaper in the same sitting, neither
  with underruns or late refills (`out/m16/shape/`). Heard on the
  device by the owner, 2026-11-28: "much better".
- **The Orchestra-90's jacks' network** (`design.md` §12.10, §18; the
  owner's report, 2026-11-28, of interference across the voices in
  MASH2 from orc41.dsk, and Tandy's schematic E, now in `docs/`).
  Rendered on the host from the disk through the Multi-Pak, MASH2's
  player writes at 6,884 Hz with interrupts masked, never wraps, and
  its images stood 15 dB under the music. The network from the
  schematic, a band-pass, now filters the cartridge's sound and not the
  bus (`cart_net`, `pcm.h`), with `orch90_filter` and the Setup page's
  ORCH-90 row to compare. `test_orchnet` (new) holds it to the parts
  within 0.25 dB from 50 Hz to 3.5 kHz; planted, each failed: the
  side's correction with one sign in both ears, the beside not stamped,
  a2's K^2 term's sign flipped, the Q8 not rounded back. The host suite
  passes, 45 of 45, test_settings with the new key. The release build
  is 291,484 text, 427,768 bss. On the owner's board, 2026-11-28, the
  UART0 build designs the host's coefficients exactly; at the prompt
  core 0 30.4% busy, no underruns or late refills, with four
  cartridges in the Multi-Pak (`out/m16/orchnet/`). Heard on the
  device by the owner, 2026-11-28, MASH2 from orc41.dsk: "really really
  good"; the owner confirmed C12 and C14 as 0.047 uF from the sheet.
  Core 0 67% busy while it played, the owner's reading of the perf
  line, with four cartridges fitted; 65% with the Setup page's RAW in
  the same sitting, the owner's control, so the network costs about two
  points. Mono costs the same as stereo, raw or filtered: the pcm makes
  both ears and runs both copies of the network whichever way the port
  drains it.
- **A whole song on the device** (2026-11-28, the owner's board, the
  UART0 build, four cartridges in the Multi-Pak, orc41.dsk in drive 0;
  `out/m16/mash2/run.log`). The commands typed over the UART: D, R
  MASH2, S, P. Through the song's 172 s, every five-second line: no
  underrun samples, no late refills, no late fields; core 0 67.0-67.6%;
  the queue never under 513 of 1,024. The disk's reads, before it, cost
  67 samples (1.8 ms) as core 0 parked for the card, as every disk load
  does. **Found:** at the Orchestra-90's menu core 0 was 91% busy, and
  96% after the song, with no underruns but little headroom. The menu
  leaves the multiplexer on the cartridge and strobes the keyboard at
  $FF02 on every pass; with the Speech/Sound Cartridge fitted, each
  PIA0 write brought its TMS7040 up to the tick while the bus heard the
  cartridge. Only PIA0's control registers can move the bus, so only
  they now do (`io_write`). On the host, 3,000 fields of the menu with
  the SSC fitted took 155 ms against 238 ms, 147 ms without it; the
  host suite passes, test_ssc's speech unchanged. On the board, the
  same menu at 52.1% (`menu-after2.log`).
- **The release build with all three** (2026-11-28): `-DPICO_COCO_UART=OFF`
  at `41b74a5`, copied to the owner's card as `bin/coco.uf2` (SHA-1
  `9df91a51...`, the card's copy checked against the build) and started
  by UF2 Loader on the owner's **Plus 2**, a second board beside the
  Plus 2 W that the probe is on: §17's second board. The owner played songs in the
  Orchestra-90, heard BASIC's `SOUND` and `PLAY` still correct with the
  shaped PWM, and read core 0 at 53% at the Orchestra-90's menu with the
  perf line on.
- **The owner's review of #27** (2026-11-28): the ORCH-90 row stepped
  the same way for left and right; now right and Enter step on and left
  back (`menu.c`). And the network's memory survived a restart, ringing
  the last song out as a thump after a power-on or a restored state;
  now its next run starts at rest on its own input, primed rather than
  zeroed, as the DACs keep their latches through RESET and zeroing made
  a worse step (14,105 LSB against the ringing's 6,552, `test_orchnet`).
  The same when the network resumes after RAW. The row checked on the owner's
  Plus 2 W at `8d9d78a`: six presses logged, stepping on and back in
  turn (`out/m16/review/menu.log`).
- **A fresh card from the README alone** (the owner, 2026-11-28, the
  Plus 2, the release build at `41b74a5`): a card made from scratch,
  `coco.ini` as the README gives it, the ROMs in `roms/`, the other
  folders made and left empty. A BASIC program typed, saved to a new
  tape with `CSAVE`, `NEW`, and loaded back with `CLOAD`; a new disk
  made on the Disks page, `DIR` giving ?IO ERROR until `DSKINI 0`
  formatted it, as a CoCo does with a blank disk; then `DIR`, a program
  `SAVE`d, `NEW`, and `LOAD`ed back. Findings for the README, left
  unchanged during the test: `sounds/` is called optional without
  saying that the drives are synthesised without it or where
  `step.wav` and `motor.wav` come from; and a new disk is said to be
  formatted by `DSKINI`, not that nothing else reads it until then.

**Not checked:**

- A Pico 2 W, and the default UART1 build, on any board: the owner's
  boards are a Plus 2 W and a Plus 2.

## M19: the Deluxe RS-232 Program Pak

On branch `m19`, 2026-11-25 (`design.md` §12.11, §12.5, §17, §18).
**Done: built, checked on the host, and checked on the owner's board.**
Of §17's row: the 6551's registers settled from a primary source; the
pak's terminal program and NitrOS-9's serial port exchanging bytes with
the host, on the host and on the device. The owner gave the pak's ROM
the same day; it matches MAME's SHA-1.

**Settled first.** The 6551 from Synertek's SY6551 data sheet (the
1981–1982 Data Catalog, pp. 3-169 to 3-176, from bitsavers): the
registers, both resets, the fifteen rates and the frames. The pak from
MAME's `coco_rs232.cpp` (fetched at the pinned commit with the 6551's
`mos6551.cpp`, as tools): $FF68–$FF6B, /IRQ on CART, a 4 KB ROM on CTS,
CRC-32 $D990E1F9, SHA-1 `3fad25f3…`. The two OS-9 drivers, read off
their disks: NitrOS-9 3.3.0's `sc6551` (source) and Tandy 2.01's
`ACIAPAK` (its bytes) both hook D.FIRQ, enable PIA1 CB1 on a falling
edge and write $03 to $FF7F.

**Built.** `acia6551.c`, a character at a time in oscillator ticks.
`CART_RS232`, one in the port, its chip `port.acia`, its ROM known by
SHA-1, its /IRQ the CTS slot's CART line to CB1 (`coco_cart_line`).
Save states version 4, with the 6551's section and its rings; versions
1 to 3 still load. On the board: `serial.c`, UART0 on GP0/GP1 at the
guest's format, its interrupt on core 1 and two 1 KB rings, core 0
moving bytes between fields; the UART0 development build's log moved
to a PIO UART on GP2/GP3 (`piouart.c`); RS-232 PAK on the Machine
page, `rs232` in the settings, `rs232.rom` read from `/coco/roms/` if
there; the About page says whether it is.

**Checked on the host**, 2026-11-25. `test_acia`: every rate of the
table to its tick, eight formats' frames, TDRE and back-to-back
characters, the transmitter off, DTR off and break, both interrupts,
RDRF, overrun, seven bits, the programmed reset, echo. `test_rs232`,
with a test ROM of its own, no Tandy ROM: 32 characters echoed by a
FIRQ handler, in order and no faster than 9600 baud; the pak in a
Multi-Pak slot other than CTS raising nothing until $FF7F selects it; a
save state taken with characters in flight running on alike in another
machine, and refused by a machine without a pak; RESET. `test_os9`:
NitrOS-9's `sc6551` and `t2_sc6551`, loaded at the shell from its 720K
disk, and Tandy's `ACIAPAK` and `T2` from 2.01's configuration disk in
/D1, each with the pak in slot 1 and the controller in slot 4: `ECHO
…>/T2` reaches the host, and `LIST /T2` shows the host's line; the
controls, the pak in slot 2, hear nothing. All 43 host tests pass.

**Found.** MAME withdraws the 6551's IRQ when its source is disabled;
the sheet clears it only by a status read. With MAME's, Tandy's ACIAPAK
sent one character and hung: it disables the transmitter's interrupt
just after one is raised, and the FIRQ that follows is claimed by no
6551, so nothing clears PIA1's flag. With the sheet's, it runs. And
NitrOS-9's keyboard gives '_' for CLEAR and '-', so Ctrl and '-' on the
PicoCalc; SHIFT and the up arrow, Color BASIC's '_', is $1C to OS-9.

**Planted**, one at a time, each failed: the stop bit left out of the
frame; IRQ withdrawn on disable (`test_acia`, and `test_os9`'s Tandy
run); RDR's read leaving RDRF; the idle transmitter's interrupt not
repeated; CART from any slot (`test_rs232`, `test_os9`'s controls); the
receive ring left out of the save state; RESET not reaching the 6551.

**The pak's program on the host**: from Extended Color BASIC, `EXEC
&HC000` shows its menu (V-1.00.00, 300 baud, 8N1); BREAK starts its
terminal, which sets the 6551 to control $16, command $09; a line from
the host shows, and keys typed go out (`test_rs232`). An LF from the
host is drawn as the cursor moving down once the next character comes,
which is the program's; a host terminal sends CR alone, as a CoCo
expects.

**On the board**, 2026-11-25, the UART0 build on the owner's Plus 2 W,
the PicoCalc's USB-C connector to the Mac's CH340 port (`out/m19/`):
- the log over PIO on GP2/GP3 carried the banner, the ROM list and the
  heartbeats, and `uart-type.sh`'s `PRINT 2+3` typed through it and
  answered 5;
- a Multi-Pak with the pak in slot 1 and the controller in slot 4, the
  switch at slot 1, `rs232.rom` on the card: the pak's program from
  `EXEC &HC000`, its terminal at 300 baud showing the Mac's line and
  sending `HI MAC` typed on the PicoCalc; then at 19,200 baud, its
  fastest, twelve 40-character lines sent back to back from the Mac,
  528 characters, every line shown whole, and `QUICK` sent back;
- the switch at slot 4, NitrOS-9's 720K disk booted from Disk BASIC:
  `sc6551` loaded, `T2_SC6551.DD` typed by the owner with Ctrl and '-'
  for its underscore, which OS-9 took; `ECHO HELLO FROM NITROS9>/T2`
  reached the Mac at 9600 baud, and `LIST /T2` showed the Mac's line,
  ended by ESC.

**Found on the board.** The card's ROMs are read at boot, so a ROM
copied onto the card while the board runs is not found until it
restarts: the pak was fitted without its ROM and `EXEC &HC000` ran into
an empty window. It is how every cartridge ROM has behaved since M9;
the Machine page's Apply then needs the menu's SAVE to survive the
restart. `uart-type.sh` cannot type OS-9's underscore: Ctrl and '-' is
$1F, which the firmware takes as its pause request.

**Not checked.** Tandy's ACIAPAK on the device (on the host only);
rates below 143 baud, which the UART cannot make at 150 MHz; break;
parity and seven-bit formats on the device; MAME running the same
software, as no session was traced.

## M18: the sound cartridges

On branch `m18`, 2026-11-24 to 2026-11-25 (`design.md` §12.5,
§12.9, §12.10, §17, §18). **Done: built, checked on the host, and
both cartridges checked on the owner's board**, the Speech/Sound
Cartridge with The Interbank Incident speaking, and the Orchestra-90
playing its overture. Of §17's row: the registers settled from a primary
source (the cartridge's manual), the TMS7000 core held to MAME's, the
AY's tests from pico-oric passing, the Orchestra-90 held to XRoar's by
the trace diff and the audio test, and the speech held to MAME's; The
Interbank Incident speaking on the device is the owner's to check.

**Settled first.** The Speech/Sound Cartridge is a TMS7040 with its
own 4 KB mask ROM, 2 KB of RAM, an AY-3-8913 and an SP0256-AL2, reached
through $FF7D and $FF7E alone (the manual, as toolshed's `casm` help
carries it; MAME 0.289's `coco_ssc.cpp`). Its firmware does the text to
speech, so the owner chose to model the TMS7040 (2026-11-24), and gave
the two ROMs, which match MAME's SHA-1s.

**Built.** The Orchestra-90 as `CART_ORCH90`, known by its ROM's SHA-1,
its DACs at $FF7A and $FF7B beside the multiplexer. `tms7000.c`, from
TI's data manual (SPND001C): every opcode, Timer 1, the interrupts.
`ay8912.c` from pico-oric, its output to a sink the board defines.
`sp0256.c`, the microsequencer, Zbiciak's field table and the 12-pole
filter, from the AL2's mask ROM. `ssc.c`, the board: the 7040's ports,
the RAM, BUSY, the reset, LRQ on INT1, the two chips mixed into the
multiplexer's cartridge input. `CART_SSC`, one in the port, its ROMs in
the pool; on the device a slot choice, SPEECH/SOUND, its ROMs found on
the card by SHA-1 (`romset.c`, `roms/README.md`). Save states version
3, with the cartridge's section; 1 and 2 still load. Tools:
`tools/mame/trace-ssc.sh` and `ssc-trace.lua` (MAME driven and traced),
`tools/mame/fetch-mame.sh` (MAME's files at a pinned commit, for the
SP0256's oracle).

**Checked** (host, 2026-11-24/25):

- The Orchestra-90: the trace diff with `-cart orch90` agrees with
  XRoar for all 1,990,930 of our instructions through 600 fields;
  `test_audio` holds every sample with its DACs to the model; with the
  ROM, S, ENTER, P, ENTER plays the William Tell Overture, its pitches
  against MAME's recording 412/414, 276/276, 138/138 Hz.
- The TMS7040 (`test_tms7000`): 191 opcodes' cycles as Table 6-3; the
  firmware replayed against MAME's trace given the same 43 bytes,
  961,982 instructions agree, and the registers and register file at
  the end. Two differences from MAME taken from the manual: NOP 4
  cycles, BTJOP and BTJZP one more than ANDP.
- The AY (`test_ay8912`): 5.1 million samples equal to the cycle model;
  averaged tones (below period 7 at 1.79 MHz) within 374 of 32,767
  through a 64-sample average.
- The SP0256 (`test_sp0256`): all 64 allophones, alone and run on, and
  COLOR COMPUTER, 798,000 samples equal to MAME's `sp0256.cpp` built in
  as a tool, LRQ and SBY with them. MAME 0.289 itself runs the chip at
  9.29 kHz (divider 336); MAME's source corrected it to the datasheet's
  10 kHz in August 2026. Against MAME 0.289's recording the manual's
  COLOR COMPUTER starts within 1.3 ms of MAME's, at its pitch times
  312/336 (108.7 Hz against 101.0).
- The cartridge in a CoCo (`test_ssc`): the manual's own BASIC program
  speaks I CAN TALK, heard only with the multiplexer on the cartridge;
  $FF7D's reset; beside Disk BASIC in a Multi-Pak; a save state taken
  mid-sentence restored into a machine saying something else runs on
  alike; skipping and stepping end alike.
- The Interbank Incident (IBANK0 to 2, Disk BASIC in slot 4, the
  cartridge in slot 2) boots OS-9, asks whether the cartridge is
  fitted, resets it, and plays its sound effects through the AY
  (commands $9F and $DF) once a joystick has answered its questions and
  chosen characters; its speech comes later in play than was reached.
- Cost on the host (3,000 fields of BASIC): +13% with the cartridge
  idle, +58% while it speaks, after the skipping (+86% and +87%
  before).

**On the board** (the owner's Plus 2 W, UART0 build at `2f7d697`,
2026-11-25, `out/m18/dev/boot.log`, `ssc.log`, `talk.log`): both ROMs
recognised on the card by SHA-1; SPEECH/SOUND chosen on the Machine
page over the UART, the machine restarted with it; the manual's
program, typed over the UART and looped (a line waiting for the
speaking bit, then `GOTO 30`), spoke I CAN TALK through the PicoCalc's
speakers, which the owner heard and judged as they remember the real
cartridge. Core 0, against the same machine with the disk controller
in the same sitting: 25.0% busy without the cartridge, 27.8% with it
idle, 41.0% while it speaks (headroom 4.20x, 3.71x, 2.48x); no late
fields, no slips, no audio underruns or late refills over 300-field
windows while it spoke.

Then The Interbank Incident, played by the owner on the board, the
Multi-Pak with the cartridge in slot 2 and Disk BASIC in slot 4: its
music and speech heard, both too quiet against the disk's sounds. The
mix's weights were doubled, its peaks bent above a knee rather than
clipped (`ssc_mix`, `test_ssc`'s mix, which needs no ROMs; planted:
the first weights, and a hard clip for the knee), and the owner judged
the new build well balanced with the disk's sounds (2026-11-25). A
lock-up after answering YES to the cartridge's question was the board
restarted without it: the Machine page's Apply is not saved until the
menu's SAVE, and the game waits for a cartridge that is not there, as
it would on a CoCo; read over SWD from the running machine (no
Multi-Pak, the disk controller alone, the cartridge's state zero).

**Planted**, each failed: in `test_tms7000`, ten (the subtraction's C,
SWAP's C, RRC, the prescaler, DECD's Z, BTJZ, IOCNT0's flags, an
interrupt's status, RETS, and JP ignoring N, which only the oracle
saw); in `test_sp0256`, a delta not sign-extended, the noise's taps,
LRQ, the pitch interpolation and JSR's return (one coefficient off by
one passed: the AL2 never uses it); in `test_ssc`, a lost noise
register and a lost RAM in the save state, a skip 8 cycles long, a
settled pulse a sample long, and a pass with an interrupt taken for a
cycle; in `test_audio` and `test_cart`, the Orchestra-90's right DAC,
its bus update and another kind taking its writes.

The Orchestra-90 made a Machine page choice at the owner's word, the
same day: ORCHESTRA-90 and `cart = orch90`, its ROM `orch90.rom` from
`/coco/roms/` by SHA-1, as the Speech/Sound Cartridge's are, where it
had been a cartridge image in `/coco/carts/` (still known there). The
About page's ROM rows, which had shown five of the six images, now
show BASIC's four and a row for the two cartridges. Host tests and the
three firmware builds pass; the board scans `/coco/roms/` and names
`orch90.rom` missing until it is copied there. Once the owner had
copied it, chosen ORCHESTRA-90 on the Machine page and played the
William Tell Overture (S, ENTER, P, ENTER), they judged its volume good
and its sound as they expect of the cartridge (2026-11-25). Its cost on
core 0 while playing was not measured.

The Orchestra-90 in stereo, at the owner's word the same day
(`design.md` §12.10): the pcm's side channel, each ear held to the
model to 1 LSB by `test_audio`, which runs each Orchestra-90 script
again in stereo (8.7 million samples in all; the ears swapped differ by
22,487); planted, each failed: the ears swapped, a change of the side
alone not stamped, the side set without the pcm brought up to it, and
the ears' DC blockers not seeded from the mono's. `stereo = on | off`
and the Setup page's STEREO row (`test_settings`). On the board,
(`out/m18/dev/stereo.log`, `stereo-ctl.log`), the overture over the
UART: core 0 57.5% busy while it plays against 52.9% for the build
before stereo (5ad0151) in the same sitting, both 24-25% before it was
fitted; no late fields or underruns. Static memory 6.5 KB more (the
ears' buffers).

The owner listened to the stereo build on the board and judged that it
sounds great, and with STEREO off that it sounds as the mono did
before (2026-11-25).

**Not checked.** Headphones apart from the speakers (not said); The
Interbank Incident played to its end. The status
bit for a sound in progress is a stand-in for an analogue detector; the
mix of the AY and the SP0256 is an estimate (§18).

## M17: the cartridge port, the Multi-Pak and the SmartWatch as a cartridge

On branch `m17`, 2026-11-24 (`design.md` §12.5, §12.7, §12.8, §17,
§18). On the owner's Plus 2 W, the UART0 build. **Built, and checked
on the host, over the UART and by the owner on the panel; done** by
§17's row: the move changed nothing the tests and the trace diff see,
`test_mpi` bites, Disk BASIC in a Multi-Pak agrees with XRoar's
instruction for instruction, and Tandy OS-9 2.01 boots with the
controller in a Multi-Pak and reads and sets the date through
`clock_bb` with the SmartWatch in slot 4, on the host and the device.
Save states with a Multi-Pak were added to the milestone and checked
over the UART, not by the owner on the panel.

**Built.** In the core: `cart.h` and `cart.c`, the port as one
interface, an enumeration of kinds and a union of their states with no
function pointers, so that `coco_copy` and a save state still take a
machine whole; the ROM cartridge and the RS-DOS controller moved behind
it (`rsdos.c` acts on its slot, and the port reaches the WD1793 by
`coco_disk_fdc`); the Multi-Pak, Tandy's 26-3024 as XRoar's `mpi.c`
has it, four slots and $FF7F, CTS and SCS to the slot selected, the
rest of the I/O page to all, CART from the CTS slot, NMI and HALT from
any, RESET to the switch; one RS-DOS controller at most, its chips the
port's; and a 32 KB pool for the slots' ROMs, `COCO_CART_POOL`, each in
a power-of-two room mirrored by the page table. The SmartWatch became
a kind, `CART_SMARTWATCH`, on its slot's SCS at $FF58–$FF5F, for
`clock_bb` alone; the `smartwatch` setting (now retired: read and
ignored), its Setup row, the chip at $FF78 and `clock_tc3` went (the
owner). In the port: `carts.c`, one description of the port for the
boot, the Machine page and snapshots, core 1 reading each slot's ROM
straight into the machine's pool, which `coco_init` now leaves alone
(no second copy, the owner's choice); `cart = mpi`, `slot1` to `slot4`
and `mpi_switch` in the settings; the Machine page's MULTI-PAK with
four SLOT rows and the SWITCH, and in place of its help text what the
selected choice is (an image's ROM size, "32K AVAILABLE FOR ROMS", the
room the slots take, "SLOT 3: NO ROOM: 32K FOR ALL"). The pages call
the controller DISK CONTROLLER and the SmartWatch XT-RTC CLOCK (the
owner; §12.7 and §18 say why). The status line no longer names the
cartridge, and shows the tape only while it works. Save states are
version 2, with a port section; version 1 still loads. Tools:
`os9-clock.py` puts `clock_bb` in OS9Boot, `fetch-os9.sh` makes
`OS9-L1V201M-BB.DSK`, and `coco-trace` and `trace-coco.sh` take
XRoar's Multi-Pak options. The UART passes the arrows, $B4–$B7, so a
board run can drive the menu.

**The move** (host). A per-field hash of RAM, the CPU, the cycle count
and the clock over 8,253 fields (Disk BASIC with `DIR`, NitrOS-9 and
Tandy OS-9 2.01 booting, a ROM cartridge starting) was identical before
and after, and so were the disks written and the 150-field log.

**The Multi-Pak** (host). `test_mpi`, with no ROM, holds each line of
the routing table, the register read back, RESET, the pool and the one
controller; six planted bugs each failed it, one only after a test was
added (the lines worked out again from one slot alone passed until a
disk was put in while another slot held SCS). `test_cart` starts a
cartridge from slot 1 at field 145, not with the switch at an empty
slot, and boots Disk BASIC from slot 4 and from slot 3, there
formatting a disk and reading 68 granules free. `test_os9` boots the
`clock_bb` disk with the controller in slot 3: with the SmartWatch in
slot 4 `DATE T` gives the host's date and SETIME sets it; with none, or
with it in slot 2, there is no date.

**The trace diff** (host, XRoar 1.13). Through 300 fields of boot,
every instruction agrees: Disk BASIC in the port alone and in
Multi-Pak slots 3 and 4 (1,080,240 each), and the switch at an empty
slot (1,078,633). The control, the switch at slot 4 against XRoar's at
an empty slot, parts at Extended's `CMPX $C000`. `DIR` with no disk
parts in the port alone and in slot 3 at the same instruction, 529,899,
the WD1793's status ($05 under XRoar, $21 here): M13's controller, not
the Multi-Pak, and a row of §18. Both end in `?IO ERROR`.

**Save states** (host). Version 2 adds a 160-byte port section (the
Multi-Pak, its switch, $FF7F, and each slot's kind, ROM hash, CART line
and SmartWatch set) and slots 2 to 4's names. `test_snapshot` meets a
Multi-Pak machine with $FF7F moved and its SmartWatch set, 150 fields
on, after a load into one with both otherwise; another switch, kind or
slot ROM is another machine, and the info names the port; twelve port
fields no machine keeps are refused; version 1 files, made by taking
version 2's additions out, load with no cartridge, with one and with
the controller. Eleven planted bugs each failed it.

**On the board** (2026-11-24, `out/m17/board1.log`, `snap1.log`).
Driven over the UART: Disk BASIC from Multi-Pak slot 3 with the
SmartWatch in slot 4; OS-9 2.01 from the `clock_bb` disk with no
`TIME ?`, `DATE T` giving the DS3231's time and SETIME read back; real
time throughout. A state saved with Doodle Bug in slot 1, the
controller in slot 3, the SmartWatch in slot 4 and $FF7F written $23
(256 ms), loaded from the plain port's machine (226 ms), powered on as
the Multi-Pak, with the variable set and $FF7F as saved, and `DIR` read
the disk once SCS was back at slot 3. That state is in the card's
snapshot slot 2, which was empty. **By the owner on the panel**:
without a Multi-Pak the controller, a game and none; with one, four
games (whose refusal message was then mended), the controller and a
game switched between, the switch at an empty slot giving Extended
BASIC, and the controller in any slot.

**Not checked.** A cartridge in a slot other than the switch's started
by a program writing $FF7F; the settings file saved with a Multi-Pak on
the board (`test_settings` holds it on the host); a state saved and
loaded by the owner on the panel. No Multi-Pak, DS1216 or XT-RTC was
compared with a real one.

## The VDG's colours, the panel's curve and the dark backgrounds

On branch `vdg-colours`, from #22, 2026-11-23 to 2026-11-24
(`design.md` §9.5, §12.6, §18). The owner found orange too red and cyan
too light a blue on the panel, asked whether pico-atom's colours had
been checked (they had not: only which colour a byte selects, and the
mono levels), and then asked for an accurate recreation.

**The TV palettes, built and set aside.** A first palette from the
MC6847's voltages, with the modulator's gain as the saturation, was
built, flashed and replaced: it fed the colour differences in as Pb and
Pr, and drew the text screen's orange, which has white's luminance, as
graphics orange. The owner remembered MAME's text screen (amber on a
dark brown) better; MAME's palette is a 2019 capture of a PAL Dragon.
The model then followed the MC6847 and MC1372 datasheets, the burst for
the saturation and NTSC's decode; run at the Dragon's 90° and fitting
only the capture card's levels, it gave most of the capture's hues
within 3°. Three tables, white at 100, 115 and 130 IRE, were generated
by a script and derived again in `test_mc6847` (a planted text orange
failed it), chosen by a `palette` setting. On the corrected panel, on
2026-11-24, the owner preferred the primaries for their saturation and
found the TV palettes short of contrast; the tables, the script and the
setting were removed (commit `ca86999` has them).

**The panel.** Its gamma table is the ILI9488 sample, never tuned for
it. A temporary test page measured it by eye, first six patches at a
half (all darker than the lines), then three points a channel by
adjustment: half of full code gives about 4% of the light, the channels
alike (`hardware-notes.md` §4.12). `mc6847_curve_t` corrects every
colour drawn for it; two planted bugs, an uncurved artefact table and a
wrong slope below the quarter, each failed `test_mc6847`, the second
only after a check of the slope was added. With the correction on, the
owner went through the twelve tests three times on 2026-11-23 and moved
no patch: each matched at its gamma-2.2 code (`out/panel/run2.log`).
The test page was then removed.

**Kept.** The primaries, through the curve. `background = dark | black`
and Setup's BACKGROUND, pico-atom's choice, dark by default; and the
optional `color_` keys, one for each of the fourteen colours as six hex
digits, which the menu never shows and a save keeps as written. An
empty colour, which `#00FF00` leaves, is refused, and on a save made a
comment if no colour is in force. `test_settings` and `test_mc6847`
cover both; three planted bugs (two key names swapped, the key masks
cut to 32 bits, a refused colour left in place) each failed
`test_settings`. The host suite passes, 36 of 36; the UART0, release
and UART1 builds are clean.

Then cyan: on the panel the owner found it still too light a blue and
gave a swatch, picked on a computer display, $41AF71; it replaced
$00FFFF in `mc6847_palette`. Nine goldens changed, each in its cyan
pixels alone ($00FFFF to $42AE73, the swatch in RGB565), checked pixel
by pixel and looked at. Seen on the panel, the owner asked for more
saturation in cyan and graphics orange, and a dark orange behind the
text nearer a dark red: cyan $12AF56, orange $FF6000 and dark orange
$601400 (from $402000). Ten goldens changed, in cyan and orange pixels
alone; the dark orange is in none, the goldens drawing black
backgrounds. On the panel the dark orange was still too bright and too green:
$440400. The dark green ($004000) was then three times its luminance,
where the chip gives both black's; stepped down to $002C00 to be seen
beside it in the menu. Cyan, still short of saturation: $00B850, the
same hue with no red, a little brighter.

**Checked on the panel** by the owner, 2026-11-24, on the Plus 2 W
with the UART0 build: the primaries through the curve, the dark
backgrounds, and the four colours above, each settled by eye; the owner
may tune them further with use, through the `color_` keys or here. The
release and UART1 builds are clean.

**Not checked:** the `color_` keys on the board; anything below a quarter of the light, where the curve is
carried down unmeasured; a capture of an NTSC CoCo.

## Sea Dragon's stray dots and lines

On branch `sea-dragon`, from #21, 2026-11-23 (`design.md` §9.4, §18).
The owner saw stray dots and lines on the panel as Sea Dragon's playing
field scrolled in (1 player, level 0, music off), on both of the
archive's images. **Found on the host; the behaviour is the chip's as
modelled, and is kept** (the owner, 2026-11-23).

**Found.** `coco-corpus` was given scripted keys and a dump of every
field, both as scaffolding not committed. The game reads its keys
itself and needed each one held for 90 fields, not BASIC's two or
three. In fields 1909–2033 of the run each page flip's field drew
exactly one line part-way in another colour, green or blue, at a
different height each time. Each of the game's mode changes was traced
with the PC: the flip routine at $5874 writes $FF22 twice, the first
clearing the mode bits, and the line is drawn alphanumeric for the 14
cycles between (`design.md` §9.4). The SAM's F changes at the same
moment and takes effect as FS rises, as XRoar's SAM has it, so neither
the fetch of each line as it is shown nor Dragonfire's 1 µs delay is
involved.

**Not checked:** XRoar's picture of the same fields, since its typing
goes through BASIC's keyboard routine and the game reads its keys
itself; and a real CoCo, which the owner will try (`design.md` §18).

## The underrun as The Interbank Incident loads

On branch `audio-underrun`, from #20, 2026-11-23 (`design.md` §7.5,
§8.3, §10). The follow-up found in #20's sessions: a 64-82 ms underrun
just after the menu closed while The Interbank Incident loaded. **Found,
fixed, and checked on the host, over the UART on the owner's board, and
by the owner on the panel** (2026-11-23).

**Found.** The audio's refill interrupt now notes each stretch the
queue runs dry, and core 0 logs it with the step it was in and the
last four fields' run time, cycles, instructions, `coco_run` slices,
sound edges, PC and SAM (`audio_gap`, `audio_at`, `coco_t.slices`). In
the owner's next session: 54 gaps over a second, one a field, core 0
in the field itself for 14-18 ms of the field's 16.7, each field 4,367
instructions in 4 or 5 slices, PC at $9C0C-$9C16 with the SAM at $C08E
(64 KB, all RAM). The loop there, after the game's three questions,
waits for the right stick's button: `LDA #$FF`, `STA $FF02`, `LDA
$FF00`, `BITA #$01`, `BNE`. Not the menu, the card or the drives'
sounds: the menu was only the last thing before it. Typed in from BASIC
and EXECed, the loop alone took core 0 to 95 % busy at 541 host cycles
an instruction (`design.md` §7.5).

**Fixed.** Sampled by PC over SWD (`hardware-notes.md` §9.10), then each
change measured on that loop on the board: `before_pia`, `hs_catch_up`,
`note_video`, `coco_vdg_mode`, `coco_ram_index` and `cassette_dac` into
SRAM, 81 %; HS's place in its line from the field's start in 32 bits,
divided in hardware, and the slice's cycles likewise (`line_tick`),
74 %; HS's next change of level kept (`hs_change`), 65 %; the first PIA
rise due kept (`due_first`), **62 %**, 352 cycles an instruction. Both
caches are 0 for "work it out" after a reset, a restored state and
`coco_init`. `coco-corpus` writes each field's cost with
`COCO_FIELD_TIMES`.

**Checked.** All 36 host tests; the trace diff, 2,186,516 instructions
through boot and typing, agreeing with XRoar; the release and no-audio
builds clean. **From the owner on the panel** (2026-11-23): The
Interbank Incident played as before, R ANALOG chosen in the menu, its
questions answered (no Speech/Sound Cartridge, blue sky, two drives):
**no gap, no underrun samples**, no late refills, the queue never below
770, core 0 at most 35.5 % busy, 353 sectors read.

**Not checked:** the host could not answer the game's first question
(its stick and button through `coco-corpus` were not taken), so the
loop was found on the board, not by the archive run; other titles that
poll a PIA as hard; the 80,656 underrun samples on #19's boot, which
have not been seen since.

## The disk drives' sounds

On branch `disk-sounds`, from #19, 2026-11-22 (`design.md` §10,
§12.4, §14). The owner's request: disk drive sound effects. **Built,
and checked on the host, over the UART on the owner's board, and by
the owner on the panel**, compiling under OS-9 and playing The
Interbank Incident (2026-11-22).

**Built.** `drivesnd.c`, a voice in the PCM (`pcm_t.drive`): a step's
burst and ring, the motor's rush, synthesised, their constants in
`config.h` chosen by ear. The WD1793 leaves each type I command's step
pulses (`pulse_n`, `pulse_from`, `pulse_period`), counted as the head
is pulsed; the cartridge hands them, and the latch's motor bit, to the
voice with the PCM brought up to the writing instruction first.
`coco_disk_sounds`; `disk_sounds = on | off`, on by default; Setup's
Disk sounds row; core 0 gives the setting to the machine each field.
Then, from the owner's recordings (three MP3s of a drive reading, from
Pixabay): `step.wav` and `motor.wav` played in place of the
synthesised sounds when `/coco/sounds/` has them (`wav.c`,
`soundio.c`, `coco_disk_recordings`), and `tools/drive-sounds.py` to
cut them. The recordings are busy throughout, the drive's noise at 200
to 600 RMS, so the step chosen, at 11.013 s of the first, rises only
three to five times over it, and is raised 5.6 times with that noise;
the motor's loop is from 6.6 s of the third, raised 2.9 times.
Then, at the owner's request, the synthesised sounds fitted to the
recordings (`design.md` §10): `tools/drivesnd-analyse.py` measures the
noise between steps and the steps over it, in 39 steps and 564 windows
of noise; `tools/drivesnd-coeffs.py` turns the measurements into
`drivesnd_coeffs.h`, nine modes for a step and the noise's filter,
fitted by least squares; the voice strikes the modes, again at half 11
ms on, with a burst and the noise's swell, and shapes the motor's
noise, wandering, with two tones. The modes carry 8 bits under the
output's: without them truncation left each humming at a few tens until
it was cleared, which hid the swell from a check (below). Set beside
the recordings (`out/calib/compare.txt`): noise RMS 427 against 405;
the noise's bands, from its 1 kHz band, within 2.3 dB from 200 Hz to
8 kHz (10 kHz 3.3 dB over); a step's excess over the noise within about
4 dB a band, lightest at 1 kHz (5.9 dB against 9.8) and 3.2 kHz (4.5
against 8.6); its RMS over the noise 1,459 in its first ms against
1,038, then of the same shape, the head's rise at 11 ms and a tail of
about 150 to 30 ms.

**On the host** (Apple clang): the 36 tests pass. `test_drivesnd`,
new: the voice alone strikes a step in the first sample at or after
its pulse, three of a train of three, peaks between 2,000 and 16,000
against the guest's 32,767, and falls to 0 to the sample within 15 ms
of the last; a new train replaces the old; the motor swells (its first
27 ms under a third of the steady rush), holds an RMS between 150 and
3,000, and fades, not cut, to nothing within 2 s; turned off it is
silent at once, and on again strikes nothing of an old train. Through
the cartridge, with no ROM: on and idle, the samples equal a machine's
that never had the sounds; the motor bit is heard; a Seek to 20 at
6 ms strikes 20, the Restore 20, a Step out at track 0 none, a Step in
one; two steps written in one field are both struck; a Restore from
the head at 31, a step ahead of the track register after a Step in
without its update flag, has 31 to come, and a restored state and a
power-on drop them, the motor following the latch and the power-on
respectively; the motor stopped, or the sounds turned off, the samples
agree again. With Disk BASIC: booted and idle the samples agree; DIR
strikes exactly 17 steps, the head from track 0 to the directory's 17,
loudest 7,339, the motor heard between steps (2,188) and on while DIR
ran; RS-DOS stops the motor itself, and then the samples agree again.
`test_drivesnd --wav FILE` writes the DIR as heard, and `--sounds
DIR` plays recordings in it: with the owner's cut, DIR still strikes
17, loudest 10,337. The WAVE reader: 16-bit mono past an odd-sized
LIST chunk, 8 and 16-bit stereo mixed, a file cut short taken in whole
frames, 24 bits, three channels, 4 kHz, IEEE float and RIFX refused;
36,621 Hz plays one for one. The voice with recordings: a step's
samples in order from the sample its pulse falls in, a second step
starting it again, the motor's loop round three times, and the
synthesised step back without them. `test_settings` takes
`disk_sounds`. Planted, one at a time, each failing
`test_drivesnd`: the voice not mixed (9 failing checks), a Step's
pulse not counted (2), the stop at track 0 counted as a pulse (7), a
Seek's pulses not counted (7), the PCM not brought up before an event
(1), the motor bit ignored (4), a restored state not quietened (1), a
power-on not quietened (1), a motor fade that never ends (2), a ring
never zeroed (3), a step struck a sample late (3), a train taken while
off (1), a train left over a turn off and on (1). The power-on and the
last were missed at first, the test's Restore refused while a Seek ran
and its train over before it was turned off; both were fixed. In the
recorded path, each failing `test_drivesnd`: a step not started again
(1), the loop's last sample skipped (1), 16-bit stereo not mixed (1,
after a check for it was added), 8-bit stereo not mixed (1), a chunk's
pad byte ignored (2), a part frame kept (1), a format other than PCM
taken (1), the rate's step halved (2), the synthesised step sounding
under the recorded (3). In the fitted synthesis, each failing
`test_drivesnd` unless said: no head settling (2), no swell after a
step (1, once the modes' extra bits were in), the hump's zero left out
(1), the 6 kHz low pass left out (1, once its bound was set from 17 to
23 dB, the fit measuring 25), only the first mode rung (1), the
wandering falling to silence (5), a quietened step left ringing (1,
after a check was added). Not caught: the modes never cleared at 60 ms,
which is harmless, a rung-out step no longer being computed and its
state already near 0.

**On the board**, the owner's Plus 2 W, UART0 build, 2026-11-22: the
owner's settings, with no `disk_sounds` line, brought the sounds up
on; DIR typed over the UART read the OS-9 disk in drive 0 and gave
RS-DOS's `?FS ERROR`, as it should; the heartbeat after it showed no
underrun samples, no late refills and no PCM overflow, core 0 27 %
busy. The image (UART0): 225,252 bytes of text and 381,252 of bss,
against #19's 224,260 and 381,188; with the recordings' buffers,
226,852 and 402,836, the bss ending 61 KB below the stacks; with the
fitted synthesis, 228,212 and 402,964. On the board with it: Tandy OS-9
booted from drive 0 with `DOS` typed over the UART, and `dir -e
/d0/cmds` listed, core 0 at most 13.6 % busy, no underrun samples, no
late refills, no PCM overflow.

**From the owner on the panel** (2026-11-22): a C program compiled
under Tandy OS-9 with the fitted synthesis, no recordings on the card.
The motor's sound dropped for a split second whenever the drive was
used. The UART's log of the compile: 1,400 sectors read, 123 written,
409 parks for tracks, 16.0 s of them, the longest 126 ms; no underruns,
as a park feeds the audio queue silence, not counted. A park had always
played silence, unheard while nothing sounded under it. Now a disk's
park plays the drives' voice alone at the stopped guest's tick
(`coco_disk_park_sound`, `park.c`): the motor goes on, as a real drive
turns while the CPU waits on its head. `test_drivesnd`: a park with the
motor on plays it at an RMS over 100, the machine without the sounds
plays zeros, and guest time stands; a park of zeros planted fails it.
Flashed after the owner's Interbank Incident session; then the owner
compiled a C program under OS-9 again and played The Interbank
Incident, and **the sounds were good**: no stutter (2026-11-22). The
log of those: 417 sectors read, 478 tracks fetched, 100 put back, 479
parks, the longest 66 ms; core 0 at most 38.8 % busy; no late refills,
no PCM overflow.

One short underrun in each of the two Interbank sessions, 2,356
samples (64 ms) and 2,995 (82 ms), each in the window just after the
menu closed and while the game loaded its first sectors. The heartbeat
cannot place them closer, as its window starts again at every park.
They are not this branch's: the session of #19's, before the drives'
sounds, had 80,656 underrun samples on its boot, when and why not
known. Left for its own look.

**Not checked:** how the sounds compare with a real drive's by ear; the
recordings measured are of a 3.5-inch PC drive, not a Tandy 5.25-inch
one; their level against the guest's on the PicoCalc's
speaker; a second drive's steps, which use the same voice.

## The analog joystick

On branch `analog-joystick`, from #18, 2026-11-22 (`design.md` §11.4,
§14). The owner's request: an analog keyboard joystick, as the
pointer in their picocalc-quest port, in JOYSTK's 0 to 63; then Keys
as one row, left analog to right analog with the standard map in the
middle. **Built, and checked on the host, over the UART on the
owner's board, and by the owner on the panel**, playing The Interbank
Incident with the analog stick (2026-11-22).

**Built.** `keylayout_t.analog`, and four built-ins, `L ANALOG`,
`L DIGITAL`, `R DIGITAL`, `R ANALOG`, in the menu's order;
`keylayout_current_name` takes M12's `JOY RIGHT` and `JOY LEFT` to the
digital ones, for settings files that name them. The key matrix keeps
each axis's run (`keymatrix_run_t`) and moves the stick by
`keymatrix_run_places`, picocalc-quest's curve in places
(`COCO_JOY_V0`, `COCO_JOY_V1`, `COCO_JOY_RAMP_MS`); `coco_joystick_put`
and `coco_joystick_place` set and read an axis by place. A separate
`joystick = digital | analog` setting was built first and withdrawn
when the owner asked for the layouts instead.

**On the host** (Apple clang): the 35 tests pass. `test_keymap`: the
curve rises from one place, a tap is one place and stays, a held
arrow crosses from 0 to 63 in 85 to 100 fields and is at 14 to 20
places 0.6 s on, opposite arrows stop the run, the stick stays through
a park and a digital layout centres it, a run held across a change to
digital and back starts again from where the stick is, the left
stick's layout moves the left stick alone; the four built-ins in
order, their names within the Setup page's 11 columns, and the old
names. `test_keyboard`, in Color BASIC 1.1, 1.3 and Extended 1.1:
JOYSTK(0) to (3) read each of the 64 places, each axis set to a
different one, and a tap of Right reads 32. Planted, one at a time,
each failing a test: a place at the bottom of its step of the DAC
(`test_keyboard`, 23 failing checks; `test_keymap` does not see it), no
place at the start of a run (4 and 3), a run that keeps its first
start (1), release centring the stick (6), the speed never rising past
V0 (4), the run kept across a change of layout (1), the analog flag
ignored (8 and 23), the standard map in the wrong place (1), `JOY LEFT`
not taken to `L DIGITAL` (1).

**On the board**, the owner's Plus 2 W, UART0 build, 2026-11-22: the
owner's settings file brought up `R DIGITAL`, the layout M12 named
`JOY RIGHT`. Setup's Keys row, driven over the UART: Left three times
went to the standard map, `L DIGITAL`, `L ANALOG` and stopped; Right
six times to `L DIGITAL`, the standard map, `R DIGITAL`, `R ANALOG` and
stopped, the card having no layouts; Enter came round to `L ANALOG`,
then `L DIGITAL`. The UART reaches the guest with characters, not the
arrows, so the stick was not moved there. The image (UART0): 224,260
bytes of text and 381,188 of bss, against #18's 222,708 and 379,584.

**From the owner on the panel** (2026-11-22): The Interbank Incident
played with the analog joystick. Its "disk error" at the second disk
was the game's: it asks for Disk 1 in drive 0 as well as Disk 2 in
drive 1, and with both in it went on. Tandy OS-9 on the host read the
game's disks in drive 1, before and after a swap, as a check.

**Not checked:**

- The curve's speed against other games that read the stick for
  position.
- A card layout cannot be analog: `.map` files have no way to say so.

## Folders on the Disks page

On branch `disk-folders`, from #17, 2026-11-22 (`design.md` §12.6, §14).
The owner's request: a CoCo SDC card's tree, the "Coco SDC Image
(2026-04-03)", copied into `/coco/disks/` and browsed, in place of
emulating the SDC. **Built, and checked on the host and over the UART
on the owner's board, with that tree on its card, and by the owner on
the panel**: browsing, the folder left selected on going up, a new
disk made and used in a folder, and disks in drives 0 and 1 saved and
restored across a power cycle (2026-11-22).

**Built.** `dirlist.c` in the core: a folder's entries with their names
in one pool, sorted folders first, then images, by name without regard
to case, and the paths: join, up, within, below, the folder of a file.
`dskio_list` reads any folder into it; `dskio_new` and
`dskio_next_name` take the folder. The Disks page lists one folder:
`..` with the folder's path inside one, then its folders and images;
Enter opens or inserts, Backspace goes up, and the page opens where the
drive's disk is.

**On the host** (Apple clang): the 35 tests pass, `test_dirlist` new:
the sort over 8.3 and long names, a full list and a full pool each
counted, five folders down and back with the folder left named each
time, never above the root, `/coco/disksX` outside `/coco/disks`.
Planted, one at a time, each failing it: folders not first (9 failing
checks), a path that only begins with the root's letters taken as
inside (1), the slash before the folder left kept (3). The first plant
left two variables unused and did not compile; it was replaced.

**On the board**, the owner's Plus 2 W, UART0 build, the card holding
the SDC tree, 5,282 images, and the owner's own disks with long names:

- The first build kept names of up to 31 characters in each entry,
  from the SDC image's 8.3 names; the card's root then listed 20
  entries, and 21 once names went into the pool: one of the owner's
  disks had a longer name and was silently missing.
- Driven over the UART: the root, `GAMES`, `GAMES/A` and `GAMES/A/AGD`
  opened, and back up to the root. Listed in 6.2 ms (21 entries),
  7.5 ms (27), 11.3 ms (54) and 44.7 ms (304).
- `GAMES/H/HALL1/HALL1.DSK` inserted into drive 0 from its folder, and
  Disk BASIC's `DIR` listed Hall of the King's files; the page opened
  again in `GAMES/H/HALL1`.
- The image (UART0): 222,708 bytes of text and 379,584 of bss, against
  #17's 219,420 and 376,240; the list is 12,044 bytes, the old one
  8,704. The release build is 219,656 and 377,512.

**From the owner on the panel** (2026-11-22): browsing works, and
Save settings kept drive 0's disk from a folder; drive 1's was not
kept, as the file had a key for drive 0 alone. `boot_disk1` to
`boot_disk3` now name drives 1 to 3, `boot_disk` still drive 0; the
boot inserts each, and the save writes each, an empty drive's key not
added. `test_settings` reads all four, saves 0 and 1 and empties 1 in
place; a plant writing drive 0's path for every key fails it (2
checks). The copy Save settings edits is static now: four paths make
it 384 bytes larger, too much for core 1's stack.

**Not checked:**

- A folder past 320 entries or 8 KB of names, and its status line: the
  SDC tree has none, and the owner set it aside (2026-11-22).

## Artefacts, their phase, and the power switch

On branch `artifacts`, from the line fetch, 2026-11-22 (`design.md` §9.5,
§12.6, §13.3, §14). Three requests from the owner, before M15.
**Built, and checked on the host, over the UART on the owner's board,
and by the owner on the panel**: the full artefacts in a demo, and
Alt+O from the PicoCalc's keyboard (2026-11-22).

**Built.** `artifacts = off | simple | full` and `artifact_phase =
blue | red | random`, on the Setup page and in `coco.ini`; simple and
blue by default, as before. *Full* is XRoar 1.13's 5-bit renderer
(`mc6847_artefact_line`), run over each line once composed, with dirty
spans widened by two pixels (`present_t.reach`). *Random* chooses the
phase at every RESET and power-on (core 0 counts them in
`g_c0.resets`; core 1 takes a bit of its microsecond timer when it sees
one); blue and red take effect at once. The main page has Power off/on
after Reset, and Alt+O does the same: the running machine powered on
again, the media left in, refused while a recording is unsaved; the key
goes through a park of its own (`PARK_POWER`) so core 0 re-paces after
it as after the menu.

**On the host** (Apple clang): the 34 tests pass.

- `test_vdg_oracle` now links XRoar's own renderer (`vo_render.c` and
  what it needs, through `xroar_render.c`) and feeds it XRoar's VDG
  output line by line: 160 fields, every VDG mode, both colour sets,
  both phases, the dark backgrounds drawn and black, through the 2-bit
  and the 5-bit renderers, every pixel equal to ours. Random RAM with
  runs: a byte at random, or $00, $FF, $55 or $AA. XRoar's palette, set
  up as xroar.c does at start (saturation 50), takes only black for
  black and buff for white; without the start-up messages, saturation
  is 0 and yellow, bright orange and the dark colours pass too, which
  is why the harness sends them.
- Planted in the full pass, one at a time, each failing the oracle: the
  phase not alternating (16 failing checks), the window a pixel short
  (21), the neighbours not required black or white (21), the left
  border ignored (21), the right border ignored (21), the dark green
  drawn black in full (12), one table entry changed (10), KRBW ignored
  (8). A first table plant changed a value RGB565 rounds away, and
  passed; it was replaced.
- `test_present`: a thousand changes with the full artefacts, half the
  frames RG6 with CSS, the phase flipped among them: 0 stale with a
  reach of 2; 448 stale with none, 455 with 1.
- `test_settings`: the two keys parsed, refused when wrong
  (`artefacts`, the British spelling, is unknown), and saved in place.
- `test_keymap`: Alt+O asks for the power, and only that.
- Four golden images, looked at: the band scene in both full phases,
  and runs of 1 to 8 lit pixels on even and odd columns, simple and
  full. Simple breaks runs of three or more into orange and blue by
  where they cross a pair; full draws them white with fringes either
  way. The 25 earlier goldens are unchanged.

**On the board**, the owner's Plus 2 W, UART0 build, driven over the
UART:

- Setup reached over the UART (F4, then ^N and ^F) set full artefacts,
  logged as `setup : artifacts full`.
- The phase set to random, then four RESETs from the menu: blue, blue,
  red, blue, each logged. Power off/on from the menu: logged, and
  `LIST` after it showed the program typed before it gone, a cold
  start.
- `perf-run.sh` gained `PERF_MENU`, keys typed after the boot. Idle,
  scrolling `PRINT` and `pmode4`, simple against full in one sitting,
  eight or nine windows each. Core 0's busy share is unchanged (24.1 %,
  27.9 %, 20.1 % against 24.1 %, 27.9 %, 20.2 %), as the pass is core
  1's. Core 1's present, one sample a heartbeat: idle 0.66–0.96 ms
  against 0.66–0.68 ms; scrolling 0.66–0.97 against 0.66–1.74;
  `pmode4` 0.83–1.01 against 1.63–3.46. The longest present, a full
  repaint, was 16.4 ms simple and 13.2 ms full; no snapshot dropped
  after the boot's one in either. Logs in `out/artifacts/`, not
  committed.
- The image (UART0): 219,420 bytes of text and 376,240 of bss, against
  216,800 and 376,224; the release build 216,192 and 374,168.

**From the owner on the panel** (2026-11-22): four graphical
adventures from the CoCo SDC image (The Dallas Quest, Calixto Island,
Sands of Egypt, Hall of the King) in full artefacts, much better than
simple, which the owner compared. And a fault from before this branch:
opening the menu over a graphics screen left the border its old colour
until the selection moved. A menu page is a full repaint, whose border
M11 left to the next present so the two together fit a field
(`display_present`); the guest presents every field, but the menu only
on a key. `display_settle` now fills a deferred border at once, called
by the menu and the missing-ROM page after they present. Seen by the
owner on the Plus 2 W: the menus' borders are black at once.

**Also.** The help page listed fifteen rows of keys under its title on
a page of sixteen, so its last rows were never shown; the function
keys now share two rows, and the main, Setup and help pages are
checked against the status row at compile time. The Setup page shows
two rows of a layout's bindings, not three. At the owner's request,
seen on the panel: the Keys value is in the other rows' column, a card
layout's name cut to 11 characters, and the main page no longer shows
the tape, which the status line and the Tapes page do.

**Not checked:**

- The Setup rows and the help page on the panel, beyond their use in
  the owner's runs.
- Either renderer against a real CoCo on a television: both are
  XRoar's model (§18, low).
- The border's colour beside the line as XRoar's VDG really draws it:
  the oracle gives XRoar's renderer our border, so it holds the pass to
  XRoar given that border, not the border itself.

## Each line fetched as it is shown

On branch `beam-lines`, from M13, 2026-11-22 (`design.md` §9.3, §9.4,
§13.1). **Built, and checked on the host, over the UART and by the
owner on the panel; done**: Dragonfire's room, whose figures were drawn
in part or not at all, is drawn whole on the owner's board
(2026-11-22).

**Why.** Dragonfire's room erases and redraws its figures in step with
the beam, so RAM at one moment in the field never holds the picture the
VDG showed. Shown on the host with a probe that fetched each line's
bytes as the beam reached them: the dragon, the player and the fireball
appear whole in the probe's capture and not in the snapshot's.

**Built.** Each active line is fetched at its first byte's tick into
`coco_t.vid_lines`, with its mode and the SAM's V, and the snapshot
copies those lines. The run does not stop at each line: a line is
fetched at a slice's boundary, before a write to RAM the VDG may fetch
(those pages write by the slow path), and before a write to PIA1 or the
SAM. A field's run now ends where FS falls, after line 230;
`coco_run_blanking` runs the rest. A copy restored from a save state,
which holds no fetched lines, is drawn from RAM until its next field.

**On the host** (Apple clang): the 34 tests pass. `test_video`'s new
check draws a byte ahead of the beam and erases it behind: shown on its
row's 12 lines, at 4K (the general slow path) and at 64K (the short
one); RAM walked where FS falls, the control, shows it on none.
Planted, one at a time, each failing it: the snapshot never taking the
fetched lines, no fetch on the short write path, none on the general
one, none before a PIA1 write. The first plant on the short path
passed, since the test then ran at 4K only, which is why the 64K run
was added. Tests that stepped a field's lines by hand were moved to
`coco_run_blanking`; the keyboard's holds, in fields, are now 2, 3 and
2. The trace diff agrees with XRoar through 2,186,516 and 2,216,069
instructions. Dragonfire's room matches the probe's capture in all 66
fields where the probe is valid.

**The disk archive**, rerun against XRoar: 1,015 titles exact and 486
at another moment within 10 s, against M13's 1,031 and 468; 1,501
either way against 1,499. The titles that moved are mostly text
screens one cursor apart that match 0.1 s away, in both directions,
most likely from the typed command landing at another point in the
cursor's blink; not traced title by title. Shuffle, which chooses its
colours with RND, went from exact to the same screen in another
colour. The comparison in `coco-corpus` now takes our picture from a
copy run on to the field's end, XRoar's moment; without that, 1,010
were exact.

**On the board**, the owner's Plus 2 W, UART0 build, against M13's
image in the same sitting, eight windows each, busy share of core 0:

| Workload | M13 | Stopping each line | As built |
|---|---:|---:|---:|
| Idle prompt | 22.7 % | 28.5 % | 23.5 % |
| Scrolling `PRINT` | 23.1 % | 29.6 % | 27.4 % |
| `compute` | 18.7 % | — | 19.5 % |
| `pmode4` | 18.5 % | — | 19.7 % |
| `set` | 18.6 % | — | 19.4 % |
| `sound` | 23.7 % | — | 24.9 % |

The snapshot's share fell from 3.6 % to 0.3 %. The image (UART0):
216,800 bytes of text and 376,224 of bss, 88,944 bytes of SRAM left,
against M13's 97,592; the fetched lines take 8,064 of the difference.
The release build is 213,764 text and 374,152 bss. Captures in
`out/beam/`, not committed.

**Not checked:**

- A change of the SAM's base part-way down the field: the fetch
  follows the SAM's counter as it runs, but no test or title has been
  held to it.
- The per-title cause of the archive's cursor flips.

**The pull request's review** (Copilot on #16, 2026-11-22), two
findings, both confirmed and fixed:

- A reset part-way through a field cleared the SAM's M, so the chips'
  organisation changed, but the pages the VDG may fetch were not worked
  out again until the next field: a write behind the beam after it took
  no notice of the lines shown. `coco_reset` now fetches the lines due,
  then rebuilds the pages from the base the field loaded. `test_video`
  resets a 64K machine at picture line 50 and writes row 9 at line 135;
  before the fix the byte was on all 12 of its lines, after it none,
  and RAM walked, the control, has it on all 12. Removing the rebuild
  again fails the test. The port resets only between runs, at a slice's
  boundary, so the lines fetched first are not exercised by it.
- The slow write compared the page's pointer with RAM's relationally,
  which is undefined when it is NULL or points into ROM; it compares
  their difference as an integer now. Nothing observed went wrong;
  the host tests and the three firmware builds pass.

## M13: disks, OS-9, the SmartWatch and the MC6847T1

On branch `m13`, 2026-11-16 to 2026-11-22 (`design.md` §17). On the
owner's board. **Built, and checked on the host, over the UART and by
the owner on the panel; done** by §17's row: Disk BASIC's `DIR`,
`LOAD`, `SAVE`, `DSKINI` and `BACKUP` on the host and the device, and
the CoCo disk archive held to XRoar by screen.

**Built.** In the core: pico-oric's WD1793, counting master-oscillator
ticks over a 6,250-byte track at 300 rpm (`wd1793.c`, §12.4); JVC and
DSK images, with a headerless image's shape read from OS-9's LSN0 as
XRoar reads it (`jvc.c`); tracks built from sectors and taken apart
again (`mfmdisk.c`); and the RS-DOS cartridge, the latch at `$FF40`,
INTRQ on NMI and DRQ on HALT (`rsdos.c`). Save states carry the
cartridge and the drives. At the owner's request, three more: the
DS1216 SmartWatch at `$FF78`–`$FF7F` (`smartwatch.c`, §12.7); the
MC6847T1's lower case as a setting, `vdg = 6847t1` (§9.2); and two keys,
Ctrl held as CLEAR and the PicoCalc's Shift as SHIFT on a capital
(§11). In the port: `dskio.c` for `/coco/disks/`, the Disks page on
F2, RS-DOS on the Machine page, `boot_disk`, `vdg` and `smartwatch` in
the settings, the drive on the status line, `rtc.c` for the time (the
shell's, else the DS3231's). Tools: `fetch-os9.sh`, `os9-lowercase.py`,
`os9-clock.py`, and the disk archive run (`fetch-disks.sh`,
`archive-disks.sh`, `disk-compare.py`, `coco-corpus -ref`).

**Disk BASIC** (host, Apple clang). The track's layout was read off the
track `DSKINI0` wrote, with DSKINI's skip factor of 4, and the track
the image builds is held to it byte for byte. **A CPU fault was found
by `BACKUP`**, which lost each sector's last byte: halted after `LDB
$FF4B`, the core took the NMI before `STB ,X+`, where XRoar's CPU,
which does not sample its lines while halted, runs one instruction
more. A HALT trial joined the CPU oracle: 14,253 of its 27,468 trials
failed before the fix, none after. Disk BASIC is refused without
Extended Color BASIC, which alone looks at `$C000`, as well as at 4K.
A save state is refused while a command or a written track is in hand;
restored, a machine asks again for the track it had and stays equal to
the original for 150 fields while reading; the control, which skips
that, parts from it.

**OS-9** (host). Tandy's OS-9 Level One 2.00 and 2.01 and NitrOS-9
3.3.0's Level 1 for the CoCo 1, on 40-track two-sided and 80-track
two-sided disks, boot from `DOS`; `DIR`, `FORMAT /D1`, a copy and its
listing; NitrOS-9's `FREE` 1,440 and 2,880 sectors. Two faults found
on the way: a headerless two-sided disk of 368,640 bytes taken by its
size as one side of 80 tracks, and **the side chosen after the
command**, as NitrOS-9's driver does, ignored once the search had
begun, which was found from XRoar's log of the controller's commands.
A one-sided image a DOS formats a second side on is rewritten
two-sided, as XRoar writes it. `test_os9` boots each by its disk's
SHA-1, with the control of the 360K disk read as one side, which must
not boot. Ten bugs planted one at a time each failed it; at first two
passed the side-change check and two did not build, and those were
mended and planted again.

**The MC6847T1 and the SmartWatch** (host), recorded in
`out/m13/t1-notes.txt`. `test_vdg_oracle t1` holds every alphanumeric
mode with GM2–GM0 and the graphics modes to XRoar 1.13's MC6847T1
pixel for pixel. Both OS-9s set GM0 only as their console starts, from
bit 0 of TERM's PAR, so `os9-lowercase.py` writes copies of the boot
disks with it set; `test_os9` boots them against the disks as shipped.
Six bugs planted one at a time each failed one test: GM1 ignored, GM0
not choosing the seven-bit glyph, SG6 with GM0, bright orange for
orange, the border on GM2 alone (`test_mc6847`), and lower case off
(`test_os9`). The SmartWatch is held by `test_smartwatch`, and by
`test_os9` booting 2.01 with `clock_tc3` (`os9-clock.py`): `DATE T`
gives the host's date and `SETIME` sets the chip, against the control
with no chip. Four bugs planted one at a time each failed: the key's
bits most significant first, the year as the year modulo 100, the chip
answering when not fitted, and a read not restarting the key. 2.01's
`SETIME` takes a four-digit year, and reads `99/12/31` as 9912, the
same on the plain disk. **Ctrl and Shift**: `test_os9` types Ctrl+0
at NitrOS-9 and reads `ECHO`'s letters in lower case after it;
`test_keyboard` types a and Shift+A in lower case and reads $61 and
$41. Each failed with its fix taken out.

**The disk archive** (host, 2026-11-21), from the Color Computer
Archive's disk folders, fetched politely into `out/disks-all` (CoCo 3
titles left out): 2,244 titles, each started from Disk BASIC 1.1 on a
64 KB CoCo by the command its drive 0's directory gives (`DOS`, `RUN`,
or `LOADM` and `EXEC`), and under XRoar 1.13 with the same disks and
the same command, XRoar's snapshot written at the E cycle of our
capture, 30 s in, and both drawn alike. Since the two disk models time
a load differently, ours is also compared with XRoar's picture at every
field within 10 s. 641 titles have no clear way in and are listed, not
guessed at; 12 are refused, DMK images among them (§20).

| | First run | With the seek fixed |
|---|---:|---:|
| The same picture as XRoar's at the capture | 1,004 | **1,031** |
| The same picture within 10 s of it | 489 | 468 |
| Graphics within 1 % | 17 | 17 |
| Text that differs | 19 | 18 |
| Pictures that differ | 62 | 57 |

Every title that differs was looked at. **One fault**: Tandy OS-9's
driver homes the head with a Seek from a track register of `$FF` to 0,
and the chip pulsed all 255 steps, 7.65 s, where the datasheet's flow,
as XRoar runs it, stops at TR00 (§12.4); every Tandy OS-9 title was 1
to 9 s late. Fixed; `test_disk` holds the Seek out and the Step out at
TR00, each failing on a planted bug, and the archive's second run
gained six titles and lost none. **Not ours**: titles that seed RND
from TIMER (Quest, Spelling) or pick a pattern or colour set by timing
(Gold Finder, Maths Invaders, Lancer), animations caught at another
moment (both Space Wars, Artyfacts), PAL titles, Model Rocketry's
changes along every line, which a snapshot cannot hold. The Source
(Cer-Comp) runs into Disk BASIC 1.1's data at `$F6E0` on both
emulators, with the same registers, and goes its own way after; it
expects another ROM. Teleterm v1.21 Tape and Color-80 BBS do not run
under XRoar either. Two faults in the harness, not the emulator, were
found first: XRoar wrote a disk the guest changed back over the
archive's image (`-no-disk-write-back`), and its guess at OS-9 took
some RS-DOS disks for OS-9's (`-no-disk-auto-os9` unless our reader
says OS-9).

**M12's split titles on the panel, and a PIA delay** (2026-11-22).
The owner looked at M12's three split titles on the board: Dark Star's
and Rommel's Revenge's heading bars right, Dragonfire's title not, and
not right under XRoar either. From a photograph of Dragonfire on a real
CoCo, out of a video the owner found: the real machine changes colour
set along a line about 8 pixels later than the model, which had drawn a
yellow strip inside the left wall and magenta inside the right. **A
PIA1 write now reaches the picture 1 µs after its cycle**, 14 ticks
(`COCO_PIA_VIDEO_TICKS`, `design.md` §9.4, §18, medium): first an E
cycle, 16 ticks, from that photograph, then 14 from a sharper picture
the owner found of a later build, in which every edge falls on a
byte's boundary (24, 32, 112, 144, 224, 232) where 16 left a pixel of
the other colour set at each. With it, on the host, the walls run
clean to blue edges, and Dark Star's and Rommel's Revenge's bars move
from pixels 1–240 to 8–247, centred on the screen. Of the 16 titles
that change mode in most fields, only those three (six images, with
the PAL and cartridge ones) were drawn differently, looked at.
`test_video`'s change along a line includes the delay, its padding and
window moved to keep both changes on one line, and planted delays of 0
and of 16 each fail it. The owner then looked again on the
board (the UART0 image with 16 ticks): Dark Star and Rommel's Revenge
right, Dragonfire much better, its moat still magenta right of the
pillar and the strip under the bridge unlike the left. **That was the
limit of two changes a line**: on lines 105–110 and 137–143 the game
makes four, to the green set, back to buff at the pillar, green again
after it and buff at the right wall, and the last three folded into
one; on the moat's lower edge, lines 144–146, it makes six, which the
owner saw as a magenta strip right of the pillar once four were kept.
`COCO_LINE_SPLITS` is now 8: a line's pixels last 32 E cycles and the
quickest store to the PIA takes 4. The moat, its lower edge and the
strip under the bridge are drawn alike both sides, as the sharper
picture has them; all 284 of the field's changes are drawn; of the 16
titles, only the two Dragonfire images changed. `test_video` makes six
changes on a line, CSS on and off three times 40 pixels apart, and
planted limits of two and of four each fail it ("2 kept of 6", "4
kept of 6").

All 34 host tests pass (Apple clang, 2026-11-22).

**Checked on the board**: the owner's Pico Plus 2 W, the
`-DPICO_COCO_UART_PORT=0` image, Pico SDK 2.3.1, Arm GNU 15.2.Rel1,
150 MHz.

- 2026-11-16, driven over the UART (`out/m13/dev2.sh`, `dev2.log`, not
  committed): RS-DOS chosen on the Machine page, a new disk made on the
  Disks page, `DSKINI0`, `SAVE"M13"`, `DIR`, `NEW`, `LOAD`, `LIST`,
  `RUN`, then `DSKINI1`, `BACKUP 0 TO 1` and `DIR1` with the copy, and
  a state saved and loaded. 1,906 sectors read, 634 written, 70 tracks
  formatted, 218 tracks fetched and 108 put back, none lost; 220 parks,
  the longest 70 ms. Zero late fields, slips, dropped snapshots, lost
  keys, I2C errors, underruns and late refills. The first run
  (`dev1.log`) put each written track back after every sector, about
  37 ms each, and BACKUP crawled; tracks now go back when another is
  needed, when the head unloads or when the menu opens. A track written
  within about 3 s of a power-off is lost.
- 2026-11-17, the owner, the release build: `DATE T` in OS-9 2.01 with
  `clock_tc3` gave the right local date and time, from the shell.
- 2026-11-22, the owner: lower case on the MC6847T1 under OS-9; The
  Interbank Incident at its speech cartridge question about 30 s after
  `DOS`, as under XRoar, where the image before the seek fix took about
  45 s; and the SmartWatch started from the loader's menu, the time the
  DS3231's, read as UTC. The owner's own disk read 2065 at first, with
  the SmartWatch off in `coco.ini`; with it on, the date was right.
  An 80-track two-sided disk formatted in OS-9 several times, a new
  image made two-sided on the card each time, and used. CLEAR from Ctrl
  and from Tab: CLEAR+0 toggles the upper-case lock, and CLEAR with A
  types a control character, by either key. Shift's capitals in OS-9's
  lower case.

The image: 214,768 bytes of text and 369,624 of bss, 97,592 bytes of
SRAM left (the UART0 build, 2026-11-22), where §21.2 measured 118,328 on
2026-11-21; eight changes a line, in the field's list and each
snapshot's line table, took 20.7 KB of it.

**Not checked:**

- The perf cost of the disk against a control in one sitting; a soak
  with a disk turning.
- The trace diff with a disk: it has none, and XRoar's controller is
  timed by the cycle where ours is served at a field's end, so the two
  traces would part at the first read.
- On the board: NitrOS-9's speed measured, with a card read at every
  change of side, and a DMK image (not supported).
- Without the shell, the SmartWatch's time is UTC: the DS3231 holds no
  offset (§12.7). Remembering the shell's offset in `coco.ini`, or a
  fixed one, was proposed on 2026-11-22; not yet decided.
- A real CoCo, CoCo 2B or DS1216 compared with any of this.
- §21 proposes the MOOH (D15); nothing of it is built.
- **Dragonfire's room draws its moving figures in step with the beam**
  (found 2026-11-22, the owner on the board): it erases each just after
  the beam has passed and draws it again before the beam comes back, so
  the picture, taken from memory once a field, shows the room and the
  items but only slivers of the dragon and the player and no fireball.
  A scratch probe that took each byte at the tick the VDG fetches it
  drew them whole, with the bridge's collision checks patched out of its
  copy of the cartridge ($C87C, $C894) to reach the room. This is §9.4's
  "a field's own changes in that field"; fetching each line as the field
  runs is the next piece of work, on a branch of its own.

**The pull request's review** (Copilot on #15, 2026-11-22), seven
findings, each confirmed in the code and fixed:

- The SmartWatch took a set of a day its month lacks (2026-02-31 became
  3 March), and a DS3231 read of one was published the same way.
  `smartwatch_valid` now decides both; `test_smartwatch` checks every day
  from 1900 to 2059 and the day after each month's last, and two such
  sets. The register checks failed before the fix, and a planted bug
  (three days past each month's end allowed) failed six checks.
- A snapshot restored into drives whose disks had been swapped since
  left a drive empty, the first insert refused as "in another drive".
  The drives that change are now emptied before any is filled. Built
  only: no host harness reaches `snapio.c`, and the swap was **not
  checked on the board**.
- `archive-disks.sh` lost `coco-corpus`'s and the report's status in its
  pipelines under `set -e`, and removed the pictures after a failed
  report; each step now goes to a file. `disk-compare.py` hung on a PPM
  cut off in its header and took two header-only files as the same
  picture; both are refused now (the old reader timed out on the first
  and gave (0, 0) for the second, 2026-11-22). `os9-clock.py` wrote its
  disk when the SETIME edit did not fit `startup`; it now stops and
  writes nothing (forced in a scratch copy), and 2.01's RTC disk is made
  to its pinned SHA-1 as before.

## M12: the tape's signal, the keyboard joystick and layouts, split fields

On branch `m12`, 2026-11-16 (`design.md` §17). On the owner's board.
**Built, and checked on the host, over the UART and by the owner's
hand. Done** on 2026-11-22, when the owner looked at the split titles
on the panel, on M13's branch: Dark Star and Rommel's Revenge right,
and Dragonfire right once a PIA write's delay and up to eight changes a
line were modelled (M13 above).

**Built.** In the core: `cassette.c`, the tape's signal, a player and
a recorder (`design.md` §12.3, `cassette.h`), with `fast_tape = off`
leaving the trap as the port's cue; the joysticks on PIA0's comparator
and row lines (§11.4); game layouts, pico-oric's, with a joystick's
lines among their targets, and the keyboard joystick as the two
built-in ones (`keymatrix.h`, `keylayout.c`); and the changes of the
video bits kept by line and pixel, a frame's lines each with a mode
and up to two changes along them (`coco_frame_t.how`, `present.c`,
§9.4). In the port: `keymapio.c` for `/coco/keymaps/*.map`, the Setup
page's Keys and Fast tape rows, `layout` and `fast_tape` in the
settings file, turbo while the signal runs (`PICO_COCO_TURBO=OFF` is
its control), a second renderer for a title that alternates modes, and
`PLAY` and `REC` on the status line.

**Split fields** (host, Apple clang). The first cut kept changes by
whole lines and drew M11's three every-field titles exactly as M11
had: traced, Dark Star and Rommel's Revenge set CSS at pixel 1 of each
of lines 9 to 17 and clear it at pixel 241, and Dragon Fire does the
reverse on its top lines and at other pixels lower down, 284 changes a
field. Kept by line and pixel they are drawn as meant, and **looked at
beside M11's frames** (`out/m12/archive/shots`, not committed): Dark
Star's and Rommel's Revenge's headings on a buff bar from pixel 1 to
240; Dragon Fire's title in the green colour set between brick walls
in the buff one, eight colours on a line. The other fourteen titles'
last frames are as M11's, their changes being a field or two at a
change of screen; Maths Invaders and Model Rocketry change only the
display offset, which begins no region. The archive run again, 1,059
titles for a minute each: no title had a change dropped.
`test_video` holds the regions through the machine, a program that
goes from text to RG6 part-way down every field and one that sets CSS
for 240 pixels of a line, by the addresses fetched and the pixels
drawn; `test_present` holds the plan with random line tables. Nine
bugs planted one at a time each failed one of them: the line's V not
given to the counter, a change along a line taken as the whole line, a
pixel taken as a tick, a change past the pixels kept on its line, a
change carrying no mode to the next line, the plan blind to how a line
is drawn, a mixed band spanned as its first line, the second change on
a line not drawn, and a change drawn from the line's start. The last
two passed `test_present`, which draws both sides through the function
they were in.

**The survey and the joystick** (host). The archive run counted what
each title reads for itself (`design.md` §11.3): of 1,025 that ran, 210
read a joystick's comparator (207 the right stick, 129 the left) and
258 the keyboard a column at a time, by column set 103 column 0 alone,
45 every column, 24 column 7 alone, 6 the arrows' four. The built-ins
are therefore `JOY RIGHT` and `JOY LEFT` alone. `test_keyboard`, on
Color BASIC 1.1, 1.3 and Extended: `JOYSTK` reads 0, 31 and 63 through
each layout and each direction, the other stick 31; `]` pulls PA0 or
PA1 low; **and with either button held BASIC takes no key from any
cell**, which is the ROMs' own KEYIN ($A211) and was not expected.
`test_keymap` holds the overlay, the parser and its errors. Eight bugs
planted one at a time each failed: the comparator above and not at the
DAC's level, the select lines swapped, the buttons on each other's
lines, a button on one column only, up and down swapped, a layout
taken under Alt, a layout by code and not physical key, and files
split at spaces.

**The signal** (host). The writer's counts were measured by running
each ROM's own save with every DAC write timed (`design.md` §12.3):
the same in Color BASIC 1.1, 1.3 and under Extended, since the
routines are the same bytes; only the cycles before a block are its
caller's. `test_cassette`, in the three ROMs, for a short CSAVE, one of
several blocks, an ASCII save, a data file and, under Extended, CSAVEMs
of 712 and 255 bytes: the recorder's image equals the trap's byte for
byte; the player's walk equals the ROM's own edges, **every edge of
every span, 4,864 to 16,208 of them, the 524,365-cycle silences among
them**; and each loads back off the signal with the ROM's own reader,
2.7 to 6.9 s of guest time. Also there: CLOAD with the deck empty asks
for the tape by name and then reads the signal; a name not on the tape
runs it out and asks for the rewind; the relay open holds the player's
place to the edge; a save onto a tape in the deck leaves the player
where it was; a save cut short by the reset button keeps whole blocks.
`test_recorder` drives the DAC with no ROM: a wrong checksum, a block
cut short by the relay and by a gap, the relay open, fast loading on,
and PA0 to the cycle either side of each edge. **A recording loads in
XRoar**: XRoar 1.13, fast tape off, loaded the recorder's 591-byte
image of a three-line program off its own signal and saved it again,
the 296 data bytes equal (`out/m12/rec.cas`, `xroar.cas`). Twenty bugs
planted one at a time each failed: each of the writer's counts a cycle
out (a 1's high half, a 0's low half, the next bit's cycle, a leader
byte's, the last data byte's, the sum's 11, CSAVEM's last block, the
silence), every bit recorded a 0, a wrong checksum kept, the last $55
not kept, a span the ROM wrote in moving the player, the player
running with the relay open, no request at the tape's end, the trap
serving blocks with fast loading off, CASON's delay skipped, a block
cut short not counted, the level not brought up to the read, a gap in
a block not noticed, and recording with the relay open. **Three passed
first** and found gaps in the tests, since closed: the wrong checksum
and the gap, which no ROM's writer makes, and the level brought up
late, with which the ROM's reader still loads. One real fault was
found by a test written for a planted bug: Color BASIC's motor-off
reads PIA1 first, which ran the player through the tape during a save.
Two planted builds did not build at first and were run again: the
restored file was no newer to make (EL §3.3).

All 30 host tests pass (Apple clang, 2026-11-16).

**Checked on the board**, 2026-11-16: the owner's Pico Plus 2 W, the
`-DPICO_COCO_UART_PORT=0` image, Pico SDK 2.3.1, Arm GNU 15.2.Rel1,
150 MHz, driven over the UART (`out/m12/dev1.sh`, `dev1.log`, not
committed). With fast tape off, from Setup: `CLOAD"M12F"` of a tape
the trap had written loaded off the signal and listed; a line was added
and `CSAVE"M12S"` written by the recorder, 3 blocks and no error, to
`TAPE01.CAS` on the card; `NEW` and `CLOAD"M12S"` loaded it back off
the signal with the added line. **Turbo**: each load ran 1.61 to 1.83
times real time, core 0 98 % busy, every field presented. With `JOY
RIGHT` chosen on the Setup page, `]` typed over the UART made a BASIC
loop print `BUTTON 2`, PA0 low. A machine-code loop that sets CSS 100
lines a field and clears it 18 cycles later along the line was counted
in every field (1,287 split fields), core 0 37 % busy against 23.5 %,
every snapshot presented, zero underruns; then the menu's Reset. Zero
late fields, slips, dropped snapshots, lost keys, I2C errors,
undocumented opcodes, underruns and late refills throughout.

**The keyboard joystick by hand**, 2026-11-16: the owner, on the same
board and image, from the PicoCalc's own keys: both joysticks, `JOY
RIGHT` and `JOY LEFT`, move and fire, the button working on each; and
**a joystick game played**, Doodle Bug (Computerware, 1982, the
cartridge). Its bug runs left with no arrow held, and that is the
game's: it reads JOYSTK's values through Color BASIC ($A9DE), takes
the axis further from 31 with a tie to the horizontal, and x at 31 or
less as left ($D4B3 in the cartridge), so a centred stick, which reads
31 here and about 31 or 32 on a real stick at rest, always asks for a
direction. Traced on the host. Left as it is (the owner, 2026-11-16):
the keyboard joystick centres, as a real one does.

**Measured** against M11's merged image (`main`), back to back in one
sitting, the idle prompt then a scrolling `PRINT` loop, eight to ten
five-second windows each (`out/m12/dev3.sh`, `perf-*.log`):

| Image | idle busy | idle host cyc/insn | snapshot | scroll busy | scroll host cyc/insn |
|---|---:|---:|---:|---:|---:|
| main | 22.7 % | 129.9 | 3.58 % | 22.5 % | 142.0 |
| M12, snapshot in flash | 25.1 % | 136.5 | 4.83 % | 24.2 % | 147.5 |
| M12, as committed | 22.8 % | 130.0 | 3.60 % | 22.6 % | 141.9 |

The first M12 image cost 2.4 points: the snapshot, which now draws a
table of each line's mode, had grown from 360 to 708 bytes of flash
code, and **the interpreter, in SRAM and unchanged, took 5 % more host
cycles an instruction**, which is the shared XIP cache. The archive's
survey counters, taken out of the firmware first, changed nothing
measured. With the snapshot, the SAM's counter and its stages moved to
SRAM at tier 1 and above (`COCO_HOT1`), M12 measures as `main` did,
within a tenth of a point. The split loop above ran on the first image;
not measured again. The image: 188,148 bytes of text and 325,928 of bss.

**Not checked:**

- The owner on the panel: the split titles looked at there (§17's
  row); the pictures were looked at only as the host draws them.
- A `.map` file on the card; the parser is tested on the host only.
- The split loop's cost on the committed image; a soak on this image.
- A real CoCo against any of: the writer's counts (taken from the ROM
  run on the host), the joystick wiring, the pixel a change falls on.
- The tape's level on the sound bus while it plays, which stays at its
  middle as before.

## The CoCo only: the Dragon and the PAL field removed

On branch `coco-only`, 2026-11-16, between M11 and M12 (`design.md` D6,
revised). On the owner's board. **Done.**

**Decided.** The owner removed the Dragon 32 and 64 and the PAL field at
50 Hz, to make this a CoCo 1/2 emulator and optimise for it. M14 is
withdrawn; the later milestones keep their numbers.

**Built.** The field's shape is `config.h`'s constants
(`COCO_LINE_TICKS`, `COCO_FIELD_LINES`, `COCO_ACTIVE_LINE`,
`COCO_FS_FALL_LINE`, `COCO_HS_LOW_TICKS`), no longer six fields of
`coco_t` set at power-on, so the field loop divides by a constant.
`coco_config_t` has no machine; the Dragon's PIA decode, PB0 and PB2
wiring, its ROM in `romset`, the 16 KB ROM placement and the PAL field
are gone, and `COCO_ROM_IMAGE_MAX` is 8 KB. The host harness types only
through the PicoCalc's path; `coco-trace` and `trace-coco.sh` lose
`-machine`. The snapshot format is unchanged: the machine byte must be
0 and the field the constants, so a Dragon 32's state, which only the
host could write, is refused as not a snapshot (`test_snapshot`), and
the owner's slots still load.

**Tests.** `test_boot` loses its two Dragon boots and `test_machine` its
PAL field and Dragon decode; `test_machine` now holds the CoCo's field
to 262 lines and its PIAs to repeating over 32 bytes in 4, 16, 32 and
64 KB. A planted decode answering only with A2 low above 32 KB failed
it. All 28 host tests pass (Apple clang, 2026-11-16). The trace diff
agrees with XRoar over 2,187,479 instructions (64 KB, Extended, `PRINT
2+3`) and 2,217,049 (4 KB, Color BASIC 1.1). The development, release
and UART0 images build.

**Measured** on the owner's Plus 2 W at tier 2, the M11 image (`m11`
head) as the control in the same sitting, six workloads of eight
heartbeats each (`tools/perf-run.sh`, `out/coco-only/`):

| Workload | M11 busy | CoCo only | M11 host cyc/insn | CoCo only |
|---|---:|---:|---:|---:|
| compute | 19.1 % | 18.5 % | 110.1 | 108.3 |
| idle | 23.8 % | 22.7 % | 135.6 | 129.9 |
| pmode4 | 18.7 % | 18.3 % | 123.6 | 122.9 |
| scroll | 24.7 % | 22.9 % | 161.2 | 149.3 |
| set | 18.9 % | 18.5 % | 104.9 | 104.0 |
| sound | 24.4 % | 23.6 % | 108.0 | 104.9 |

Guest cycles an instruction are equal in every row, rt 0.999 to 1.000,
nothing dropped. The snapshot's share fell from 3.70-3.78 % to
3.45-3.54 %. `coco_run` and `coco_run_field` hold one 64-bit library
division where M11's held two; both grew (`coco_run` 800 to 932 bytes)
as the compiler turned divisions by the line into multiplications.

**Not checked.** No soak on this image; the panel not looked at, though
nothing the port draws changed.

## M11: the perf pass, the archive run, the soak

On branch `m11`, 2026-11-15 and 16 (`design.md` §17). On the owner's
board. **Done**: every criterion of §17's row met.

**Built.** `tools/fetch-archive.sh`, `tools/coco-corpus.c`,
`tools/archive-run.sh` and `tools/archive-summary.py`, the archive run
(`design.md` §15.4), adapted from pico-oric's corpus tools. The soak
from pico-oric's: `tools/soak.bas`, held on the host by the new
`test_soak`, `tools/soak.sh`, `tools/soak-check.py`, and
`tools/swd-counters.py` over the `g_swd` block core 0 now copies its
counters into once a second (`handoff.h`); the heartbeat names the
card's changes and the parks. In the core, **D12 decided**: every
undocumented opcode runs as the NMOS chip runs it, XRoar's model (the
owner, 2026-11-16; `design.md` §7.1), with an HCF wait that only RESET
ends, which the snapshot format admits. **§9.4 decided**: split-field
rendering is M12's (the owner, 2026-11-16). In the port, a full repaint
leaves a change of border colour to the next present (`display.c`).

**The archive** (host, Apple clang, 2026-11-15 and 16): the Color
Computer Archive's cartridges and cassettes, the owner's choice, fetched
on 2026-11-15: 1,155 files, of which 92 CoCo 3 titles and 4 zips holding
only a WAV were left out, leaving **106 cartridges and 953 tapes**
(22 tapes in several files). Each ran a minute of guest time on a 64 KB
CoCo with Extended Color BASIC on Color BASIC 1.3, about two minutes for
the whole run on the workstation. Results in `out/m11/archive` (before
D12) and `out/m11/archive-d12`, not committed.

- **Outcomes**, with D12: 99 cartridges started and 7 came back to
  `OK` (Disk BASIC 1.1 and its FD502 version, four JDOS versions, all
  wanting a controller, and BASIC AID, a utility); 926 tapes loaded, 20
  came back to `OK` (data tapes and second parts among them), and 7
  ended in an I/O error, six of them on tapes whose images carry a bad
  checksum, and Music Cartridge Sample Songs, a data tape for a
  cartridge. 26 tapes in all carry a block with a bad checksum.
- **Undocumented opcodes (D12)**: 37 titles reached one before D12.
  Their lead-ins sort them. Most run away into low RAM ($00xx) or into
  data, or call Color BASIC 1.0 or 1.1 entry points that 1.3 moved
  (Black Sanctum and Calixto Island `JSR $A170`, one byte before an
  instruction under 1.3); run again on Color BASIC 1.1 several got
  further. **Some rely on the chip**: Ghost Gobbler 1.5 and Racer Ball
  run `$5E`, the chip's CLRB, about 5,000 times a minute in normal
  play, reached by a `CMPX #` skip that lands inside a three-byte
  instruction; RALLYSG tests for a 6309 with `$10 $4F` and gets the
  same answer either way. Undocumented postbytes (Zeus, Cuthbert Goes
  Digging) were already decoded as the chip does. With D12 in, Black
  Sanctum and Calixto Island fell from about 60,000 undocumented opcodes
  to 2 and Junior's Revenge from 101,000 to 59, taking the real
  machine's path; Rear Guard reaches HCF and stops, as the chip would.
- **Mode changes on an active line (§9.4)**: 656 titles changed the
  video bits during the active lines at least once, nearly all for a
  field or two at a change of screen; **17 in 60 fields or more**:
  Maths Invaders (the display offset, 3,513 fields; it takes that path
  only with D12), Dragon Fire (cartridge and two tapes), Dark Star and
  Rommel's Revenge (every field, lines 9-17 on NTSC), Defend, Desert
  Rider, Glaxxons, Model Rocketry, Superkid, Kids on Keys (cartridge and
  tape), Cave Fighter and Eliminator. The frames drawn in the first
  line's mode look plausible; how they should look is M12's to show.
- **No CAS is gzipped.** The largest file on a tape is 32,367 bytes
  (Lucifer's Kingdom); the largest tape 252,365 (Images 2, in parts).
  **Two single tapes are over the deck's 64 KB** (`COCO_TAPE_IMAGE_MAX`):
  Taxi, 66,829 bytes, and Bible Stories Adventure, 85,793, which the
  firmware refuses as too long; the other nine over 64 KB are titles in
  several files, none of which is.

**D12 on the host**: the oracle (`test_mc6809_oracle`) now holds every
byte of pages 1, 2 and 3, 756 opcodes at 2,048 trials each, every opcode
after two prefixes in the four orders, 64,512 trials, and HCF's lock
with every interrupt line asserted, 4,507,143 comparisons in all. Four
bugs planted one at a time each failed it: CLR's undocumented form
clearing C (about half the trials of `$4E`, `$5E` and their prefixed
forms), `$18` consuming its operand (every trial), a fall-through
costing one prefix's cycle however many there were (50,176 failures),
and HCF not holding (the oracle's and `test_mc6809_behaviour`'s HCF
tests both). The XRoar trace diff still agrees through boot and
`PRINT 2+3`, 2,187,479 instructions. All 28 host tests pass.

**Checked on the board**, 2026-11-16: the owner's Pico Plus 2 W, the
`-DPICO_COCO_UART_PORT=0` images built from one tree with D12 in, Pico
SDK 2.3.1, Arm GNU 15.2.Rel1, 150 MHz, driven over the UART. Captures
in `out/m11/perf` and `out/m11/soak`, not committed.

- **The perf pass**: six workloads on each tier, 8 or 9 five-second
  windows each, rt 0.999-1.000 in every window of every image, zero
  late fields, zero dropped snapshots, zero underruns and late refills.
  Core 0 busy, and host cycles an instruction:

  | Workload | tier 2 | | tier 1 | | tier 0 | |
  |---|---:|---:|---:|---:|---:|---:|
  | idle | 23.3 % | 132.4 | 27.5 % | 156.4 | 30.0 % | 170.4 |
  | compute | 18.9 % | 108.8 | 38.2 % | 240.3 | 50.2 % | 324.3 |
  | scroll | 23.8 % | 154.1 | 37.4 % | 252.8 | 47.8 % | 329.5 |
  | pmode4 | 18.7 % | 109.4 | 45.4 % | 337.7 | 48.8 % | 362.6 |
  | set | 18.8 % | 104.3 | 32.8 % | 193.9 | 40.5 % | 244.6 |
  | sound | 24.0 % | 105.8 | 28.3 % | 124.5 | 32.2 % | 142.7 |

  **Tier 2 stays the default**: with core 1 presenting, tiers 1 and 0
  take up to twice and two and a half times its share, where M2's
  gate, the CPU alone, saw tier 0 cost 1.1 times tier 2 on a BASIC
  loop. The snapshot is 3.3-3.8 % of core 0 at tier 2, 4.2-4.4 % at
  tier 1 and 4.6-4.8 % at tier 0.
- **Each feature against its control**, same sitting: audio's pacing
  costs 0.6-0.8 points (idle 23.3 % against the timer's 22.5 %, scroll
  23.8 against 23.2, sound 24.0 against 23.4); the perf line nothing
  measured (23.3 and 23.8 without it). **The M10 image beside this
  one**, idle, compute and scroll back to back: 22.7, 18.2 and 23.2 %
  against 23.3, 18.9 and 23.8 %, 2-3 % more host cycles an instruction,
  which is D12's larger interpreter and the SWD block's copy.
- **The UART soak passes** on the tier-2 image (`out/m11/soak/
  soak-20261116-102357.log`): 32.6 minutes, one boot, 389 heartbeats,
  rt 0.999 at worst and 0.9996 on average, and zero late fields, slips,
  dropped snapshots, lost keys, I2C errors, undocumented opcodes,
  dropped log lines, underruns, late refills and PCM overflows at the
  end; the sound bus moved in all 359 heartbeats after the program
  started, the program's count rose in each of the 24 screen dumps of
  29 that showed it, and the program read both typed keys (11 H, 13 J);
  core 0 busy 19.9-23.8 %, audio consumed at 36,624-36,625 Hz, the die
  at 20 C, on battery from 95 % to 94 %. Three heartbeat lines were
  garbled in the capture.
- **Two soaks failed first**, and what they found was fixed: three
  snapshots superseded in 31 minutes, each a full repaint with a change
  of border colour, 22 ms against a 16.7 ms field (the border is 43,008
  pixels to the picture's 49,152), fixed by leaving the border to the
  next present; and a program that showed its count in too few dumps
  and sounded too seldom for a five-second window, fixed in `soak.bas`
  with `test_soak` checking both. The check now starts at the boot
  banner, since the capture opens on the image that ran before.

**The release soak passes**, 2026-11-16, the `-DPICO_COCO_UART=OFF`
image, its counters read over SWD with both cores running
(`tools/swd-counters.py`, `out/m11/soak/swd-20261116-113457.log`). The
owner put `SOAK.CAS` (`test_soak --write`) on the card and typed
`CLOAD"SOAK"` and `RUN` on the PicoCalc. 30.0 minutes, 91 samples 20 s
apart, one boot, rt 1.000 in every window; zero late fields, slips,
dropped snapshots, lost keys, I2C errors, undocumented opcodes,
underruns, late refills and PCM overflows; the card's changes and the
parks unchanged from the program's start; the count rising in each of
the 75 screen dumps of 90 that showed it, from 164 to 316; the program
reading H and J, pressed by the owner, 20 key events from the PicoCalc's
keyboard; core 0 busy 17.9-21.4 %. A first sampling 10 s apart, the
half hour before, was as clean on every counter but failed the check:
a pass of `soak.bas` takes about 12 s, so two samples could fall in one
pass, and no key was pressed during it.


**Measured**: the tier-2 image with the UART on port 0, 169,936 bytes
of text and 304,132 of bss, against M10's 161,208 and 304,132. The
interpreter in SRAM at tier 2: `mc6809_run` 33,578 bytes, `page2`
5,162, `page3` 3,414, against 28,860, 3,806 and 1,620 before D12; with
`ea_indexed` and `attention`, about 45 KB, the top of §16's 30-45 KB.
`arm-none-eabi-nm` shows each tier's functions where they belong:
`attention` and `bus_read_slow` in SRAM from tier 1, `mc6809_run` and
`page2` from tier 2.

**Not checked:**

- The owner on the panel with this image.
- The archive's keys and joysticks (M12's layouts), and the Dragon's
  archive (M14).
- What the 17 split titles should look like (M12).
- A real 6809 against the oracle's undocumented trials: XRoar's model
  is hoglet67's measurements.
- Taxi and Bible Stories Adventure on the device: over the deck's 64 KB.

## M10: snapshots

On branch `m10`, 2026-11-15 (`design.md` §17). On the owner's board.
**Done** on the host and the board; not yet tried by the owner on the
panel.

**Built.** In the core: `snapshot.c` and `snapshot.h`, pico-oric's
format with the CoCo's fields, and `coco_restored`. In the port:
`snapio.c` (four slots in `/coco/snaps/`), the deck's part in
`tapeio.c` (`tapeio_media`, `tapeio_restore`), and the Snapshots page
in `menu.c`. `design.md` §12.5 and §14 say what was built. New tests:
`test_snapshot`, on a ROM of its own so that CI runs it, and
`test_snapshot_rom` over the real ROMs, with `snap_util.h`, all from
pico-oric's.

**Checked on the host** (Apple clang, 2026-11-15):

- `test_snapshot` saves on its own ROM (the field interrupt counted,
  the DAC stepped every pass, a CWAI every 64th) at a field's end,
  inside CWAI, at a boundary with a PIA's rise due, between an
  interrupt's entry and its handler's read of $FF02 (IRQ held, the CPU
  masked) and at the fast rate, and restores each into a machine given
  values a running one would not have. Each is identical to the
  original straight after the load and 150 fields on, by every field of
  `coco_t` that is machine state and the page table, and sample for
  sample. The control, a state one cycle out on the ROM without the
  CWAI, does not meet; with the CWAI it does, the wait for the field
  interrupt bringing the two back into step.
- It refuses, each leaving the machine as it was: a flipped RAM bit, a
  short file, a foreign magic, a newer version, a wrong length; sixteen
  fields outside what a running machine keeps, each with a good CRC (a
  RAM of 8K, a machine of 7, unknown bits, a wait of 3, a tick rate of
  12 and one the SAM's rate does not give, alone, with its control,
  a trap point off its page, a sound level past full scale, the
  field's start, HS and a rise due far from now, `cyc0` past the cycle
  count, a line of 2^24 ticks); another field, BASIC, RAM, cartridge,
  CART line and trap; a save and a load while a tape request waits; and
  a second pass cut in the RAM, `SNAP_TORN`. A state for 64K checked
  in 16K names its machine, and loads once the machine is powered on
  as it.
- `test_snapshot_rom`: Extended Color BASIC in 64 KB running a loop
  that prints and plays SOUND, restored into a machine listing another
  program; Color BASIC 1.1 in 4 KB, refused by a 16 KB Color BASIC 1.3
  as another ROM and loaded once powered on as its info says; a CLOAD
  of a 40-line program saved with the trap's page hot and again between
  blocks, restored into a machine whose deck has the same tape at the
  same place, the load going on the same and the program running. Each
  identical straight after and 150 fields on, sample for sample, with
  the same screen.
- **Bugs planted one at a time**, each failing `test_snapshot`: a load
  that forgets the rises due, the CPU's wait, `cyc0`, the tick rate, HS
  seen, stale, active, latch, NMI armed, a PIA's IRQ output or C1, the
  sound level, the sound fed, the video bits or the trap's hot page; the
  tick-rate, field-start and trap-point checks planted out; the load's
  busy check and the RAM check planted out; `coco_restored` without the
  PCM's level, the sample grid's restart, the page table or the IRQ
  lines. Before the loaded-into machine was poisoned, the PIA outputs,
  stale, active and the sound level passed by being equal in both; the
  wait and the map passed until the poison set them too. The explicit
  `mc6809_attn` in `coco_restored` was dropped as redundant:
  `update_irq` works the attention out. `test_snapshot_rom` fails for
  the trap's page, the sound level, the sample grid and the page table;
  it does not see the rises due or `cyc0`, equal at its boundaries.

All 27 host tests pass.

**Checked on the board**, 2026-11-15: the owner's Pico Plus 2 W, the
`-DPICO_COCO_UART_PORT=0` image (`e035631-dirty`, the M10 tree), driven
over the UART. Capture in `out/m10/run1.log`, not committed.

- A program counting and playing SOUND saved in slot 1, 301 ms; broken,
  `NEW`, and a different program run; slot 1 loaded in 160 ms, the
  first program going on from where it was saved, the deck's
  `TAPE01.CAS` back in at its place.
- The machine set to 16 KB Color BASIC on the Machine page and a
  program run; slot 1 loaded in 170 ms, powering on as 64 KB Extended
  Color BASIC first, and the count went on.
- Doodle Bug started from the Machine page and saved in slot 3, 241 ms;
  the cartridge taken out, BASIC up; slot 3 loaded in 203 ms, powering
  on with `Doodle Bug.ccc` read from the card, the game resumed in its
  graphics mode (VDG $F8, SAM V6).
- The empty slot 2 refused, the game running on.
- Zero underruns and zero late refills through it all; idle core 0
  busy 22.2-23.0 %, as M9's.

**Measured**: images 161,208 bytes of text and 304,132 of bss with the
UART on port 0, against M9's 151,632 and 300,548; 158,228 and 302,056
without the UART. A first `snapio_machine` read a state's cartridge
through a 16 KB buffer of its own, 20 KB of bss in all; it now reads
straight into the boot's buffer, and puts the running cartridge's
image back from the machine's window if the read fails.

**Not checked:**

- The owner on the panel.
- On the board: a load cut between its passes, a slot recovered from
  its `.NEW`, a state whose tape is missing from the card, and a state
  with the deck part-way through a tape.
- A Dragon's state, refused while the Dragon is frozen.
- The release build on a board.

## M9: card, settings, the menu, cartridges, the tape trap

On branch `m9`, 2026-11-15 (`design.md` §17). On the owner's board.
**Done**: every criterion of §17's row met, the last by the owner.

**Built.** In the core: the tape trap (`tape.c`, `cas.c`), the ROM
cartridge and its CART line (`coco.c`), the settings file's parser and
rewriter (`settings.c`, from pico-oric), and the status line's text.
In the port: `park.c`, `settingsio.c`, `menu.c` (from pico-oric),
`tapeio.c` (new, for CAS), cartridge listing and loading in `card.c`,
and core 0's park between fields. `design.md` §12.2, §12.3, §12.6 and
§14 say what was built. New tests: `test_tape`, `test_cart`,
`test_settings`, and the status line in `test_status`. The owner settled two things on 2026-11-15: the CoCo's
word is *disk*, so the card's folder is `/coco/disks/` and the menu
says Disks; and a 4 KB CoCo runs Color BASIC 1.1 alone, never 1.3, Extended
or Disk BASIC (`roms_basic_for`, `test_roms`; the disk part is M13's
to apply). `media/` is a
gitignored staging area for the owner's cartridges and tapes, which the
host tests load when they find them.

**Checked on the host** (Apple clang, 2026-11-15):

- `test_tape` holds the trap's state to the ROMs' own routines, and
  eleven bugs planted one at a time each failed it (`design.md` §12.3).
  It round-trips `CSAVE`/`CLOAD` in 64 KB with Extended and in a 4 KB
  Color BASIC 1.1, and `CSAVEM`/`CLOADM` 256 bytes, and checks the
  requests: a tape found by name with the deck empty, a name missing
  from the tape, and giving up with the program kept.
- The six CAS files staged (Color Computer Demo, Extended Color Basic
  Demo, Graphic Pak, JOEY, PIPES, RALLYSG) each load without an I/O
  error; JOEY starts itself.
- `test_cart` starts a cartridge of its own through the CART line, with
  the control (no Q clock: BASIC boots to OK) failing to start it; the
  five `.ccc` images staged (Color Logo, Doodle Bug, Dungeons of
  Daggorath, EDTASM+, Poltergeist) each start.
- The trap costs the idle prompt nothing: 7.0–7.2 ns an instruction with
  it and without, against +58 % for a page always slow.
- The XRoar trace diff still agrees through boot and `PRINT 2+3`
  (2,187,479 instructions).

All 24 host tests pass.

**Checked on the board**, 2026-11-15: the owner's Pico Plus 2 W, the
`-DPICO_COCO_UART_PORT=0` image, driven over the UART. Captures in
`out/m9/`, not committed.

- Boot unchanged: `OK` at field 77; idle core 0 busy 22.6 %, against
  M8's 22.4 %.
- The menu over the UART: the Tapes page listed the card's two tapes.
- `CLOADM"CCDEMO"` with the deck empty found `Color Computer
  Demo.cas` by its first file's name, 56 ms parked; `EXEC` ran it.
- A new tape `TAPE01.CAS` made on the Tapes page; a two-line program
  `CSAVE"M9"`, written to the card in 63 ms parked, then `NEW`,
  `CLOAD"M9"` and `RUN` printed it back.
- `CLOAD"NOPE"`: "NO NOPE ON THIS TAPE" on the status line, the reset
  button pressed, the program kept.
- The Machine page listed the card's five cartridges; Doodle Bug applied
  and started (VDG in a graphics mode); taken out again.
- RAM set to 4K on the Machine page: COLOR BASIC 1.1 started, and
  `PRINT MEM` gave 2,343.
- Save settings wrote `/coco/coco.ini`, 68 bytes; after a reset the boot
  read it and put `TAPE01.CAS` in the deck.

**Checked by the owner** on the Plus 2 W, 2026-11-15: a game loaded from
tape and played, and a game from a cartridge played, with the machine at
4 KB; the menu and pause looked right on the panel.

**Measured**: images 150,648 bytes of text and 292,356 of bss with the
UART at the first port commit; 151,632 and 300,548 with 1.1's image kept
apart for 4 KB. The deck's 64 KB and the cartridge's 16 KB are most of the growth
of 117 KB since M8.

**Not checked:**

- Exit to shell.
- A tape larger than 64 KB, which is refused.

## M8: audio

On branch `m8`, 2026-11-15 (`design.md` §17). On the owner's board.
**Done**: every criterion of §17's row met, the last by the owner.

**Built.** The sound bus in `coco.c` (§10): the DAC, the single bit and
the multiplexer as XRoar's measured voltages, in exact integers, the bus
holding its level with nothing driving it, recomputed on every write to
PIA1 and to PIA0's control registers and stamped with the instruction's
start; PIA1 PB1 reads it back. `pcm.*` from pico-oric, in ticks, its
scale in Q48 (§10, EL §6.1). From pico-oric, renamed: `audio.*`,
`test/host/sdk_sim/`, `test_audio_port` (its tone now a square stepped
as the DAC is). Core 0 paced on the audio queue, `PICO_COCO_AUDIO=OFF`
the timer's control, `PICO_COCO_FORCE_LATE` the scratch build; the
heartbeat's audio line; `UR` on the perf line in place of the field rate
(§9.6). `COCO_TICK_HZ` moved to `config.h`. The harness's `guest_t` has
an `after_field` hook, where the audio tests drain. `perf-run.sh` has a
`sound` workload. New tests: `test_audio`, `test_audio_rom`,
`test_audio_port`, and `sound_model.h`, the independent model.

**Checked on the host** (Apple clang, 2026-11-15):

- **Every sample to 1 LSB.** `test_audio` runs a 6809 program of its own
  writing the bus's pins from 24 random scripts (the DAC and its
  direction, the single bit and its direction, PIA1 CB2, PIA0 CA2 and
  CB2, gaps of 1 to 65,000 loops): 8,692,507 samples, 8,047 changes of
  level, every one equal to the model with the DC blocker off; with every
  record a cycle late the model differs by 1,300. `test_audio_rom`
  boots Extended Color BASIC 1.1 and plays four `SOUND` tones and seven
  `PLAY` notes: 1,493,100 samples since power-on, 10,362 changes, every
  one equal.
- **Pitch.** `SOUND 1, 100, 200, 255`: the loop 5,200, 3,220, 1,220 and
  120 cycles, which is 20 (256 − T) + 100, read off the log at the four
  tones; off the output 170.800, 275.931, 728.004 and 7,404.979 Hz
  against 170.797, 275.933, 727.994 and 7,404.805 from the edges
  (interrupts included), within 2.4 parts in 10^5; the next tone up does
  not pass. `PLAY` O2 C to B: loops of 6,859 to 3,627 cycles, -0.26 % to
  +0.24 % from equal temperament (A at 219.604 Hz against 220), the
  output within 2 parts in 10^5 of the edges. What is heard is about
  0.7 % flatter than the loop: the field interrupt lengthens a step.
- **Silence.** The boot and two seconds at the prompt never move the bus.
- **The parts**: the sample count is floor(ticks × den / num) after
  20,000 random runs, from 0 and across the 32-bit wrap; the DC blocker
  comes to rest at exactly 0 from either level; PB1 reads low from DAC
  $44 up and high at $40 with the multiplexer on the DAC, and the bus
  holds with it off.
- **`test_audio_port`**, `audio.c` on the simulated DMA: 59,886 samples
  played as pushed, none wrong, each twice; the square at 1,008.038 Hz
  in the ring against 1,008.039; a dry queue counts underruns and plays
  silence; a held IRQ counts 3 late refills and playback carries on;
  muted still consumes; half volume scales.
- **Bugs planted** one at a time in a scratch copy, each failing:

  | Bug | `test_audio` | `test_audio_rom` |
  |---|---|---|
  | PIA0 CA2 as an input reads low | fails | passes |
  | The bus does not hold | fails | fails |
  | Stamped at the access, not the instruction's start | fails | fails |
  | The DAC's input bits read low | fails | passes |
  | The single bit's low and high rows swapped | fails | passes |
  | The idle tape at 0, not half | fails | passes |
  | The PCM's boundary carry dropped | fails | fails |

- **The trace diff still agrees** with XRoar 1.13, PB1's feedback now
  from the bus: 64 KB Extended through `SOUND 100,5`, `PLAY "CDE"` and
  `SOUND 200,3` (4,670,464 instructions), 16 KB through `PRINT 2+3`, a
  4 KB Color BASIC 1.1, and the Dragon 32.

All 21 host tests pass.

**Checked on the board**, 2026-11-15: the owner's Pimoroni Pico Plus 2 W
(RP2350B, chip revision 2, `7458DC82A89AAC12`), 150 MHz, the
`-DPICO_COCO_UART_PORT=0` image, Pico SDK 2.3.1, Arm GNU 15.2.Rel1, tier
2. Captures in `out/m8/`, not committed.

- `OK` at field 77, 18,433,344 ticks, as in M7.
- **Paced on the queue**: 36,623.9–36,624.6 samples consumed a second
  against the PWM's 36,621.09, within the 128-sample granularity, rt
  0.999–1.000, in every window of every workload.
- `SOUND 100,30`, `PLAY "O2CDEFGAB;O3C"` and a sweep of 128 `SOUND`
  tones typed over the UART: up to 14,670 changes of the bus a window,
  **zero underrun samples, zero late refills**, no PCM overflow.
- **Audio's cost**, against the timer's control in the same sitting
  (`out/m8/audio`, `out/m8/timer`, eight windows each): idle 22.4 %
  against 21.6 %, scroll 23.0 % against 22.1 %, sound 22.9 % against
  22.2 %; 0.7–0.9 points, seen as 4 % more host cycles an instruction
  (128.6 against 123.2 idle), as EL §6.3 has it.
- **The late path forced** (`PICO_COCO_FORCE_LATE`, core 0's interrupts
  held off 9 ms every 250 fields, the sound workload): each stall counted
  3 late refills, no underrun and no storm, 36,547 samples consumed a
  second, playback carrying on and the guest at rt 0.996–0.998.

**Checked by the owner** on the Plus 2 W, 2026-11-15: `SOUND 100,30`
measured at 275 Hz off the device, against 275.93 Hz from the host's
edges with the field interrupt included (277.92 Hz for the loop alone);
`PLAY "O2A"` at 217 Hz, against 218.16 Hz (219.60 for the loop, 220
tempered). Both readings are low by 0.3–0.5 %, alike; the board's
own clock is not the cause, consuming 36,624 samples a second against
the PWM's 36,621.09, so the difference is taken as the measurement's.

**Measured**: images 120,060 bytes of text and 175,732 of bss with the
UART; 117,384 and 173,660 without. Core 0's stack high-water mark 1,468
of 2,048 bytes.

**Not checked:**

- The loudness: by the level model, BASIC's staircase from $02 to $FE
  swings 0.96 of the bus's full scale, about ±490 of the PWM's ±1,024
  after the DC blocker at full volume (worked out, not measured). Volume
  is M9's.
- A soak: M11's.
- The build without the UART on the board (it builds).
- The tape and cartridge sources: M9 and M12.

## M7: the CoCo on the device

On branch `m7`, 2026-11-15 (`design.md` §17). On the owner's board.
**Done**: every criterion of §17's row met, the last by the owner.

**Built.** Core 1's ROM job (`card.c`) hashes every file in
`/coco/roms/` as before and reads again the images the CoCo boots from,
each chosen by SHA-1: Color BASIC 1.3 (1.1 without it) for $A000 and
Extended Color BASIC 1.1 for $8000. `roms.c` decides what can start and
draws the missing-ROM page, which offers a Color BASIC alone on ENTER;
a card put in while the page is up is read again, with pico-oric's
claim between the cores (`handoff.h`). Core 0 (`core0.c`, from
pico-oric's M7) loads the ROMs, powers on, and runs `coco_run_field` a
field at a time against an absolute deadline in master-oscillator ticks
(`COCO_TICK_HZ`), keys from the keyboard and the UART into `keymatrix`
before each field, the snapshot into pico-oric's pool after it, Alt+K
the reset button. Core 1 presents through the core's `present_plan` and
`mc6847_render_line` (`display.c`, from pico-atom's), with the border
drawn when its colour changes and the perf line at the top in the VDG's
glyphs (`status.c`, from pico-oric's, and `test_status`). New in the
core: `textpage.c`, the screen read as text (the boot's `OK`, the
UART's screen dump, and now the host harness's `guest_row`) and pages
written as frames (`test_textpage`; `test_boot` holds a page written
from a booted screen to the snapshot of that screen, byte for byte on
every line); `fieldlog.c`, a field's end as a line. Tools:
`coco-fields` (the host's 150 fields), `page-ppm` (the pages, to look
at), `uart-screen.sh`, `perf-run.sh` and `perf-summary.sh` (from
pico-oric's). `test_boot` boots Color BASIC 1.1 in 64 KB as well, the
page's fallback without 1.3.

**Checked on the board**, 2026-11-15: the owner's Pimoroni Pico Plus 2 W
(RP2350B, chip revision 2, `7458DC82A89AAC12`), 150 MHz, core rail
~1100 mV, die 19–20 °C, the `-DPICO_COCO_UART_PORT=0` image, Pico SDK
2.3.1, Arm GNU 15.2.Rel1, tier 2, flashed over SWD and read over UART0,
the card with the owner's five ROMs. Captures in `out/m7/`, not
committed.

- **Extended Color BASIC boots**: `OK` at field 77, 18,433,344 ticks
  (1.287 s of guest time) after power-on, 1.274 s of wall time after
  it, and 1.933 s after the board's reset: 35 ms to start core 1,
  424 ms in `lcd_init`, 192 ms for the card (a 15 ms warm mount, five
  files hashed, two read again in 32 ms), then the ROM's own boot.
- **The first 150 fields equal the host's.** A build with
  `-DPICO_COCO_FIELD_LOG=ON` recorded the registers, cycle,
  instruction and tick counts at the end of each of the first 150
  fields and logged them after (none dropped); `coco-fields` on the
  host, the same loop with the same ROMs, printed the same 150 lines
  (`cmp`), field 150 ending at 35,876,256 ticks.
- **Typed over the UART**: `PRINT 2+3` printed 5, and `10 FOR I=1 TO
  3:PRINT I*I:NEXT` with `RUN` printed 1, 4 and 9, read back with
  `uart-screen.sh`.
- **Real time.** Five workloads, one boot each, 8 or 9 five-second
  windows after the program started (`out/m7/t2`): rt 1.000 in every
  window, no field late, no slip, no snapshot dropped, no undocumented
  opcode. Core 0 busy and host cycles an instruction:

  | Workload | busy | guest | host cyc/insn | E cyc/insn | snapshot |
  |---|---:|---:|---:|---:|---:|
  | idle, at `OK` | 20.9 % | 17.5 % | 119.4 | 4.06 | 3.39 % |
  | compute, a float loop | 16.7 % | 13.3 % | 95.8 | 4.29 | 3.39 % |
  | scroll, `PRINT` without newline | 21.5 % | 18.0 % | 139.5 | 4.61 | 3.39 % |
  | pmode4, `LINE` and `PCLS` in PMODE 4 | 16.6 % | 13.1 % | 108.9 | 4.94 | 3.45 % |
  | set, random `SET` blocks | 16.7 % | 13.3 % | 92.2 | 4.13 | 3.39 % |

  Against M2's gate, 88–113 host cycles on the CPU alone (§7.5), the
  whole machine with core 1 presenting takes 92–140; the 12–13 % share
  the gate projected is 13–18 % of guest time here, and 17–22 % with
  the keys and the snapshot. Idle is the busiest but one: BASIC's
  keyboard scan, which reads the PIAs through the slow path.
  Presents: at most 12.5 ms, a full repaint, in text; 22.0 ms in PMODE
  4, where `PCLS` repaints every band. pmode4 counted one split field
  (§9.4), in the second it switched to graphics.
- **The perf line costs nothing measured**: without it (the control,
  same sitting, idle and scroll) busy read 20.9 % and 21.4 %, against
  20.9 % and 21.5 %.
- **The snapshot costs 3.4 % of core 0**, about 565 µs a field against
  §9.3's estimate of tens of microseconds. Moved to tier 1
  (`coco_video_snapshot`, `coco_vram_index`, the SAM counter's
  functions) it read 3.17 % against 3.39 % in the same sitting, so the
  cost is the work, not flash. Not kept: M11's perf pass has it.

**Measured**: stack high-water marks, core 0 1,352 of 2,048 bytes (892
in M6; the log's 512-byte line under the heartbeat's formatting), core
1 920. Images: 116,616 bytes of text and 165,356 of bss with the UART
(either port), 113,908 and 163,280 without.

**Looked at on the host**: the missing-ROM page in each case (no card,
a card that does not mount, no `/coco/roms/`, nothing known, Color
BASIC 1.3 alone, 1.1 alone), rendered by `page-ppm` (`out/m7/page-*`).
The first draft ran the offer into the footer on the 1.3 page; the
footer is two lines now.

**Checked by the owner** on the Plus 2 W, 2026-11-15, §17's last
criteria: the banner and `OK` on the panel; a program typed on the
PicoCalc's keyboard and run; `PMODE 4,1:SCREEN 1,1:PCLS:CIRCLE(128,96),80`
drawn in artefact colours inside the buff border; and, booted with the
card out, the page saying there is no SD card, and the machine starting
when the card went back in.

**Not checked:**

- The build without the UART on the board (it builds).
- The page's ENTER on the board.
- A card pulled while the guest runs (logged only: card work waits for
  M9's park).
- Alt+K, the reset button, on the board.
- Artefact colours against XRoar's or a real set's, beyond the owner's
  eye on one drawing.
- Alt+0 arriving as `0` with Alt held (§11.3), still unseen.

All 18 host tests pass.

## M6: board bring-up and the card

On branch `m6`, 2026-11-15 (`design.md` §17). On the owner's board.

**Built.** pico-oric's port drivers copied and renamed, unchanged since
its own M6: `southbridge.*`, `kbd.*`, `log.*`, `lcd.*`, `sd.*`,
`storage.*`, and `diskio.c` and `fatfs/ffconf.h` as its M6 had them (the
shell's clock for file times comes with card writes). FatFs comes from
the SDK's TinyUSB copy, as the Oric's does. Adapted from the Oric's M6:
`display.*`, the corner-coded test pattern on the picture's 256×192 at
(32, 64) and the blit timings; `card.*`, which lists `/coco/roms/`,
hashes each file a sector at a time and names it by SHA-1, its FatFs
objects static (below), its slot debounced for 500 ms (below); `core1.*`,
southbridge, LCD, card, then the 30 Hz keyboard poll, the slot and the
log, with a card that went in and found no volume tried again up to three
times, 500 ms apart, while it stays in; `handoff.*`; and `main.c`, where
core 0 logs every key event, from the keyboard or the UART, with the cell
keymatrix would press, and a heartbeat. New: both stacks painted at boot
and their high-water marks on the heartbeat (§16, `board.c`).
`tools/uart-type.sh` copied. `test_romset` hashes in `COCO_CARD_CHUNK`
pieces, the size `card.c` reads. `romset_identify_digest` was already here
from M3.

**Checked on the board**, 2026-11-15: the owner's Pimoroni Pico Plus 2 W
(RP2350B, chip revision 2, `7458DC82A89AAC12`), 150 MHz, core rail
~1100 mV, die 19–20 °C, the `-DPICO_COCO_UART_PORT=0` image (its DS3231
holds GP4/GP5), Pico SDK 2.3.1, Arm GNU 15.2.Rel1, flashed over SWD and
read over UART0. Captures in `out/m6/`, not committed.

- **The test pattern**, by the owner's eye: the grey frame on all four
  panel edges, the white border on the picture's rectangle, red, green,
  blue and yellow in their corners.
- **Every key**, pressed by the owner, alone, with Shift, on the Alt layer,
  F1–F10, and some held: 654 events over 130 heartbeats, each counted by
  core 1 and logged by core 0, and every release paired with a press of
  the same physical key once letters, shifted punctuation and the
  MCU's Shift chords are folded to their key, as `keymap_picocalc_canonical`
  does. 72 physical keys; none left down. Holding Right or `n` sent more
  presses and one release, and Shift and the F-keys sent held events, as
  hardware-notes §6.2 has it. F7–F9, `` ` ``, `{ | } ~` and Caps Lock
  reach no cell, as the table means.
- **UART keys**, typed with `uart-type.sh` (`a A ! @ 0`, CR, Ctrl-A, F1,
  Esc, `^`), arrive as the keyboard's own events, Shift and Ctrl around
  the key, each logged with the cell keymatrix binds: `@` row 0 col 0
  with SHIFT taken away, `A` row 0 col 1 with SHIFT taken away.
- **The card.** With no `/coco/roms` it says so. With the owner's five
  ROMs there, each was recognised by SHA-1 as its own image, at boot and
  after each of two swaps without a reset, each swap seen as out then in.
- **Zero I²C errors and zero ring overflows** in every run, the longest
  being the owner's 650 s.

**Measured** (one boot each unless given): an I²C register read 4.86 ms;
an empty keyboard poll 4.85–4.86 ms; at 75 MHz, the 256×192 picture in one
colour 11.48 ms, row by row 11.51 ms, one 256-pixel row 68 µs, the whole
panel 23.90 ms; a cold mount 195–197 ms (three), a warm one 14.6–15.6 ms;
an 8 KiB ROM opened, read and hashed 12.4–12.8 ms, the 16 KiB one
21.1–21.6 ms. Stack high-water marks: core 0 892 of 2,048 bytes, core 1
780 with no ROM directory and 824 hashing five files. Images: 53,756 bytes
of text and 8,952 of bss with the UART (either port), 50,016 and 6,880
without.

**Found and fixed on the board:**

- **Core 1's stack reached 1,660 of its 2,048 bytes** on a run that
  opened no file. `card.c` had a `FIL` (with its 512-byte sector), a
  `DIR` and a `FILINFO` as locals, and the compiler inlined the helpers
  that declare them into the job's frame. Made static, 780; with five
  files hashed, 824. hardware-notes §2.3.
- **The first swap failed**: the card was seen out and in, and the job
  250 ms after card detect settled found no volume (`FR_NOT_READY` after
  3.8 ms: no reply to ten `CMD0`s). Card detect did not move again. The
  debounce is now 500 ms, which hardware-notes §7.1 had found reliable on
  later drivers, and two swaps after it mounted first time.
- **The key log looked keys up by canonical code**, so `@` showed as the
  CoCo's `2`. keymatrix binds a press by its code; the log does too.
- **The first poll of a boot read 16 stale events** in 83.6 ms: presses
  made while M2's bench image, which never polls, was running.
  hardware-notes §6.1.

**The board.** §17 asked for a Plus 2 W and a Pico 2 W. The owner,
2026-11-15: the Plus 2 W is the one board, and the second board is M16's
release run. §17's row now says so.

**Not checked:**

- A Pico 2 W, and the default UART1 build on any board (M16).
- The build without the UART on the board (it builds).
- The card retry: with the 500 ms debounce no swap needed it, so the path
  that tries a silent card again has not run.
- A card pulled during a job; card writes, which nothing does yet (M9).
- `lcd_init` sleeps on core 1, harmless while core 0 waits at boot, as
  it does here; it must stay before the guest starts (M7).
- The presenter, the status and perf lines, the guest (M7); audio (M8).

All 16 host tests pass.

**CI** on GitHub, 2026-11-15, PR #7: green on both builds. The firmware
job built both images, with and without the UART, with FatFs taken from
the SDK checkout's TinyUSB submodule; the host job ran all 16 tests.

## M5: the keyboard, on the host

On branch `m5`, 2026-11-15 (`design.md` §11, §17). Host only.

**Built.** `src/core/keymatrix.c` and `keymatrix.h`, pico-oric's held-key
set adapted to the CoCo: the queue that never loses a release, canonical
codes, the binding fixed at press, the replay paced for the ROM, the
Alt layer, the menu's requests and the text path for the UART. What
changed is the guest's: an entry may take the guest's SHIFT away
(`KM_NOSHIFT`) as well as add it, the latest key down that says anything
about SHIFT decides it, held keys are kept in the order they went down,
both Shifts are the one SHIFT, and Ctrl reaches nothing. The guest's
SHIFT changes a field ahead of the key that changes it.
`src/core/keymap_picocalc.c`, the table, written from the sweep below
(§11.3). `config.h` gains the queue's sizes and the replay's 4 fields
held and 2 up. The host harness types on a CoCo through PicoCalc events
and `keymatrix_field` a field, as the firmware will, and on a Dragon by
M3's table, straight into the matrix. `test_keymap` (no ROM) and
`test_keyboard` (the ROMs) are new. No layout code was copied: layouts
come with the keyboard joystick in M12.

**Checked on the workstation** (macOS, Apple clang 21.0.0; the owner's
ROMs):

- **The matrix, by the ROMs** (§11.2, §18). Every one of the 56 cells
  pressed at the prompt, alone and with SHIFT, in Color BASIC 1.1, Color
  BASIC 1.3 and Extended Color BASIC 1.1 in 64 KB, and what POLCAT
  (through its vector at $A000) returned read back. The three ROMs agree
  in every cell. Letters are the same with SHIFT in upper case; SHIFT+@
  is $13; SHIFT+0 returns nothing and flips CASFLG at $011A; the arrows
  are $5E $0A $08 $09, and with SHIFT $5F $5B $15 $5D; CLEAR is $0C, and
  $5C with SHIFT; BREAK is $03 either way. The four cells of row 6
  without a key decode bytes past the ROM's table. Kept as the sweep in
  `test_keyboard`.
- **Every table entry typed through the replay into each ROM**: the 111
  entries with a cell, each as the PicoCalc would send it (inside Shift
  where the PicoCalc shifts it, inside Alt for the Alt layer), and POLCAT
  returned exactly the one code the table means; Alt+0 returned nothing
  and flipped CASFLG. On the screen: Backspace rubs out, End and
  Alt+Left erase the line, Tab clears the screen, Esc stops a running
  program with `BREAK IN 10`, and Alt+0 twice turns lower case on and
  off.
- **The hold and the gap** (§11.1). "AABBAB112" typed straight into the
  matrix from 240 phases a thousand ticks apart: 1.3 types it at 2 fields
  held and 1 up, 1.1 and Extended need 3 held. The controls fail: a field
  fewer held, and no field up. 48 phases at 5,000 ticks found Extended's
  need as 2; the window where it loses a key is a few thousand ticks
  wide. A key held 300 fields types once. Through the replay a line of 10
  keys arriving in one poll takes 59 fields, 5.9 a key.
- **The long program.** 60 lines of `n PRINT n*n`, each line arriving in
  one poll, through the replay: all 60 stored in each ROM (counted along
  the line links from TXTTAB at $19), and `RUN` printed through 3600.
  Straight into the matrix at each ROM's minimum it stored 60, 60 and 59
  (Extended, typed at 2 fields, below its 3); at the replay's 4 and 2, 60;
  at 1 field held, the control, 7, 8 and 10.
- **Type-ahead**: XYZ typed during a loop, then `INKEY$` twice reads Z
  and nothing, and the prompt is empty. The BREAK check keeps the last
  key it saw.
- **The tests bite.** Planted one at a time: `[` on UP failed both tests;
  `@` without `KM_NOSHIFT` failed both; no lead before a key that changes
  SHIFT failed `test_keymap` (8) and passed `test_keyboard`, as the ROMs
  at the prompt never caught a scan straddling the field boundary; the
  replay at 2 held failed `test_keyboard` (4); no gap failed it (12); Ctrl
  ignored failed `test_keymap`. Removing a held key out of order failed
  neither, until a test of three keys held and the first let go was
  added to `test_keymap`, which then failed.
- **The trace diff still agrees**: Extended Color BASIC in 64 KB through
  `PRINT 2+3`, 2,187,479 instructions (its typing is XRoar's, not the
  replay).
- All 16 host tests pass. Both firmware builds are clean and unchanged
  in size (22,772 and 20,940 bytes of text): the image does not yet run
  the machine or link the keyboard. The new sources compile under the Arm
  GCC 15.2 with `-Wall -Wextra -Werror`, but for `guest.c`, whose
  `dirent.h` newlib lacks, as before.

**The Dragon is frozen until M14** (the owner, 2026-11-15). M5's "the
Dragon's matrix as a second table" moved to M14; `test_boot` still types
into the Dragon 32 by M3's table, and passes.

**Not checked:**

- Anything on a device: the southbridge's events through the queue from
  core 1, and a person typing (M6, M7). That Alt+0 and Alt+`@` arrive as
  `0` and `@` with Alt held is read from the MCU's source, not seen.
- What games read: SHIFT alone, keys held together, a scan between the
  field's boundary and the key's lead. The joystick buttons sharing the
  rows (M12).
- Lower case typed: Alt+0 is shown to flip CASFLG, not letters typed in
  lower case afterwards.
- Disk BASIC's and other ROMs' keyboard routines (M13).

**CI** on GitHub, 2026-11-15, PR #6: green on both builds. The host job
(Ubuntu, GCC) ran all 16 tests: `test_keymap` ran, and `test_keyboard`,
`test_boot` and `test_screen` skipped, as they must with no ROMs. So the
sweep, the hold and gap and the long program are checked on the
workstation only. The firmware job built both images, with and without
the UART.

## M4: video, on the host

On branch `m4`, 2026-11-15 (`design.md` §9, §13.1, §15.2, §17). Host
only.

**Built.** `src/core/sam6883.c`, the SAM's video address counter, its
dividers and its clears on HS (§9.2). `mc6847.c` and `mc6847.h`, adapted
from pico-atom's for the CoCo's wiring: semigraphics 4 and 6 by GM0, INV
on bit 6, the external case showing the byte's own bits, the twelve
colour indices in XRoar's order, the artefact colours by XRoar's simple
rule in two phases, the mono palette and the dark backgrounds.
`mc6847_font.c`, pico-atom's copy of XRoar's character ROM, unchanged
(`THIRD-PARTY.md`). In `coco.c`: `coco_video_snapshot`, the 192 lines of
fetched bytes through the counter (§9.3); `coco_run_field` running on to
the next field's first active line, where the snapshot is taken (§13.1);
the count of fields whose video bits changed during active lines
(§9.4). `present.c`, the presenter's plan of dirty bands, and
`snappool.c`, pico-oric's pool. On the host: `test_vdg_oracle` with its
driver `xroar_vdg.c`, which links XRoar's `mc6847.c` and `mc6883.c` from
the pinned checkout as the CPU oracle links its `mc6809.c`;
`test_mc6847`, `test_video`, `test_present`, `test_screen`,
`test_mc6847_golden` and `tools/vdg-ppm.c`, with 25 golden images in
`test/golden/`.

**Checked on the workstation** (macOS, Apple clang 21.0.0; XRoar 1.13,
`af501b71`; the owner's ROMs):

- **The picture agrees with XRoar's, pixel for pixel.** For each of the
  eight SAM modes against each of the ten VDG modes (alphanumeric with
  INT/EXT low and high, and the eight graphics modes), in both colour
  sets, with random RAM, a random display offset (half of them wrapping
  past $FFFF) and the page bit at random: the snapshot drawn by the
  renderer, with a palette of its own indices, against XRoar's MC6847
  fed by its MC6883 wired as XRoar's `dragon.c` wires them. 160 fields,
  each of 49,152 pixels against both of XRoar's half-pixels, and none
  differed. Then 20 more fields with artefacts in both phases, against
  XRoar's simple renderer's rule applied to XRoar's VDG output: none
  differed (`test_vdg_oracle`, 0.3 s).
- **The oracle bites.** Planted one at a time, each failed it: V=1's X
  divider as 2; V=4's Y divider as 3; the clear of B1–B3 without B3's
  fall; the clear of B1–B4 without B4's fall; no fetches past the
  picture's 32 or 16; INV ignored; SG6's colour from bits 6–5; SG4's
  halves split at line 5; KRBW drawn as KBRW; the two-colour
  background black with CSS low; the page bit in the VDG's address
  (which passed until the test set P at random, and then failed); the
  external case drawn from the font; RG3 fetched as a 32-byte mode. A
  no-op planted the same way passed. Apple's make compares times to
  the second, so a plant written and undone within one second left a
  stale object and a false failure once; the script now waits.
- **The ROMs settle the VDG's wiring** (§18): Extended Color BASIC 1.1,
  64 KB, PMODE 0 to 4 under SCREEN 1,0 and 1,1 from a program, each
  giving the datasheet's matched pair (RG2/3, CG3/4, RG3/5, CG6/6,
  RG6/6), CSS as SCREEN's colour set, and page 1 at $0600. The boot
  screen's snapshot is alphanumeric, SAM mode 0, at $0400, and each of its
  16 rows reads as the text in RAM (`test_screen`).
- **The field's shape** (EL §5.6): a guest loop waiting on FS escapes
  once in each of 119 fields, and its 58-line redraw is complete in all
  120 snapshots; snapshots taken where FS rises, the control, catch it
  half done in 120 of 120. Planted: ending the field at FS's rise tore
  snapshots (`test_video`).
- **The counter's addresses**, read back through two snapshots, in the
  nine matched modes and in semigraphics 8, 12 and 24 (a new row every
  3, 2 and 1 lines), and RG6 from $FE00 reaching $0000 at line 16
  (`test_video`). Planted: V=2's Y divider as 2 failed CG2 and SG8.
- **§9.4's count**: CSS toggled throughout marks 10 of 10 fields; the
  same bits rewritten, the control, none. Planted: not marking failed it.
- **The presenter's plan**: a simulated panel updated from dirty bands
  alone equals a full render after each of 1,000 random changes (bytes;
  a third the mode or colour set; some a change of artefacts reported by
  `present_invalidate`). The control, blind to the mode, left stale
  pixels after 995. Planted: dropping the mode test, and dropping the
  invalidation, each failed (`test_present`). The pool's transitions
  and 100,000 random steps of both cores, as pico-oric's.
- **Golden images looked at**: the 25 scenes, by Claude and then by the
  owner on 2026-11-15, on a contact sheet; the owner found them right. Every glyph plain and inverse, '@' in zeroed
  cells, the semigraphics bytes; the external case's raw bits and SG6
  in blue and red, magenta and orange; in each graphics mode the frame
  on all four edges, the diagonal and the bars in the right colour set;
  semigraphics 8, 12 and 24; artefact bands giving black, blue, red,
  white, swapped in KRBW. A one-pixel change planted in RG6's scene
  failed the test at that pixel. Screens drawn by BASIC were looked at
  too: the boot screen, SET's semigraphics 4 in nine colours, PMODE 3 in
  both colour sets, PMODE 4 with a circle and stripes plain and in both
  artefact phases (`out/screens/`, not committed).
- **The trace diff still agrees**: Extended Color BASIC in 64 KB through
  `PRINT 2+3`, 2,187,479 instructions, and the Dragon 32 through boot,
  2,188,868, with the field ending at the active line.
- All 14 host tests pass; both firmware builds are clean and unchanged
  in size (22,772 and 20,940 bytes of text), since the image does not yet
  run the machine. The test sources were also compiled by the Arm GCC
  15.2 under `-Wall -Wextra -Werror` to catch GCC-only warnings before
  CI: two `%u` given a `uint32_t` were fixed.

**The Dragon is frozen until M14** (the owner, 2026-11-15). M4 added
nothing for it beyond keeping M3's field ending at its active line.

**Not checked:**

- Anything on a board: the snapshot's cost on core 0, the presenter on
  the panel, the band and window costs (M7).
- XRoar's own rendering, colour for colour: the oracle compares colour
  indices, and the palette is a rendering choice (§9.5). Artefacts are
  held to XRoar's simple rule, not its finer renderers, and to no
  photograph of a real set.
- A change of V within a field, and the counter's glitches XRoar models
  for it; mid-line changes of CSS or mode, which XRoar renders and this
  does not (§9.4). The list of changes within a field is not built,
  only the count.
- INT/EXT from GM0 by a ROM; the MC6847T1; the SAM's fast rates' effect
  on video.
- The PAL machines' picture (frozen).

**CI** on GitHub, 2026-11-15, PR #5: green on both builds. The host job
(Ubuntu, GCC) ran all 14 tests: `test_vdg_oracle` and
`test_mc6809_oracle` ran against XRoar 1.13, `test_mc6847_golden`
passed on the committed images, and `test_boot` and `test_screen`
skipped, as they must with no ROMs. So the ROMs' screens and the trace
diff are checked on the workstation only. The firmware job built both
images, with and without the UART.

## M3: the machine on the host

On branch `m3`, 2026-11-14 (`design.md` §8, §13, §15.2, §17). Host
only, besides the bench re-measured on the board.

**Built.** `src/core/coco.c`, the machine: the page table built from the
SAM's map, with RAM reached through the SAM's row and column and the
chips' organisation, a page taking the fast path only where its 256
bytes lie in order; the I/O page's decode; the PIAs' wiring; the
keyboard matrix; and the field loop in master-oscillator ticks, split
where FS falls. `mc6821.c`, the generic PIA, with tRS3 on its IRQ
outputs. `sam6883.h`, the SAM's register. `sha1` and `romset` from
pico-oric, with the owner's five ROMs. The Dragon 32 as the second
wiring: its 16 KB ROM, its PAL field, PIA1 port B and the PIA decode. In the CPU: `io_at`, the cycle
of an instruction a slow-path access falls on, and
`mc6809_lines_late`, for a change made in an instruction's last cycle.
On the host: `test/host/guest.c`, the harness, from pico-oric's;
`tools/trace/coco-trace.c`, `trace-diff.py` and `trace-coco.sh`, the
trace diff against XRoar. The bench now uses the machine's RAM.

**Checked on the workstation** (macOS, Apple clang 21.0.0; XRoar 1.13
headless, `af501b71`; the owner's `bas13.rom`, `extbas11.rom`,
`disk11.rom`, `bas11.rom` and `d32.rom`, whose CRC-32s are in XRoar's
list):

- **The CoCo boots its real ROMs**: Color BASIC 1.3 alone and with
  Extended Color BASIC 1.1, in 16, 32 and 64 KB, each to its banner and
  `OK` in 0.63–1.28 guest seconds, read from video RAM. Each answers
  `PRINT 2+3` with 5, typed through the matrix. Each takes every letter,
  digit and shifted symbol through the matrix and prints it back. Each
  gives `PRINT MEM`: 14631, 31015 and 31015 alone; 8487, 24871 and 24871
  with Extended (`test_boot`).
- **A 4 KB CoCo boots Color BASIC 1.1**, and BASIC 1.1 boots in 16 KB,
  each answering the same typed lines, with `PRINT MEM` 2343 and 14631
  (`test_boot`).
- **4 KB with BASIC 1.3 does not boot, and should not.** The ROM drives
  PIA0 PB6 low and reads the strap on PIA1 PB2, which a 4K machine ties
  low, and takes 64K mode, which 4K chips cannot serve. It hangs sizing
  memory. XRoar hangs the same way, and the trace diff holds the two
  together for ten seconds. 4K machines shipped with BASIC 1.0 and 1.1.
- **The Dragon 32 boots on the host**, the second wiring: Dragon BASIC
  to its banner and `OK` in 1.29 guest seconds in 32 KB, and expanded to
  64 KB. It answers `PRINT 2+3`, takes every letter, digit and shifted
  symbol through its own matrix and prints them back, and gives
  `PRINT MEM` 24871 (`test_boot`). Its field is XRoar's PAL one, 312
  lines with the first 287 (`design.md` §13.1).
- **The trace diff against XRoar runs through boot and typing.** Every
  configuration, 4, 16, 32 and 64 KB, alone and with Extended, agrees
  instruction for instruction, every register, for ten guest seconds:
  1.9–2.2 million instructions each, through `PRINT 2+3` and `PRINT MEM`
  typed. So do BASIC 1.1 in 4, 16, 32 and 64 KB, and the Dragon 32 in
  16, 32 and 64 KB, and all twelve again for 1,500 fields through a typed
  program (5.3–6.4 million instructions each). Fifty guest seconds of a
  program counting to 20,000 also agree on the Dragon 32 in 32 KB (10.7
  million instructions) and on BASIC 1.1 in 4 KB (10.9 million). Fifty guest seconds of a typed program printing `I;I*I;TIMER`
  300 times also agree: 10.9 million instructions on 64 KB with Extended,
  11.0 million on 16 KB. Typing goes in on both sides as XRoar's `-type`
  puts it in: POLCAT returns each character and the 1 ms delay returns at
  once, in no time. Each ROM's addresses are XRoar's for that image:
  POLCAT is `$A1C1` in BASIC 1.1 and `$A1CB` in 1.3, and the Dragon's
  are `$BBE5`, `$BBC5` and its key scan at `$851B`.
- **What the trace diff settled**, each by a divergence and its cure
  (`design.md` §7.1, §8.1, §8.3, §13.1, §18):

  | First divergence | Cause | Now |
  |---|---|---|
  | `LDA 2,X` reading `$8000`, no Extended: `$27` against `$FF` | An empty socket reads the floating bus | The byte at `$FFFF`, as a dead cycle leaves it |
  | Extended reading `$FF22`: PB0 high | Port B has no pull-ups | Undriven port B inputs read low |
  | 4K reading `$FF20`: PA0 high | The cassette input | Low with no tape |
  | Extended reading `$FF22`: PB1 low | The single-bit sound's feedback | High while silent (M8) |
  | Dragon reading `$FF22`, 23 instructions in: PB0 and PB1 high | XRoar's absent printer is never busy; its sound feeds PB1 back only once it has updated | PB0 low; PB1 low until the first FS rise or the sound enabled, then high (M8) |
  | The field interrupt an instruction early, then late | The CPU's latch at its last cycle, and tRS3 | Edges and rises seen a cycle late; tRS3 14 ticks |
  | `TST 2,U` and `ROL 2,U` on `$FF02` as FS falls | A read in the edge's instruction clears its flag | PIA accesses brought up to their cycle (`io_at`) |
  | Long runs, a read in an instruction's last cycle | The CPU has already latched the line | `mc6809_lines_late` |

  Along the way, a one-cycle phase fitted to the field matched the
  ten-second runs. It was tRS3 misread, and is gone. A filter in the
  diff tool skipped XRoar's lines containing `[`, so indirect
  instructions looked like divergences until it was dropped.
- **Bugs planted one at a time**, each against the trace diff (16 KB
  Extended, ten seconds, or the 50-second program) and the host tests:

  | Bug | Trace diff | Host tests |
  |---|---|---|
  | FS a line early | parts at 125,092 | pass |
  | No tRS3 | parts at 175,886 | pass |
  | No last-cycle rule | agrees ten seconds; parts at 1,037,379 in the 50-second run | pass |
  | Port B pulled up | parts at 124,839 | pass |
  | V and W swapped in the harness's matrix | (not its concern) | `test_boot` fails, every size |
  | The Dragon typed through the CoCo's matrix | (not its concern) | `test_boot` fails, the Dragon |
  | The Dragon's first field full length | parts at 258,247 | `test_machine` fails |
  | The Dragon on NTSC's field | parts at 258,173 | `test_machine` fails |
  | PB1 fed back from power-on | parts at 23 on the Dragon; the CoCo agrees | pass |
  | The Dragon's PB0 pulled up | parts at 23 | pass |
  | The expanded Dragon's PIAs repeating | (BASIC does not look) | `test_machine` fails |

  The PB1 plant shows why the Dragon earned its place in M3: no CoCo
  ROM reads the pin before the first field ends.

  Before the every-key line was added, the V and W swap passed
  `test_boot`, since `PRINT 2+3` and `PRINT MEM` type neither.
- **The host tests pass**, eight of eight: `test_machine`, with a
  dozen-instruction test ROM, needing no real ROM, covers the SAM's 16
  bit pairs, RAM through the SAM in 16K and 64K modes with the page bit
  and map type, the slow path where no chip answers, sixty FS interrupts
  in sixty fields with CB1 disabled as the control, 262 HS interrupts a
  field with CA1 disabled as the control, the Dragon's 312-line field and
  287-line first, its 50 FS and 3,120 HS interrupts, its PIA decode with
  and without expansion, the keyboard's rows and columns through PIA0,
  the copy and the run contract. `test_mc6821` covers the
  PIA from its datasheet, each rule beside a control. `test_romset`
  covers SHA-1, the table against `roms/README.md`, and each image found.
  The oracle, the behaviour tests and the bench still pass with the CPU's
  changes, and the bench's counts are unchanged.
- **Power-on**: the warm-start flag is `$71` against `$55`, which zeros
  fail; `RND`'s seed comes from the ROM. No seed is taken from RAM
  (`design.md` §13.3).
- Both firmware builds are clean with the machine in the core library.

**On the board**, 2026-11-14, the owner's Pico Plus 2 W: the bench, with
this milestone's CPU and the machine's RAM, 87.6 host cycles an
instruction on basic and 113.9 on the mix (M2: 88.1 and 113.3), 12.4 %
and 13.3 % of core 0, counts equal to the host's. So `io_at` and the
last-cycle rule cost nothing measurable. Capture in `out/m3/`, not
committed.

**CI** on GitHub, 2026-11-14, PR #4: green on both builds. The host job
(Ubuntu, GCC) ran all eight tests: `test_machine` passed on its test ROM,
`test_romset` passed what it can check without images, the oracle ran
against XRoar 1.13, and `test_boot` skipped, as it must with no ROMs.
So the boot and the trace diff are checked on the workstation only. The
firmware job built both images, with and without the UART. Green again
after the Dragon and 4 KB work (`a9cfc32`), with the Dragon's field and
decode in `test_machine`.

**Review**, 2026-11-15: the owner's review of PR #4, ten findings.

| Finding | Outcome |
|---|---|
| A SAM rate change partway through a slice overshoots it | Fixed: the instruction ends the slice (`mc6809_stop`). `test_machine` runs fast for 150 lines, then slow; unfixed, the first field ends 282,336 ticks in, not 238,944 |
| A PIA control write within a slice does not shorten it | Fixed likewise, as is an edge that schedules a rise. `test_machine` enables CA1 partway through a slice; unfixed, 33 line interrupts in that field, not 260 |
| The IRQ output ignores C2 once C1 is enabled | Taken from the datasheet: each flag gated by its enable. XRoar's `write_cr` behaves as the old code did; no trace tells them apart. `test_mc6821` covers both cases |
| A rise due after its interrupt is disabled still comes | Fixed: it stays down, as the datasheet gates it. XRoar's rise comes regardless; no trace tells them apart. `test_mc6821` |
| P1 applied in map type 1 | Kept as XRoar has it. The CoCo 2 service manual says P1 is unused on the machine and should be kept clear, so no software relies on it; recorded in `design.md` §18 |
| An empty or short trace reports agreement | Fixed: either side empty, or XRoar's shorter than ours, fails |
| The trace driver's breakpoint judged interrupts from the lines now, not the latched ones | Fixed: `mc6809_fetches_next`, the core's own boundary decision |
| Fixed capacities written as literals | Moved to `config.h`: ROM, cartridge, PIA ports, the matrix |
| `map()` translates every byte of every page | Nine translations a page: the translation is a bit map. `test_machine` holds it to the byte by byte check in every size, mode, page bit and map type; seven bits checked instead of eight fails 768 pages |
| `romset_identify` reads as a per-image loop | Rewritten as a size check, one hash, one lookup |

After the fixes, all twelve configurations agree with XRoar for 1,500
fields with typing and a program, and the 50-second programs on 64 KB
Extended (10.9 million instructions), the Dragon 32 (12.9 million) and
4 KB BASIC 1.1 (10.9 million).

The stop costs on the board, measured on the owner's Pico Plus 2 W
against a control in the same sitting: a flag checked each step gave
90.1 and 116.0 host cycles an instruction on basic and the mix, the
control 87.6 and 113.2; the run's limit as a field the machine zeroes
gives 88.1 and 114.8, which is kept. Captures in `out/review/`, not
committed.

**Not checked:**

- What the MC6883 does with P1 set in map type 1 (above): unused on the
  CoCo 2, by its service manual.
- The Dragon's PAL field against its schematic: it is XRoar's
  placement, held by the trace diff (M14). Likewise PIA1 PB0 and the
  start of PB1's feedback, which are XRoar's behaviour.
- The Dragon's arrows, CLEAR and BREAK, as the CoCo's (M5).
- BASIC 1.0, and `dplus49b.rom` (DOSplus 4.9B, in XRoar's list), which
  is in `roms/` but not in the table until DragonDOS (M14).
- The SAM's fast rates (R0's address-dependent one runs at rate 0; M11)
  and its video counter (M4); open bus after the indexed modes whose last
  cycle before the access is not a dead one; PIA C2 pulse modes.
- Keyboard ghosting and the column lines driven back by rows; the
  arrows, CLEAR, BREAK, hold and gap (M5).
- HALT released with a line raised while halted (from M1).

## M2: the gate, the CPU alone on the board

On branch `m2`, 2026-11-14 (`design.md` §7.5, §17).

**Built.** `src/bench/`, adapted from pico-oric's: two 6809 workloads on a
flat bus, run by `test_bench` on the host and by a bench image,
`pico-coco-bench`, on the board. **basic** is Color BASIC's character
fetch in the direct page where the ROM copies it, walking a line of sums,
with a five-byte float add: written to the ROM's shape, not copied from
it. **mix** is 4,000 random documented instructions in a loop (254
distinct opcodes, every addressing mode, indexed postbytes drawn from all
the documented ones; the code ends at $65F0), with its code's pages
sending writes to the slow path so a random store cannot rewrite it. Each
run is ten guest seconds (600 NTSC fields), in slices of one field with
the overshoot carried, through `mc6809_run`. The CPU now counts the
instructions it executes (`mc6809_t.instructions`). A build option,
`PICO_COCO_IDX_OUTLINE`, calls the indexed decoder instead of inlining
it, for the measurement M1 carried.

**Checked on the workstation** (macOS, Apple clang 21.0.0; Arm GNU
15.2.Rel1 and Pico SDK 2.3.1 for the firmware):

- `test_bench` passes: basic stores 45, 45 and 65 as packed floats and
  makes 820 passes of its line in ten guest seconds; the mix runs no
  undocumented opcode and two runs from a fresh load end identical,
  registers and memory; each run ends within one instruction of its
  length; and the counts equal `bench.h`'s, which the firmware checks the
  board's against. With the decoder inlined and out of line, all four
  host tests pass, the oracle included.
- **Bugs planted one at a time** in a scratch copy: the digit 9 in the
  float table made 9.5 fails the sums (45.5 for statements 1 and 2); the
  mix's seed changed by one fails the counts (1,759,768 instructions for
  1,760,687). So equal counts on the board are evidence that the same
  code ran.
- Every firmware build is clean, with and without the UART and with
  UART0 for the owner's board. `pico-coco.elf` does not link the CPU yet,
  so its size is M0's.

**On the board**, 2026-11-14: the owner's Pimoroni Pico Plus 2 W
(RP2350B, chip revision 2, `7458DC82A89AAC12`) at 150 MHz, core rail
~1100 mV, die 18–20 °C, one core and the XIP cache to itself; images
built with `-DPICO_COCO_UART_PORT=0`, flashed over SWD, read over UART0.
Each image ran at least two passes of both workloads, and **every pass
of every image counted the host's cycles and instructions** (8,960,403
cycles; 2,118,076 instructions for basic at 4.230 cycles each, 1,760,687
for the mix at 5.089). Host cycles per guest instruction, and the share
of core 0 a guest at 0.895 MHz would take:

| Image | text | basic | | mix | |
|---|---:|---:|---:|---:|---:|
| tier 0, decoder inlined (the control) | 115,108 | 99.5 | 14.0 % | 863.7 | 101.3 % |
| tier 1, decoder inlined | 114,956 | 99.2 | 14.0 % | 866.0 | 101.5 % |
| tier 2, decoder inlined | 114,964 | 83.3 | 11.7 % | 104.9 | 12.3 % |
| tier 0, decoder out of line | 62,956 | 88.5 | 12.5 % | 537.9 | 63.1 % |
| tier 2, decoder out of line | 62,796 | 88.1 | 12.4 % | 113.3 | 13.3 % |

Pass to pass, each figure held to 0.02 %. `arm-none-eabi-nm` showed each
tier's functions where they belong: tier 1 moves `attention` (1.9 KB);
tier 2 also moves `mc6809_run` (71.0 KB inlined, 26.7 KB out of line),
`page2`, `page3` and, out of line, `ea_indexed`. The run loop's
disassembly at the default: the step inlined, one load and test of
`attn`, the fetch, the cycle table, a `tbh` dispatch. Captures in
`out/m2/`, not committed.

**The gate passes with the first lever applied** (`design.md` §7.5).
Against the estimate of 200–350 host cycles an instruction and 27–47 %
of core 0, the BASIC-shaped loop took 83–100 cycles. The mix, from flash,
took 864 and failed at 101 %: a 71 KB interpreter thrashes a 16 KB cache
when the program reaches every opcode. From SRAM both pass at 12–13 %.
So **the firmware's default tier is now 2**, and **the decoder is out of
line by default**: 34 KiB in SRAM, within `design.md` §16's 30–45 KB,
against 88 KiB for 6–8 % fewer cycles; and 63 % on the mix at tier 0
against 101 % should SRAM ever be short. A fresh build directory with no
options gave tier 2 and the decoder out of line, and on the board
repeated that row: 88.1 and 113.3. Neither 300 MHz nor the loop's shape
was needed. The finding is in `hardware-notes.md` §9.8 and
`emulator-lessons.md` §3.4.

**CI** on GitHub, 2026-11-14, PR #3: green on both builds. The host job
(Ubuntu, GCC) ran all four tests, `test_bench` among them, so the counts
in `bench.h` hold under GCC as under Apple clang, and the oracle ran
against XRoar 1.13, not skipped. The firmware job built the bench image
beside the emulator's, with and without the UART.

**Not checked:**

- A second board: the Pico 2 W, which the release must also run on
  (`design.md` D3), and the UART1 build on a board without a clock.
- The shared cache: core 1 presenting, the audio IRQ and the card all
  fetch through it. M11 measures the tiers again with the whole emulator,
  as the Z80's did (`hardware-notes.md` §9.8).
- The real ROM's interpreter, whose opcode spread decides where between
  the two workloads a CoCo falls: M3 on the host, M7 on the device.
- The loop's bounds check on the opcode (`cmp #255` before the `tbh`),
  left because the opcode is held in 16 bits for the trap's record: two
  instructions per instruction, for M11.
- From M1, still: HALT released with a line raised while halted; the
  cycle within an instruction of a slow-path access (M3).

## M1: the 6809 on the host, the XRoar oracle

On branch `m1`, 2026-11-14. Host only: no board step belongs to M1
(`design.md` §17).

**Built.** `src/core/mc6809.c` and `.h`, a new MC6809E core in the
family's style (`design.md` §7.2): one switch per opcode page, the cycle
table from the datasheet, the indexed postbyte decoded by one inlined
function, flags in small helpers; IRQ and FIRQ as source masks, NMI as a
latched edge armed by any load of S; SYNC and CWAI polled through a
one-cycle latch, and skipped in one go when no poll could change
anything; HALT; undocumented opcodes trapped and counted, consumed as a
NOP (D12); `mc6809_run` as the seam's contract (§6). `src/core/coco.h`
and `bus.h` hold the page table and its fast path; the slow path is the
caller's until M3. `tools/trace/build-xroar.sh` clones XRoar at the 1.13
tag (`af501b71`) into `reference/` and builds it headless in `out/xroar`.
`test_mc6809_oracle` holds the core to XRoar's `mc6809.c` through
`test/host/xroar_cpu.c`; `test_mc6809_behaviour` covers what the oracle
cannot see. CI fetches the checkout and fails if the oracle skips.

**Checked on the workstation** (macOS, Apple clang 21.0.0, CMake 4.4.5;
Arm GNU 15.2.Rel1 and Pico SDK 2.3.1 for the firmware):

- **The oracle passes**, 3,424,027 comparisons: every one of the 266
  documented opcodes, 2,048 trials each over random registers, with every
  indexed postbyte and every `TFR`/`EXG` register pair eight times; 8,512
  more on the page table's fast path over a real 64 KB, memory compared
  whole; 39,680 interrupt trials (20,059 taken) against masks and NMI's
  arming; 27,007 SYNC and 26,958 CWAI trials, more than half with the
  lines changed at a chosen cycle of the wait, every instruction boundary
  compared to a horizon of 160 cycles; 3,999 resets. Compared: every
  register, NMI's arming, the cycle count, every write in order, and our
  reads as a subsequence of XRoar's. About 0.6 s.
- **No datasheet cycle count or flag rule was changed to pass.** The first
  run agreed on every instruction trial. What did not agree at first was
  the waits: a line raised during an interrupt entry, or as SYNC ended,
  was taken one instruction early. XRoar decides the next boundary on the
  lines latched before the entry; the core now does too (`design.md`
  §7.1). The rest of the early differences were the harness's own (code
  past the planted NOPs, a NOP run wrapping over the vectors).
- **The behaviour tests pass**: the run contract (never less than asked,
  never more than one instruction over, the returns summing to the CPU's
  count, `run(1)` over a 4-cycle instruction returning 4); reset; NMI
  held until S is loaded, not retaken while the level stays high, retaken
  on a second edge; FIRQ over IRQ, 3 bytes and E clear against 12 and E
  set, RTI by the stacked E, with E cleared by hand as the control; SYNC
  with IRQ masked and not, with a line already asserted (4 cycles), and
  not ended by an unarmed NMI; CWAI kept waiting by a masked FIRQ, ended
  by IRQ without stacking again, and by NMI through `CWAI #$FF`; HALT;
  the trap on each page, an undocumented postbyte and a mixed `TFR`, with
  a documented control beside each; `CLR` reading before it writes, with
  `STA` writing only as the control.
- **The skip is held to a stepping machine.** A program idling in SYNC
  with IRQ masked and in CWAI for FIRQ, over 400 line changes at random
  cycles, run once in slices with the skip and once one step or one poll
  at a time: registers, latch, cycle count and its counters equal at
  every change, after 100 or more wake-ups. The control, the stepping
  machine one cycle late, parts from it.
- **Bugs planted one at a time** in a scratch copy, each run against both
  tests:

  | Bug | Oracle | Behaviour |
  |---|---|---|
  | Half-carry from bit 3 instead of bit 4 | fails: 16 opcodes, 7,175 trials | passes |
  | A taken long branch a cycle short | fails: 14 opcodes, 14,647 | passes |
  | `n16,R` indexed a cycle short | fails: 56 opcodes, 3,641 | passes |
  | `MUL`'s C from bit 15 instead of bit 7 | fails: 1 opcode, 1,079 | passes |
  | NMI taken before S is loaded | fails: 12,026 | fails |
  | No post-entry latch (lines now, not latched) | fails: 89 | passes |
  | `CLR` writes without reading | **passes** | fails |
  | SYNC's skip ignoring the lines | **passes** | fails: the skip parts |
  | CWAI's skip ignoring the lines | **passes** | fails: the skip parts |
  | `mc6809_run` stopping 4 cycles short | passes | fails |

  The oracle steps one instruction at a time, so it never reaches the
  skip; and its read check is a subsequence, so a missing read passes it.
  Those are the behaviour tests' to catch, and they do.
- **The skip, without XRoar**: configured with no checkout, the oracle
  builds as a stand-in that CTest reports **skipped**, with the script to
  run in its output. Fetched fresh with `--checkout-only` into a scratch
  directory, the oracle built and passed.
- **The headless XRoar builds**: `tools/trace/build-xroar.sh` configured
  1.13 with no GUI, audio or OpenGL, built it, and ran `xroar -help`.
- **Both firmware builds are clean** with the core library compiled for
  the RP2350 under `-Werror`. The firmware does not link the CPU yet
  (M2), so its sizes are M0's: 22,772 text (UART on) and 20,940 (off).
- **The interpreter's size on the RP2350** (`-O3`, `arm-none-eabi-size`
  of the core library): 151,072 bytes at first, because `mc6809_step` and
  `mc6809_run` each inlined their own copy of the step. `mc6809_step` is
  now `mc6809_run(m, 1)`, which is the same thing, and the size is
  88,208, `mc6809_run` 71,000 of it. With the indexed decoder out of line,
  measured in a scratch copy, 36,160. Carried to M2 (`design.md` §7.5).
- **A published 6809 test of standing**: none found (`design.md` §18).

**CI** on GitHub, 2026-11-14, PR #2: green on both builds once the host
build's one GCC-only error was fixed (`test_util.h`'s counter unused in
the oracle; Apple clang does not warn). The host job fetched XRoar 1.13
(`af501b71`), and `test_mc6809_oracle` ran and passed in 0.74 s on
Ubuntu's GCC, not skipped; `test_mc6809_behaviour` passed beside it.

**Not checked:**

- Anything on a board: the CPU's speed and its counts against the host's
  are M2's gate.
- The HD6309: M15.
- What the CPU does after HALT is released with a line raised while
  halted: by a reading of its source, XRoar decides on the lines latched
  before the HALT, and the core decides on the lines then. Not run, since
  the oracle does not drive HALT;
  RS-DOS's HALT pacing in M13 is where it would show.
- The cycle within an instruction on which a slow-path access falls, for
  the PIAs (`design.md` §7.2): M3.
- The indexed decoder inlined against out of line, for speed: M2.

## M0: skeleton, both builds, CI

On branch `m0`, 2026-11-14. The layout of `design.md` §6 with what M0
needs and no emulation: CMake with a host build (`-DPICO_COCO_HOST=ON`,
CTest) and a `pico2` firmware build, both under `-Wall -Wextra -Werror`;
`src/core/config.h` and `hot.h`; `test/host/test_util.h` and
`test_skeleton`; the version header from `git describe` at build time;
`arm-none-eabi-size` printed on every build; CI building the host core
and its tests, the firmware, and the firmware without the UART;
`CLAUDE.md`, `THIRD-PARTY.md`, `roms/README.md`, `README.md`.

**Taken from pico-oric**, at its head of 2026-11-14 (`92fe8aa`) and
renamed `ORIC` → `COCO`: `cmake/`, `board.*`, `hot.h`, `test_util.h`,
`tools/build.sh`, `flash.sh`, `uart-log.sh`, `ci.yml`, `LICENSE`. `main.c`
is the Oric's M0 banner and heartbeat. Document references in their
comments changed to this project's sections.

**The siblings' files sorted.** Every tracked file in pico-atom and
pico-oric checked against `design.md` §5's lists; the ones the lists did
not name are sorted in a new table at the end of §5.

**Checked on the workstation** (macOS, Apple clang for the host; Arm GNU
toolchain 15.2.Rel1 and Pico SDK 2.3.1 from `~/.pico-sdk` for the
firmware):

- the host build is clean and `test_skeleton` passes, 1 of 1;
- **an SDK include in a core header fails the host build**:
  `#include "pico/stdlib.h"` planted in `src/core/config.h` stopped
  `test_skeleton.c` with `'pico/stdlib.h' file not found`, and the build
  was green again with it removed (EL §2.1);
- both firmware builds are clean. Sizes, `arm-none-eabi-size`:

  | Build | text | data | bss |
  |---|---:|---:|---:|
  | `build/pico`, UART on | 22,764 | 0 | 860 |
  | `build/pico-release`, UART off | 20,932 | 0 | 844 |

**On the board**, 2026-11-14: a Pimoroni Pico Plus 2 W, as the owner
identified it (RP2350B, QFN-80, chip revision 2, module id
`7458DC82A89AAC12`), in the owner's PicoCalc, with a DS3231 on
`i2c0` at GP4/GP5. That clock takes UART1's pins, so a build option was
added, `PICO_COCO_UART_PORT`: 1, the default (D7), is UART1 on GP4/GP5;
0 is UART0 on GP2/GP3 through `UART_AUX` (hardware-notes.md §1.1). The
`-DPICO_COCO_UART_PORT=0` image (22,772 text, 860 bss), flashed over SWD
with `tools/flash.sh`, printed its banner and a heartbeat a second through
the Debug Probe: `build target : board=pico2 platform=rp2350`, `package :
QFN-80 (RP2350B), temperature on ADC input 8`, `clk_sys=150000000 Hz
clk_peri=150000000 Hz`, core rail ~1100 mV, die 18 °C, firmware
`ed8a9fa-dirty` (the uncommitted M0 tree). Capture in `out/m0/banner.log`,
not committed.

**CI** on GitHub, 2026-11-14, PR #1: green on both builds, the host
core and its tests (Ubuntu, GCC) and the `pico2` firmware with and without
the UART (Arm GNU 13.2.Rel1, Pico SDK 2.3.1).

**Not checked:**

- The default UART1 build's banner on a board: this board's GP4/GP5 carry
  the clock. Over SWD, that image's UART1 was enabled at 115,200 baud on
  GP4/GP5 with its FIFO draining, but no capture was made.
