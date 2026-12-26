/* Test binary only. Report the same ENOSYS as a Linux kernel without
 * getrandom to the readiness probe and to Mbed TLS's own entropy module.
 * Never synthesize random bytes. The library must use a real Linux device. */
#include <errno.h>
#include <sys/random.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <assert.h>

int legacy_random_error=ENOSYS;

ssize_t getrandom(void *buf,size_t length,unsigned flags)
{
    (void)buf; (void)length; (void)flags;
    errno=legacy_random_error;
    return -1;
}

static long kernel_without_getrandom(long number,...)
{
    assert(number==SYS_getrandom);
    errno=ENOSYS;
    return -1;
}

#define syscall kernel_without_getrandom
#include "entropy_poll.c"
#undef syscall
