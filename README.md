# kernel-mini

A small 32-bit x86 kernel, written in C with a bit of assembly. It boots through
Multiboot, prints to the screen, and catches CPU exceptions such as a divide by
zero.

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

This opens a QEMU window with the kernel's output. Close the window to stop it.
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
   which tells the CPU what to run when something goes wrong.
5. It triggers a breakpoint on purpose. If the IDT works, the handler prints a
   message and the kernel carries on.
6. When `kernel_main` returns, `boot.S` halts the CPU.

Any other exception prints its name, where it happened, and the error code, then
halts. To see one, add `__asm__ volatile("ud2");` to `kernel_main`.

## Files

| File | What it does |
|---|---|
| `src/boot.S` | Multiboot header, stack setup, and the jump into C |
| `src/kernel.c` | `kernel_main`, where the C code starts |
| `src/vga.c` | Printing text and numbers to the screen |
| `src/gdt.c` | The memory segments, and switching over to them |
| `src/idt.c` | The table that maps each exception to its handler |
| `src/exception_entry.S` | Saves the registers, calls the C handler, restores them |
| `src/exceptions.c` | Decides what to do with each exception |
| `linker.ld` | Where each part of the kernel goes in memory |
| `Makefile` | Build and run commands |

## What's next

- Hardware interrupts, then keyboard input over PS/2
- Memory management, starting with a page allocator and then paging
- A simple task scheduler
