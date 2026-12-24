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

.PHONY: all disk run clean

all: $(KERNEL) disk

$(KERNEL): $(OBJS) linker.ld
	$(CC) $(LDFLAGS) -o $@ $(OBJS) -lgcc

$(BUILD)/%.o: src/%.S | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

disk: | $(BUILD)
	rm -rf $(DISK)
	cp -R disk $(DISK)

# QEMU shows the folder to the kernel as a FAT16 disk. With snapshot=on, nothing
# the kernel writes can end up in the folder.
run: all
	$(QEMU) -kernel $(KERNEL) \
		-drive file=fat:$(DISK),format=raw,if=ide,snapshot=on

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)
