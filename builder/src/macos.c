#define _XOPEN_SOURCE 700
#include "builder.h"
#include "config.h"
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <sys/wait.h>
#endif

static volatile sig_atomic_t interrupted;
static void handle_signal(int sig) { (void)sig; interrupted=1; }
static int progress(enum Stage stage, unsigned percent, void *unused) {
    (void)unused;
    fprintf(stderr, "%3u%%  %s\n", percent, builder_stage(stage));
    return !interrupted;
}

static int resource_dir(char *dir) {
    char path[PATH_MAX];
#ifdef __APPLE__
    uint32_t size=sizeof(path);
    if (_NSGetExecutablePath(path, &size)) return 0;
#else
    ssize_t n=readlink("/proc/self/exe", path, sizeof(path));
    if (n<0 || (size_t)n>=sizeof(path)) return 0;
    path[n]=0;
#endif
    if (!realpath(path, dir)) return 0;
    char *slash=strrchr(dir, '/');
    if (!slash) return 0;
    *slash=0;
    return 1;
}

static int build(const char *gd, const char *package, const char *output) {
    signal(SIGINT,handle_signal);
    signal(SIGTERM,handle_signal);
    int result=builder_run(gd,package,output,progress,NULL);
    fprintf(stderr,"[%d] %s\n",result,builder_message(result));
    return result;
}

#ifdef __APPLE__
// Native dialogs return a language and two absolute paths, one per line.
// Neither the selected files nor any generated file is ever executed.
static int dialog(char *const args[], char *reply, size_t capacity) {
    int fds[2], status;
    if (pipe(fds)<0) return 0;
    pid_t pid=fork();
    if (pid==0) {
        close(fds[0]);
        if (fds[1]!=STDOUT_FILENO) {
            if (dup2(fds[1], STDOUT_FILENO)<0) _exit(127);
            close(fds[1]);
        }
        execv(args[0], args);
        _exit(127);
    }
    close(fds[1]);
    if (pid<0) { close(fds[0]); return 0; }
    size_t used=0;
    int ok=1;
    for (;;) {
        char buf[1024];
        ssize_t n=read(fds[0], buf, sizeof(buf));
        if (n<0 && errno==EINTR) continue;
        if (n<0) ok=0;
        if (n<=0) break;
        if ((size_t)n>=capacity-used || memchr(buf,0,(size_t)n)) { ok=0; continue; }
        memcpy(reply+used, buf, (size_t)n);
        used+=(size_t)n;
    }
    close(fds[0]);
    while (waitpid(pid, &status, 0)<0) if (errno!=EINTR) return 0;
    if (!ok || !WIFEXITED(status) || WEXITSTATUS(status)!=0) return 0;
    while (used && (reply[used-1]=='\n' || reply[used-1]=='\r')) --used;
    reply[used]=0;
    return 1;
}

static int gui(const char *dir, const char *package) {
    char script[PATH_MAX], selection[2*PATH_MAX+16], answer[32], code[16];
    int size=snprintf(script,sizeof(script),"%s/../Resources/Builder.applescript",dir);
    if (size<0 || (size_t)size>=sizeof(script)) return 70;
    char *choose[]={"/usr/bin/osascript",script,"choose",NULL};
    if (!dialog(choose,selection,sizeof(selection))) {
        fprintf(stderr,"Cannot open the file selection dialogs.\n");
        return 70;
    }
    if (!*selection) return 0; // User cancelled.
    char *gd=strchr(selection,'\n');
    if (!gd) return 70;
    *gd++=0;
    char *output=strchr(gd,'\n');
    if (!output) return 70;
    *output++=0;
    if ((strcmp(selection,"ko") && strcmp(selection,"en")) ||
        *gd!='/' || *output!='/' || strchr(output,'\n') ||
        strchr(gd,'\r') || strchr(output,'\r')) return 70;
    int result=build(gd,package,output);
    snprintf(code,sizeof(code),"%d",result);
    char *finish[]={"/usr/bin/osascript",script,"result",selection,code,
                    output,(char *)builder_message(result),NULL};
    if (!dialog(finish,answer,sizeof(answer))) {
        fprintf(stderr,"Cannot display the result dialog.\n");
        return result?result:70;
    }
    if (result==RESULT_OK && !strcmp(answer,"reveal")) {
        execl("/usr/bin/open","open","-R",output,(char *)NULL);
        perror("Could not reveal the ROM in Finder");
    }
    return result;
}
#endif

int main(int argc, char **argv) {
    if (argc==2 && !strcmp(argv[1],"--version")) {
        printf("Initial D GBA Tour ROM Builder %s\nROM %s\n",BUILDER_VERSION,ROM_VERSION);
        return 0;
    }
    if (argc==2 && !strcmp(argv[1],"--help")) {
        printf("Initial D GBA Tour ROM Builder %s\n"
               "On macOS, open the app to choose files.\n"
               "Usage: builder --build /path/gds-0033.chd /path/new-output.gba\n"
               "Restores %s offline. Existing files are never replaced.\n",
               BUILDER_VERSION,ROM_VERSION);
        return 0;
    }
    char dir[PATH_MAX], package[PATH_MAX];
    if (!resource_dir(dir)) return 70;
    int n=snprintf(package,sizeof(package),"%s/../Resources/%s",dir,PACK_NAME);
    if (n<0 || (size_t)n>=sizeof(package)) return 70;
#ifdef __APPLE__
    if (argc==1 || (argc==2 && !strncmp(argv[1],"-psn_",5))) return gui(dir,package);
#endif
    if (argc!=4 || strcmp(argv[1],"--build")) {
        fprintf(stderr,"Use --help for usage.\n");
        return 64;
    }
    return build(argv[2],package,argv[3]);
}
