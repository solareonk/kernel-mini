CROSS ?= i686-elf-
QEMU  ?= qemu-system-i386

CC := $(CROSS)gcc

CFLAGS  := -std=gnu11 -ffreestanding -O2 -g -Wall -Wextra -MMD -MP
LDFLAGS := -T linker.ld -ffreestanding -nostdlib

BUILD  := build
KERNEL := $(BUILD)/kernel.elf
SRCS   := $(wildcard src/*.S src/*.c)
OBJS   := $(addprefix $(BUILD)/,$(addsuffix .o,$(basename $(notdir $(SRCS)))))

.PHONY: all run clean

all: $(KERNEL)

$(KERNEL): $(OBJS) linker.ld
	$(CC) $(LDFLAGS) -o $@ $(OBJS) -lgcc

$(BUILD)/%.o: src/%.S | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

run: $(KERNEL)
	$(QEMU) -kernel $(KERNEL) -no-reboot

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)
