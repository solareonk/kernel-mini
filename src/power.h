#ifndef POWER_H
#define POWER_H

/* Both of these wait until the disk is done. */
_Noreturn void power_reboot(void);

/* Turns QEMU off. Anywhere else, it asks you to press the power button. */
_Noreturn void power_off(void);

#endif
