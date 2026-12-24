# kernel-mini

A small 32-bit x86 kernel, written in C with a bit of assembly. It boots through
Multiboot, manages its own memory, and runs several tasks at once. It also reads
programs from a disk and runs them in user mode, so a program that crashes
doesn't take the kernel with it. You control it all from a small shell.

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
| `start` | Starts a program in the background |
| `stop` | Stops a program |
| `ls` | Lists the files in a folder |
| `cat` | Shows a text file |
| `run` | Runs a program from the disk |
| `reboot` | Restarts the computer |
| `shutdown` | Turns the computer off |

The programs on the disk are the ones to try first:

- `run hello Ada` says hello to Ada.
- `run guess` is a guessing game.
- `run count` counts until you press Ctrl+C, which works for every program.
- `run crash` breaks the rules in a few different ways. The kernel stops it each
  time, tells you what it tried to do, and carries on.

Two more are built into the kernel, and `start` runs those in the background.
`clock` shows the uptime on the bottom line of the screen. `primes` looks for
prime numbers and never takes a break, which is a good way to see that the shell
still gets its turn. `stop primes` ends it.

If QEMU captures your mouse, Ctrl+Option+G gives it back. `shutdown` also closes
the window. It only works in QEMU for now, so on a real PC the kernel stops and
tells you it's safe to turn the power off.

Use `make` to build without running, and `make clean` to delete the build files.

Why the cross-compiler? The kernel is an ELF binary for 32-bit x86, and the
tools that ship with macOS can't link one. `i686-elf-gcc` can, and its assembler
and linker are installed along with it.

## The disk

QEMU presents a folder on your computer as a hard disk. Put a file in `disk/`,
run `make run` again, and `ls` will show it. The kernel can read files but not
write them, and it can't damage the ones in the folder.

It understands FAT16, with long file names and folders. If you attach a disk
image of your own, it has to be the first IDE drive.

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

Save it as `user/repeat.c`, start the kernel again, and try `run repeat after me`.
Everything a program can use is in `user/lib/lib.h`. There isn't much of it yet:
printing, reading a line, sleeping, and checking the time.

A program runs in ring 3, the CPU's least trusted mode. It sees its own 4 MB of
memory and nothing else. It can't use I/O ports or switch off interrupts, so for
anything outside its own memory it has to ask the kernel with a system call,
which is interrupt `0x80`. The kernel checks every address it gets that way.

One program runs at a time, and the shell waits for it. Floating-point numbers
don't work yet.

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

An exception in a program from the disk ends that program, and the shell comes
back. `run crash null` shows what that looks like:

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
EIP 0x00101F31, error code 0x00000002
Tried to write to 0x00000000, which isn't mapped. Probably a null pointer.
The kernel can't continue. Halting the CPU.
```

Every stack has unmapped memory below it, so a function that calls itself forever
gets caught too, instead of quietly overwriting something else.

`clock`, `primes`, and the shell are part of the kernel, so a crash in one of
those still stops everything.

## Files

| File | What it does |
|---|---|
| `src/boot.S` | Multiboot header, stack setup, and the jump into C |
| `src/kernel.c` | `kernel_main`, where the C code starts |
| `src/shell.c` | The prompt and its commands |
| `src/input.c` | Lets you type and edit a line |
| `src/programs.c` | The programs that are built into the kernel |
| `src/process.c` | Runs a program from the disk and cleans up after it |
| `src/elf.c` | Loads a program from its file into memory |
| `src/window.c` | The 4 MB of memory that a program gets |
| `src/user_mode.S` | The jump from the kernel into a program |
| `src/syscalls.c` | Does what programs ask the kernel for |
| `src/fat.c` | Finds and reads files on a FAT16 disk |
| `src/disk.c` | Reads sectors from an IDE disk |
| `src/tasks.c` | Creates tasks and decides whose turn it is |
| `src/switch.S` | Switches from one task's stack to another's |
| `src/vga.c` | Printing to the screen and moving the cursor |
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
| `src/power.c` | Restarts the computer or turns it off |
| `src/io.h` | Reading and writing I/O ports |
| `src/string.c` | The few standard C functions the kernel needs |
| `user/` | The programs that end up on the disk |
| `user/lib/` | What those programs have in common |
| `disk/` | Everything else that goes on the disk |
| `linker.ld` | Where each part of the kernel goes in memory |
| `Makefile` | Build and run commands |

## What's next

- Several programs from the disk at the same time
- Writing files, and letting programs open them
