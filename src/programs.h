#ifndef PROGRAMS_H
#define PROGRAMS_H

/*
 * The commands that run programs from the disk: in front, where the shell waits
 * until it's over, or in the background. They get what was typed after the name.
 */
void programs_run(char *arguments);
void programs_start(char *arguments);
void programs_stop(char *arguments);

/* Tells how programs in the background ended, if any did since the last time. */
void programs_report(void);

#endif
