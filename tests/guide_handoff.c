/* Exercise actual process teardown, foreground polling and exec without a Kindle.
 * Run only in an empty, disposable directory. */
#define _GNU_SOURCE
#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>

static int storage_active(void) { return 0; }
static const char *tool(int writing) { (void)writing;return "/proc/self/exe"; }
static int book_stat(const char *path,struct stat *st)
{
    assert(!strcmp(path,"/mnt/us/documents/使用指南.mobi"));
    return lstat("test-book",st);
}
#define lstat book_stat
#include "../native/guide_handoff.h"
#undef lstat

static void mark(const char *name)
{
    int fd=open(name,O_WRONLY|O_CREAT|O_EXCL,0600);
    assert(fd>=0 && write(fd,"1",1)==1);
    close(fd);
}

static int mock_lipc(int argc,char **argv)
{
    assert(argc>=3);
    const char *mode=getenv("SCENARIO");
    if (!strcmp(argv[1],"com.lab126.powerd")) {
        assert(argc==3 && !strcmp(argv[2],"state"));
        puts(!strcmp(mode,"sleep")?"screenSaver":"active");
        return 0;
    }
    assert(!strcmp(argv[1],"com.lab126.appmgrd"));
    if (!strcmp(argv[2],"activeApp")) {
        assert(argc==3);
        if (!access("requested",F_OK)) puts("com.lab126.booklet.reader");
        else if (!strcmp(mode,"missing") || !strcmp(mode,"sleep") || !strcmp(mode,"view")) return 1;
        else if (access("home",F_OK)) puts("tech.hackerdude.shell_integration.launcher");
        else if (!strcmp(mode,"pw3")) return 1;
        else if (!strcmp(mode,"switch")) puts("other.application");
        else puts("com.lab126.KPPMainApp");
        return 0;
    }
    if (!strcmp(argv[2],"activeView")) {
        if (!strcmp(mode,"missing") || !strcmp(mode,"sleep") || !strcmp(mode,"pw3")) return 1;
        if (!strcmp(mode,"view")) {
            const char msg[]="  KPP_LIBRARY\r\n";
            assert(write(STDOUT_FILENO,msg,sizeof msg)==sizeof msg);
        } else puts("KPP_HOME");
        return 0;
    }
    assert(argc==4 && !strcmp(argv[2],"start"));
    assert(!strcmp(argv[3],"file:///mnt/us/documents/使用指南.mobi"));
    assert(!access("home",F_OK));
    int fd=open("test-book",O_RDONLY);
    assert(fd>=0 && !flock(fd,LOCK_EX|LOCK_NB));
    close(fd);
    mark("requested");
    if (!strcmp(mode,"timeout")) sleep(20);
    return !strcmp(mode,"reject");
}

int main(int argc,char **argv)
{
    if (argc>1) return mock_lipc(argc,argv);
    alarm(14);
    setvbuf(stdout,NULL,_IONBF,0);
    assert(!prctl(PR_SET_CHILD_SUBREAPER,1));
    mark("test-book");
    pid_t ui=fork();
    assert(ui>=0);
    if (!ui) {
        int fd=open("test-book",O_RDONLY|O_CLOEXEC);
        assert(fd>=0 && !flock(fd,LOCK_EX|LOCK_NB));
        guide_after_close(fd);
        _exit(0);
    }
    int status;
    assert(waitpid(ui,&status,0)==ui && status==0);
    /* Simulate the launcher's delayed return to Home. */
    const char *scenario=getenv("SCENARIO");
    usleep(!strcmp(scenario,"open") || !strcmp(scenario,"pw3")?850000:300000);
    assert(access("requested",F_OK));
    mark("home");
    assert(waitpid(-1,&status,0)>0 && status==0);
    assert(waitpid(-1,&status,WNOHANG)==-1 && errno==ECHILD);
    int cancel=!strcmp(scenario,"switch") || !strcmp(scenario,"sleep");
    assert((access("requested",F_OK)==0)==!cancel);
    return 0;
}
