# kernel-mini

A small 32-bit x86 kernel, written in C with a bit of assembly. It boots through
Multiboot, catches CPU exceptions such as a divide by zero, keeps track of free
RAM, and shows what you type on the keyboard.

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

This opens a QEMU window. Click it and start typing. If QEMU captures your mouse,
Ctrl+Option+G gives it back. Close the window to stop.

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
7. It sets up the PIC, the chip that passes hardware interrupts to the CPU, and
   switches on the keyboard line.
8. From then on the CPU sleeps until a key is pressed. The keyboard driver turns
   the key into a character, and `kernel_main` prints it.

Any other exception prints its name, where it happened, and the error code, then
halts. To see one, add `__asm__ volatile("ud2");` to `kernel_main`.

## Files

| File | What it does |
|---|---|
| `src/boot.S` | Multiboot header, stack setup, and the jump into C |
| `src/kernel.c` | `kernel_main`, where the C code starts, and the typing prompt |
| `src/vga.c` | Printing to the screen and moving the cursor |
| `src/gdt.c` | The memory segments, and switching over to them |
| `src/idt.c` | The table that maps each interrupt to its handler |
| `src/interrupt_entry.S` | Saves the registers, calls the C handler, restores them |
| `src/interrupts.c` | Sends each interrupt to the code that deals with it |
| `src/exceptions.c` | Reports CPU exceptions |
| `src/pages.c` | Hands out RAM in 4 KB pages and takes it back |
| `src/multiboot.h` | The data a Multiboot bootloader passes to the kernel |
| `src/panic.c` | Stops the kernel with a message when it can't go on |
| `src/pic.c` | Sets up hardware interrupts |
| `src/keyboard.c` | PS/2 keyboard driver, US layout |
| `src/io.h` | Reading and writing I/O ports |
| `linker.ld` | Where each part of the kernel goes in memory |
| `Makefile` | Build and run commands |

## What's next

- Paging, so the kernel can decide what each address points to
- A simple task scheduler
