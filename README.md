# kernel-mini

A small 32-bit x86 kernel, written in C with a bit of assembly. It boots through
Multiboot, catches CPU exceptions such as a divide by zero, keeps track of free
RAM, and gives you a small shell to type commands into.

I'm building it to learn how an operating system works from the very first
instruction. There isn't much here yet, which also makes it easy to read in one
sitting.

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
| `reboot` | Restarts the computer |
| `shutdown` | Turns the computer off |

If QEMU captures your mouse, Ctrl+Option+G gives it back. `shutdown` also closes
the window. It only works in QEMU for now, so on a real PC the kernel stops and
tells you it's safe to turn the power off.

Use `make` to build without running, and `make clean` to delete the build files.

Why the cross-compiler? The kernel is an ELF binary for 32-bit x86, and the
tools that ship with macOS can't link one. `i686-elf-gcc` can, and its assembler
and linker are installed along with it.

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
   out which 4 KB pages are free, and tries one out.
7. It turns on paging. Only the screen, the kernel, and free RAM stay reachable,
   and the kernel's code becomes read-only.
8. It sets up the PIC, the chip that passes hardware interrupts to the CPU, and
   switches on the timer and the keyboard.
9. The shell takes over. The CPU sleeps until there is something to do, the
   keyboard driver turns each key into a character, and Enter runs the command.

Any other exception prints its name, where it happened, and the error code, then
halts. A page fault also says what the kernel was trying to do. To see one, put
`*(volatile int *)NULL = 1;` somewhere after `paging_init()` in `kernel_main`:

```text
CPU exception 14: Page fault
EIP 0x00100582, error code 0x00000002
Tried to write to 0x00000000, which isn't mapped. Probably a null pointer.
The kernel can't continue. Halting the CPU.
```

## Files

| File | What it does |
|---|---|
| `src/boot.S` | Multiboot header, stack setup, and the jump into C |
| `src/kernel.c` | `kernel_main`, where the C code starts |
| `src/shell.c` | The prompt and its commands |
| `src/vga.c` | Printing to the screen and moving the cursor |
| `src/gdt.c` | The memory segments, and switching over to them |
| `src/idt.c` | The table that maps each interrupt to its handler |
| `src/interrupt_entry.S` | Saves the registers, calls the C handler, restores them |
| `src/interrupts.c` | Sends each interrupt to the code that deals with it |
| `src/exceptions.c` | Reports CPU exceptions |
| `src/pages.c` | Hands out RAM in 4 KB pages and takes it back |
| `src/paging.c` | Decides which memory can be reached, and how |
| `src/multiboot.h` | The data a Multiboot bootloader passes to the kernel |
| `src/panic.c` | Stops the kernel with a message when it can't go on |
| `src/pic.c` | Sets up hardware interrupts |
| `src/timer.c` | Counts time, 100 ticks per second |
| `src/keyboard.c` | PS/2 keyboard driver, US layout |
| `src/power.c` | Restarts the computer or turns it off |
| `src/io.h` | Reading and writing I/O ports |
| `src/string.c` | The few standard C functions the kernel needs |
| `linker.ld` | Where each part of the kernel goes in memory |
| `Makefile` | Build and run commands |

## What's next

- A heap, to allocate memory in any size instead of whole pages
- A simple task scheduler
