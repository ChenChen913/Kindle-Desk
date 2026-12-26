/* Read only the currently visible pixel dimensions. No framebuffer writes. */
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int report_size(const struct fb_var_screeninfo *info)
{
    unsigned w = info->xres;
    unsigned h = info->yres;
    if (w == 0 || h == 0 || w > 16384 || h > 16384) {
        puts("invalid-size");
        return 3;
    }
    printf("%ux%u\n", w, h);
    return 0;
}

int main(void)
{
    struct fb_var_screeninfo info = {0};
    int fd = open("/dev/fb0", O_RDONLY);
    if (fd < 0 && errno == ENOENT)
        fd = open("/dev/fb/0", O_RDONLY);
    if (fd < 0) {
        printf("open-error-%d\n", errno);
        return 1;
    }
    int rc = ioctl(fd, FBIOGET_VSCREENINFO, &info);
    int err = errno;
    close(fd);
    if (rc < 0) {
        printf("ioctl-error-%d\n", err);
        return 2;
    }
    return report_size(&info);
}
