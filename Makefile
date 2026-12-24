CROSS ?= i686-elf-
QEMU  ?= qemu-system-i386

CC := $(CROSS)gcc

CFLAGS  := -std=gnu11 -ffreestanding -O2 -g -Wall -Wextra -MMD -MP
LDFLAGS := -T linker.ld -ffreestanding -nostdlib

BUILD  := build
KERNEL := $(BUILD)/kernel.elf
DISK   := $(BUILD)/disk
SRCS   := $(wildcard src/*.S src/*.c)
OBJS   := $(addprefix $(BUILD)/,$(addsuffix .o,$(basename $(notdir $(SRCS)))))

# Every C file in user/ becomes a program with the same name.
PROGRAMS := $(patsubst user/%.c,$(BUILD)/user/%,$(wildcard user/*.c))
USER_LIB := $(BUILD)/user/lib/lib.o

.PHONY: all disk run clean
.SECONDARY:

all: $(KERNEL) disk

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

$(BUILD) $(BUILD)/user/lib:
	mkdir -p $@

# What goes on the disk: everything in disk/, and the programs.
disk: $(PROGRAMS)
	rm -rf $(DISK)
	cp -R disk $(DISK)
	cp $(PROGRAMS) $(DISK)

# QEMU shows the folder to the kernel as a FAT16 disk. With snapshot=on, nothing
# the kernel writes can end up in the folder.
run: all
	$(QEMU) -kernel $(KERNEL) \
		-drive file=fat:$(DISK),format=raw,if=ide,snapshot=on

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d) $(PROGRAMS:=.d) $(USER_LIB:.o=.d)
