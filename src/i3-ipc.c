#include "i3-ipc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

static int write_all(int fd, const void *buf, size_t n)
{
    const char *p = buf;
    while (n) { ssize_t w = write(fd,p,n); if(w<=0) return -1; p+=w; n-=(size_t)w; }
    return 0;
}

static int read_all(int fd, void *buf, size_t n)
{
    char *p = buf;
    while (n) { ssize_t r = read(fd,p,n); if(r<=0) return -1; p+=r; n-=(size_t)r; }
    return 0;
}

static int resolve_socket_path(char *buf, size_t buflen)
{
    const char *env = getenv("I3SOCK");
    if (env && *env) {
        strncpy(buf, env, buflen-1);
        buf[buflen-1] = '\0';
        return 0;
    }
    FILE *fp = popen("i3 --get-socketpath 2>/dev/null", "r");
    if (!fp) return -1;
    if (!fgets(buf, buflen, fp)) { pclose(fp); return -1; }
    pclose(fp);
    size_t n = strlen(buf);
    if (n && buf[n-1]=='\n') buf[n-1]='\0';
    return buf[0] ? 0 : -1;
}

static int connect_i3(const char *socket_path)
{
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_un addr = {0};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path)-1);
    if (connect(fd,(struct sockaddr*)&addr,sizeof(addr)) < 0) { close(fd); return -1; }
    return fd;
}

static char *run_cmd(const char *cmd)
{
    char pcmd[1100];
    snprintf(pcmd, sizeof(pcmd), "%s 2>/dev/null", cmd);
    FILE *fp = popen(pcmd, "r");
    if (!fp) return NULL;
    size_t cap = 4096, len = 0;
    char *buf = malloc(cap);
    if (!buf) { pclose(fp); return NULL; }
    while (fgets(buf+len, (int)(cap-len), fp)) {
        len += strlen(buf+len);
        if (len == cap-1) { cap *= 2; buf = realloc(buf, cap); }
    }
    pclose(fp);
    if (!len) { free(buf); return NULL; }
    if (buf[len-1]=='\n') buf[--len]='\0';
    return buf;
}

char *i3_msg_tree(void)
{
    return run_cmd("i3-msg -t get_tree");
}

char *i3_msg_cmd(const char *cmd)
{
    char buf[1024];
    snprintf(buf, sizeof(buf), "i3-msg '%s'", cmd);
    return run_cmd(buf);
}

/* ponytail: raw socket only for event subscribe — i3-msg has no subscribe mode */
int i3_subscribe(const char *events)
{
    char sock[256] = {0};
    if (resolve_socket_path(sock, sizeof(sock)) < 0) return -1;
    int fd = connect_i3(sock);
    if (fd < 0) return -1;

    uint32_t type = I3_MSG_SUBSCRIBE;
    uint32_t len = (uint32_t)strlen(events);
    typedef struct __attribute__((packed)) { char m[6]; uint32_t l; uint32_t t; } Hdr;
    Hdr hdr = {{'i','3','-','i','p','c'}, len, type};
    if (write_all(fd, &hdr, sizeof(hdr)) < 0 || write_all(fd, events, len) < 0) {
        close(fd); return -1;
    }

    char ok[256];
    Hdr rhdr;
    if (read_all(fd, &rhdr, sizeof(rhdr)) < 0) { close(fd); return -1; }
    if (rhdr.l && read_all(fd, ok, rhdr.l) < 0) { close(fd); return -1; }
    return fd;
}
