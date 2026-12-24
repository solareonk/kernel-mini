#ifndef PROGRAMS_H
#define PROGRAMS_H

#include <stdbool.h>

/*
 * The commands that run programs from the disk: in front, where the shell waits
 * until it's over, or in the background. They get what was typed after the name.
 */
void programs_run(char *arguments);
void programs_start(char *arguments);
void programs_stop(char *arguments);

/*
 * Runs a program in front of whatever is there now, and says so if that doesn't
 * go well. Returns its exit code, or -1 if it didn't end by itself.
 */
int programs_run_for(const char *name, const char *arguments);

/* Tells how programs in the background ended, if any did since the last time. */
void programs_report(void);

#endif
