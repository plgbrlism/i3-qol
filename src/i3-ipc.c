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

int resolve_socket_path(char *buf, size_t buflen)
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

int connect_i3(const char *socket_path)
{
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_un addr = {0};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path)-1);
    if (connect(fd,(struct sockaddr*)&addr,sizeof(addr)) < 0) { close(fd); return -1; }
    return fd;
}

int i3_send(int fd, uint32_t type, const char *payload)
{
    uint32_t len = payload ? (uint32_t)strlen(payload) : 0;
    i3_hdr hdr; memcpy(hdr.magic,I3_MAGIC,I3_MAGIC_LEN); hdr.length=len; hdr.type=type;
    if (write_all(fd,&hdr,sizeof(hdr))<0) return -1;
    if (len && write_all(fd,payload,len)<0) return -1;
    return 0;
}

char *i3_recv(int fd, uint32_t *type_out)
{
    i3_hdr hdr;
    if (read_all(fd,&hdr,sizeof(hdr))<0) return NULL;
    if (memcmp(hdr.magic,I3_MAGIC,I3_MAGIC_LEN)!=0) return NULL;
    if (type_out) *type_out = hdr.type;
    char *buf = malloc(hdr.length+1);
    if (!buf) return NULL;
    if (hdr.length && read_all(fd,buf,hdr.length)<0) { free(buf); return NULL; }
    buf[hdr.length]='\0';
    return buf;
}
