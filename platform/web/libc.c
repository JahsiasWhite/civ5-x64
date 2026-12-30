// C library calls Lua needs that WASI doesn't have. Both always fail.
#include <errno.h>
#include <stdio.h>

FILE* tmpfile(void)
{
    errno = ENOTSUP;
    return NULL;
}

int system(const char* command)
{
    errno = ENOTSUP;
    return command ? -1 : 0;
}
