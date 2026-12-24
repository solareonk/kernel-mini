# kernel-mini

A small 32-bit x86 kernel, written from scratch in C with a bit of assembly. It
runs several programs at once and saves files to a disk. There's a shell, a text
editor, a file browser, and Snake.

I'm building it to learn how an operating system works, starting from the very
first instruction.

## Running it

On macOS, with [Homebrew](https://brew.sh):

```bash
brew install qemu i686-elf-gcc
make run
```

Click the QEMU window and type `help` for the commands, or try one of these:

| Type this | What you get |
|---|---|
| `files` | A file browser |
| `edit todo.txt` | A text editor |
| `snake` | Snake, which remembers your best score |
| `start clock` | A clock that keeps running in the background |
| `crash null` | A program that crashes, and a kernel that doesn't |

Ctrl+C ends the program you're running. `files` and `edit` have their own keys,
which are at the bottom of the screen. What you save ends up in `disk.img`, so
delete that file to start over.

## Writing a program

Every C file in `user/` becomes a program. Save this as `user/repeat.c`, run
`make run` again, and type `repeat after me`:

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

Everything else a program can do is in `user/lib/lib.h`.

## What's inside

- Paging and a heap
- Multitasking, with every program in user mode and in its own memory
- System calls for the screen, the keyboard, files, and running other programs
- FAT16 with folders and long file names
- Drivers for the text screen, PS/2 keyboard, timer, and IDE disk

The kernel is in `src/`, and `src/kernel.c` is a good place to start reading.

It has only run in QEMU so far. Still to do: running on a real PC,
floating-point numbers, and the right date on files.
