#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

static void leave(void)
{
    puts("left");
}

/* stat() and atexit() come from the shipped libc_nonshared.a. */
int main(void)
{
    struct stat status;

    if (stat("/", &status) != 0 || !S_ISDIR(status.st_mode) || atexit(leave) != 0)
        return 1;

    puts("C 42");
    return 0;
}
