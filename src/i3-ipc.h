#ifndef I3_IPC_H
#define I3_IPC_H

#include <stdint.h>
#include <stddef.h>

#define I3_MSG_COMMAND   0
#define I3_MSG_SUBSCRIBE 2
#define I3_MSG_GET_TREE  4
#define I3_REPLY_EVENT   (1u << 31)
#define I3_EVENT_WINDOW  (I3_REPLY_EVENT | 3u)
#define I3_EVENT_MODE    (I3_REPLY_EVENT | 14u)

char *i3_msg_tree(void);
char *i3_msg_cmd(const char *cmd);
int   i3_subscribe(const char *events);

#endif
