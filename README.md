# kernel-mini

A small 32-bit x86 kernel, written in C with a bit of assembly. It boots through
Multiboot, manages its own memory, and runs several programs from a disk at once.
They run in user mode, so one that crashes doesn't take the kernel with it. There
is a small shell to control it all, a text editor, a file browser, and a game of
Snake, and what you save is still there next time.

I'm building it to learn how an operating system works from the very first
instruction. It's still small enough to read in an afternoon.

## Running it

You need QEMU to run the kernel and a cross-compiler to build it. On macOS, get
both from [Homebrew](https://brew.sh):

```bash
brew install qemu i686-elf-gcc
```

Then:

```bash
make run
```

This opens a QEMU window. Click it and type a command:

| Command | What it does |
|---|---|
| `help` | Lists the commands |
| `clear` | Clears the screen |
| `echo` | Prints the text you put after it |
| `mem` | Shows how much RAM is in use |
| `uptime` | Shows how long the kernel has been running |
| `tasks` | Lists what is running, and how much CPU time it used |
| `run` | Runs a program and waits for it |
| `start` | Starts a program in the background |
| `stop` | Stops a program in the background |
| `ls` | Lists the files in a folder |
| `cat` | Shows a text file |
| `write` | Saves a line of text to a file |
| `cp` | Copies a file |
| `rm` | Removes a file or an empty folder |
| `mkdir` | Makes a folder |
| `reboot` | Restarts the computer |
| `shutdown` | Turns the computer off |

The rest are programs on the disk. Type the name of one to run it:

- `files` lets you browse the disk with the arrow keys. Enter opens a folder, runs
  a program, or edits a file.
- `edit todo.txt` opens a file in the text editor, or starts a new one.
- `note todo.txt` adds a few lines to a file, without a whole editor.
- `snake` is the game. Steer with the arrow keys, and don't hit the walls or
  yourself. Your best score is saved in `snake.best`, so remove that file to start
  over.
- `hello Ada` says hello to Ada.
- `guess` is a guessing game.
- `crash` breaks the rules in a few different ways. The kernel stops it each time,
  tells you what it tried to do, and carries on.

`run` does the same as typing the name, but also works for a program that is
called the same as a command.

Ctrl+C ends the program you're running. The editor and the file browser use that
key themselves, so there it takes three times in a row. That always gets you back
to the shell, and drops what you didn't save.

With `start` in front of the name, you get the prompt back right away. Up to four
programs fit in the background, and the bottom line of the screen shows the last
thing each of them said. `start clock` and `start primes` are good ones for that.
`primes` never takes a break, and you can still type while it's busy. To end it,
type `stop primes`. If a program ends or crashes by itself, you'll hear about it
before the next prompt.

Names with spaces need quotes when something else follows, as in
`write "shopping list.txt" milk and eggs`.

If QEMU captures your mouse, Ctrl+Option+G gives it back. `shutdown` also closes
the window. It only works in QEMU for now, so on a real PC the kernel stops and
tells you it's safe to turn the power off.

Use `make` to build without running, and `make clean` to delete the build files.

Why the cross-compiler? The kernel is an ELF binary for 32-bit x86, and the
tools that ship with macOS can't link one. `i686-elf-gcc` can, and its assembler
and linker are installed along with it.

## The editor

| Key | What it does |
|---|---|
| Arrows, Home, End, Page Up, Page Down | Move around |
| Ctrl+S | Saves the file |
| Ctrl+Q | Leaves, and asks first if you have changes |
| Ctrl+F | Finds text below the cursor, and then goes on from the top |
| Ctrl+K | Cuts a line. Press it again to add the next one |
| Ctrl+U | Pastes the lines you cut, above the line you're on |

It can handle files of up to 256 KB, and there is no undo. On a Mac keyboard,
Home, End, Page Up, and Page Down are Fn with an arrow key, and Del is Fn with
Delete.

`files` and `edit` are ordinary programs, just like the ones you can write
yourself. `files` doesn't know how to edit anything. It asks the kernel to run
`edit`, and waits until that's done.

## The disk

The kernel's hard disk is the file `disk.img`. `make run` creates it the first
time, and puts everything from `disk/` and all the programs on it. What you save
in the kernel stays there, even if you run `make clean`.

If you change something in `disk/` or in a program, the next `make run` updates it
on the disk. Files that you changed from inside the kernel are left alone, but a
file from `disk/` that you removed there comes back. To start over, delete
`disk.img`.

It's an ordinary FAT16 disk with long file names and folders, so other systems can
read it too. On macOS, this opens it in Finder. Shut the kernel down first:

```bash
open -a DiskImageMounter disk.img
```

The kernel writes a file's new contents to a free part of the disk before it lets
go of the old ones. If the power goes out halfway, you still have the old file.

Two things to know: the kernel has no idea what day it is, so everything it saves
is dated January 1, 1980. And the main folder has room for 512 entries, where a
long name takes up a few, so use folders if you have a lot of files.

## Writing a program

Every C file in `user/` becomes a program on the disk with the same name. This is
a complete one:

```c
#include "lib.h"

int main(const char *arguments)
{
    print("You typed: ");
    print(arguments);
    print("\n");
    return 0;
}
```

Save it as `user/repeat.c`, start the kernel again, and try `repeat after me`.
Everything a program can use is in `user/lib/lib.h`: printing, reading lines and
single keys, sleeping, checking the time, working with files and folders, and
running other programs. `user/note.c` is a short example.

A game can't stop and wait until you press something. That's what `wait_key` is
for: it waits for a key, but only for as long as you tell it to. `user/snake.c`
uses it to move the snake along while you think.

To use the whole screen, include `screen.h` too. You draw into a copy of the
screen and then show it all at once. When the program ends, the kernel puts back
what was there before.

A program runs in ring 3, the CPU's least trusted mode. It sees its own 4 MB of
memory and nothing else. It can't use I/O ports or switch off interrupts, so for
anything outside its own memory it has to ask the kernel with a system call,
which is interrupt `0x80`. The kernel checks every address it gets that way.

All programs use the same addresses, but each has its own memory behind them. The
kernel switches that along with the task, so they can't see each other. Only the
program in front has the screen and the keyboard. If it runs another program,
that one is in front until it ends. Floating-point numbers don't work yet.

## How it boots

1. QEMU finds the Multiboot header near the start of `kernel.elf` and loads the
   kernel at the 1 MB mark.
2. The CPU jumps to `_start` in `boot.S`. There is no stack at this point, so
   that gets set up first.
3. `_start` calls `kernel_main`, which clears the screen and writes characters
   straight into VGA text memory at `0xB8000`.
4. `kernel_main` loads the GDT, which describes memory segments, and the IDT,
   which tells the CPU what to run when something needs its attention.
5. It triggers a breakpoint on purpose. If the IDT works, the handler prints a
   message and the kernel carries on.
6. The bootloader left a map of the machine's memory. The kernel reads it, works
   out which 4 KB pages are free, and tries one out. It ignores RAM above 3 GB,
   because it uses those addresses for stacks and the heap.
7. It turns on paging. Only the screen, the kernel, and free RAM stay reachable,
   and the kernel's code becomes read-only.
8. It tries out the heap, which hands out memory in any size. The heap asks for
   more pages when it runs out and gives them back when it can.
9. It looks for a disk with files it can read. Without one, everything else
   still works.
10. It sets up the PIC, the chip that passes hardware interrupts to the CPU, and
    switches on the timer and the keyboard.
11. It starts the shell as a task of its own. What's left of `kernel_main`
    becomes the idle task, which puts the CPU to sleep when nobody else needs it.

From then on the timer interrupts whatever is running 100 times per second, and
the next task that has something to do gets its turn. A task that waits for a key
or sleeps is skipped until it's ready again.

## When something goes wrong

An exception in a program ends that program, and everything else keeps going.
`crash null` shows what that looks like:

```text
CPU exception 14: Page fault in task crash
EIP 0xE0000086, error code 0x00000006
Tried to write to 0x00000000, which isn't mapped. Probably a null pointer.
Stopped crash. Everything else keeps running.
```

An exception in the kernel itself is a bug, and there's no safe way to go on. The
kernel prints the same report and halts. To see that, put
`*(volatile int *)NULL = 1;` somewhere after `paging_init()` in `kernel_main`:

```text
CPU exception 14: Page fault
EIP 0x00103D81, error code 0x00000002
Tried to write to 0x00000000, which isn't mapped. Probably a null pointer.
The kernel can't continue. Halting the CPU.
```

Every stack has unmapped memory below it, so a function that calls itself forever
gets caught too, instead of quietly overwriting something else.

## Files

| File | What it does |
|---|---|
| `src/boot.S` | Multiboot header, stack setup, and the jump into C |
| `src/kernel.c` | `kernel_main`, where the C code starts |
| `src/shell.c` | The prompt and its commands |
| `src/input.c` | Lets you type and edit a line |
| `src/files.c` | The commands that work with files |
| `src/programs.c` | The commands that run, start, and stop programs |
| `src/process.c` | Runs the programs and cleans up after them |
| `src/elf.c` | Loads a program from its file into memory |
| `src/window.c` | The 4 MB of memory that a program gets |
| `src/user_mode.S` | The jump from the kernel into a program |
| `src/syscalls.c` | Does what programs ask the kernel for |
| `src/fat.c` | Finds, reads, and writes files on a FAT16 disk |
| `src/folder.c` | What is in a folder on that disk, with long and short names |
| `src/volume.c` | Which parts of the disk belong to which file |
| `src/disk.c` | Reads and writes sectors on an IDE disk |
| `src/lock.c` | Makes tasks take turns with something, like the disk |
| `src/tasks.c` | Creates tasks and decides whose turn it is |
| `src/switch.S` | Switches from one task's stack to another's |
| `src/vga.c` | Printing to the screen, and showing what programs draw |
| `src/gdt.c` | The memory segments, and switching over to them |
| `src/idt.c` | The table that maps each interrupt to its handler |
| `src/interrupt_entry.S` | Saves the registers, calls the C handler, restores them |
| `src/interrupts.c` | Sends each interrupt to the code that deals with it |
| `src/exceptions.c` | Reports CPU exceptions |
| `src/tss.c` | Tells the CPU which stack to use, with a spare for emergencies |
| `src/pages.c` | Hands out RAM in 4 KB pages and takes it back |
| `src/paging.c` | Decides which memory can be reached, and how |
| `src/heap.c` | `kmalloc` and `kfree`, for memory in any size |
| `src/multiboot.h` | The data a Multiboot bootloader passes to the kernel |
| `src/panic.c` | Stops the kernel with a message when it can't go on |
| `src/pic.c` | Sets up hardware interrupts |
| `src/timer.c` | Counts time, 100 ticks per second |
| `src/keyboard.c` | PS/2 keyboard driver, US layout |
| `src/keys.h` | The numbers for keys like the arrows |
| `src/power.c` | Restarts the computer or turns it off |
| `src/io.h` | Reading and writing I/O ports |
| `src/string.c` | The few standard C functions the kernel needs |
| `user/` | The programs that end up on the disk |
| `user/edit.c` | The text editor |
| `user/files.c` | The file browser |
| `user/snake.c` | Snake |
| `user/lib/` | What the programs share, like printing and drawing |
| `disk/` | Everything else that goes on the disk |
| `tools/mkdisk.c` | Makes `disk.img` and keeps it up to date |
| `linker.ld` | Where each part of the kernel goes in memory |
| `Makefile` | Build and run commands |

## What's next

- Programs that talk to each other
- Finding out what hardware there is, so that it can run on a real PC
