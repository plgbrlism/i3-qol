#ifndef I3_IPC_H
#define I3_IPC_H

#include <stdint.h>
#include <stddef.h>

#define I3_MAGIC         "i3-ipc"
#define I3_MAGIC_LEN     6
#define I3_MSG_COMMAND   0
#define I3_MSG_SUBSCRIBE 2
#define I3_MSG_GET_TREE  4
#define I3_REPLY_EVENT   (1u << 31)
#define I3_EVENT_WINDOW  (I3_REPLY_EVENT | 3u)
#define I3_EVENT_MODE    (I3_REPLY_EVENT | 14u)

typedef struct __attribute__((packed)) {
    char     magic[I3_MAGIC_LEN];
    uint32_t length;
    uint32_t type;
} i3_hdr;

int resolve_socket_path(char *buf, size_t buflen);
int connect_i3(const char *socket_path);
int i3_send(int fd, uint32_t type, const char *payload);
char *i3_recv(int fd, uint32_t *type_out);

#endif
