#include "disk.h"

#include "io.h"
#include "tasks.h"

/* The first of two ATA channels, at the same ports ever since the 1980s. */
#define DATA_PORT    0x1F0
#define COUNT_PORT   0x1F2
#define SECTOR_0     0x1F3      /* the sector number, 8 bits at a time */
#define SECTOR_8     0x1F4
#define SECTOR_16    0x1F5
#define DRIVE_PORT   0x1F6      /* and here the last 4 bits */
#define COMMAND_PORT 0x1F7      /* for writing */
#define STATUS_PORT  0x1F7      /* for reading */
#define CONTROL_PORT 0x3F6

#define FIRST_DRIVE   0xE0
#define NO_INTERRUPTS 0x02

#define COMMAND_READ     0x20
#define COMMAND_WRITE    0x30
#define COMMAND_FLUSH    0xE7
#define COMMAND_IDENTIFY 0xEC

#define STATUS_ERROR      0x01
#define STATUS_DATA_READY 0x08
#define STATUS_FAULT      0x20
#define STATUS_BUSY       0x80

/* The sector number has 28 bits. */
#define MAX_SECTORS (1u << 28)

/*
 * Most of the time the drive answers right away. If it doesn't, sleep between
 * the tries, and give up after a few seconds.
 */
#define POLLS_PER_TRY 10000
#define MAX_TRIES     500

static uint32_t sector_count;

/* The drive needs 400 ns before its status means anything. */
static void pause_briefly(void)
{
    for (int i = 0; i < 4; i++)
        inb(CONTROL_PORT);
}

/* Waits until the drive isn't busy, and until these status bits are set. */
static bool wait_for(uint8_t wanted)
{
    pause_briefly();
    for (int try = 0; try < MAX_TRIES; try++) {
        for (int i = 0; i < POLLS_PER_TRY; i++) {
            uint8_t status = inb(STATUS_PORT);

            if (status & STATUS_BUSY)
                continue;
            if (status & (STATUS_ERROR | STATUS_FAULT))
                return false;
            if ((status & wanted) == wanted)
                return true;
        }

        /*
         * Let other tasks run while the drive is busy. There are none yet when
         * the kernel starts up, so then all we can do is keep asking.
         */
        if (task_name())
            task_sleep(1);
    }
    return false;
}

static void send_command(uint8_t command, uint32_t sector, uint8_t count)
{
    outb(DRIVE_PORT, FIRST_DRIVE | sector >> 24);
    pause_briefly();
    outb(COUNT_PORT, count);
    outb(SECTOR_0, sector & 0xFF);
    outb(SECTOR_8, sector >> 8 & 0xFF);
    outb(SECTOR_16, sector >> 16 & 0xFF);
    outb(COMMAND_PORT, command);
}

bool disk_init(void)
{
    uint16_t info[SECTOR_SIZE / 2];

    /* We ask the drive when it's done, so it doesn't have to tell us. */
    outb(CONTROL_PORT, NO_INTERRUPTS);
    send_command(COMMAND_IDENTIFY, 0, 0);
    pause_briefly();

    /* Without a drive there is nothing to set these bits, or all are set. */
    uint8_t status = inb(STATUS_PORT);

    if (status == 0 || status == 0xFF || !wait_for(STATUS_DATA_READY))
        return false;
    insw(DATA_PORT, info, SECTOR_SIZE / 2);

    sector_count = info[60] | (uint32_t)info[61] << 16;
    if (sector_count > MAX_SECTORS)
        sector_count = MAX_SECTORS;
    return sector_count > 0;
}

uint32_t disk_sector_count(void)
{
    return sector_count;
}

static bool exists(uint32_t sector, uint32_t count)
{
    return sector <= sector_count && count <= sector_count - sector;
}

bool disk_read(uint32_t sector, uint32_t count, void *buffer)
{
    uint8_t *to = buffer;

    if (!exists(sector, count))
        return false;

    for (; count > 0; count--, sector++, to += SECTOR_SIZE) {
        send_command(COMMAND_READ, sector, 1);
        if (!wait_for(STATUS_DATA_READY))
            return false;
        insw(DATA_PORT, to, SECTOR_SIZE / 2);
    }
    return true;
}

bool disk_write(uint32_t sector, uint32_t count, const void *buffer)
{
    const uint8_t *from = buffer;

    if (!exists(sector, count))
        return false;

    for (; count > 0; count--, sector++, from += SECTOR_SIZE) {
        send_command(COMMAND_WRITE, sector, 1);
        if (!wait_for(STATUS_DATA_READY))
            return false;
        outsw(DATA_PORT, from, SECTOR_SIZE / 2);

        /* Only now does it find out whether writing works. */
        if (!wait_for(0))
            return false;
    }
    return true;
}

bool disk_flush(void)
{
    send_command(COMMAND_FLUSH, 0, 0);
    return wait_for(0);
}
