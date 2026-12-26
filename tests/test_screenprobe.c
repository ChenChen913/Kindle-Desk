/* Exercise the production entry point with an in-memory Linux framebuffer fixture. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int scenario;
static int opened;
static int closed;

static int fake_open(const char *path, int flags)
{
    assert(flags == O_RDONLY);
    assert(strcmp(path, opened ? "/dev/fb/0" : "/dev/fb0") == 0);
    opened++;
    if (scenario == 1 && opened == 1) { errno = ENOENT; return -1; }
    if (scenario == 2) { errno = EACCES; return -1; }
    return 9;
}
static int fake_ioctl(int fd, unsigned long cmd, struct fb_var_screeninfo *out)
{
    assert(fd == 9 && cmd == FBIOGET_VSCREENINFO);
    if (scenario == 3) { errno = EINVAL; return -1; }
    out->xres = scenario == 4 ? 0 : 1072;
    out->yres = 1448;
    out->xres_virtual = 1088;
    out->yres_virtual = 3072;
    return 0;
}
static int fake_close(int fd)
{
    assert(fd == 9);
    closed++;
    errno = 0;
    return 0;
}

#define main run_probe
#define open fake_open
#define ioctl fake_ioctl
#define close fake_close
#include "../native/screenprobe.c"
#undef main
#undef open
#undef ioctl
#undef close

int main(void)
{
    const int expected[] = {0, 0, 1, 2, 3};
    for (scenario = 0; scenario < 5; scenario++) {
        opened = closed = 0;
        int rc = run_probe();
        assert(rc == expected[scenario]);
        assert(opened == (scenario == 1 ? 2 : 1));
        assert(closed == (scenario == 2 ? 0 : 1));
    }
    return 0;
}
