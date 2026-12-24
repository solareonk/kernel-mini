#ifndef PROGRAMS_H
#define PROGRAMS_H

/*
 * Small programs that run in the background and show their result on the
 * bottom line of the screen. These functions print what they did.
 */
void programs_list(void);
void program_start(const char *name);
void program_stop(const char *name);

#endif
