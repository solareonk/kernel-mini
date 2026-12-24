CROSS ?= i686-elf-
QEMU  ?= qemu-system-i386

CC := $(CROSS)gcc

# For tools that run on this computer, and not in the kernel.
HOST_CC ?= cc

CFLAGS  := -std=gnu11 -ffreestanding -O2 -g -Wall -Wextra -MMD -MP
LDFLAGS := -T linker.ld -ffreestanding -nostdlib

BUILD  := build
KERNEL := $(BUILD)/kernel.elf
DISK   := $(BUILD)/disk
MKDISK := $(BUILD)/mkdisk
IMAGE  := disk.img
SRCS   := $(wildcard src/*.S src/*.c)
OBJS   := $(addprefix $(BUILD)/,$(addsuffix .o,$(basename $(notdir $(SRCS)))))

# Every C file in user/ becomes a program with the same name.
PROGRAMS := $(patsubst user/%.c,$(BUILD)/user/%,$(wildcard user/*.c))
USER_LIB := $(BUILD)/user/lib/lib.a
LIB_OBJS := $(patsubst user/%.c,$(BUILD)/user/%.o,$(wildcard user/lib/*.c))

.PHONY: all disk run clean
.SECONDARY:

all: $(KERNEL) $(MKDISK) disk

$(KERNEL): $(OBJS) linker.ld
	$(CC) $(LDFLAGS) -o $@ $(OBJS) -lgcc

$(BUILD)/%.o: src/%.S | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/user/%.o: user/%.c | $(BUILD)/user/lib
	$(CC) $(CFLAGS) -Iuser/lib -c $< -o $@

$(BUILD)/user/%: $(BUILD)/user/%.o $(USER_LIB) user/lib/program.ld
	$(CC) -T user/lib/program.ld -ffreestanding -nostdlib -s -o $@ $< $(USER_LIB) -lgcc

# From a library, a program only gets the files that it uses.
$(USER_LIB): $(LIB_OBJS)
	$(CROSS)ar rcs $@ $^

$(BUILD) $(BUILD)/user/lib:
	mkdir -p $@

# What goes on the disk: everything in disk/, and the programs.
disk: $(PROGRAMS)
	rm -rf $(DISK)
	cp -R disk $(DISK)
	cp $(PROGRAMS) $(DISK)

# This puts files on a disk image, with the same FAT code that the kernel uses.
$(MKDISK): tools/mkdisk.c src/fat.c src/folder.c src/volume.c src/*.h | $(BUILD)
	$(HOST_CC) -std=gnu11 -O2 -Wall -Wextra -o $@ $(filter %.c,$^)

# The image keeps what you save in the kernel. Delete it to start over.
run: all
	$(MKDISK) $(IMAGE) $(DISK)
	$(QEMU) -kernel $(KERNEL) -drive file=$(IMAGE),format=raw,if=ide

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d) $(PROGRAMS:=.d) $(LIB_OBJS:.o=.d)
