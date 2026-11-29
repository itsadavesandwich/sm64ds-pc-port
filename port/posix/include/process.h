/* <process.h> for the POSIX host: the two calls the port makes. */
#ifndef SM64DS_POSIX_PROCESS_H
#define SM64DS_POSIX_PROCESS_H
#include <unistd.h>
#define _execl execl
#define _getpid getpid
#endif
