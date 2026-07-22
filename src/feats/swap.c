#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../i3-ipc.h"
#include "../i3-tree.h"

static void usage(void) {
    puts("i3-qol swap — swap focused window with neighbor\n"
         "\nUsage: i3-qol swap <left|right|up|down>");
}

int run_swap(int argc, char *argv[])
{
    if (argc != 2 || !strcmp(argv[1],"-h") || !strcmp(argv[1],"--help")) {
        usage(); return argc!=2;
    }

    const char *dir = argv[1];
    if (strcmp(dir,"left")!=0 && strcmp(dir,"right")!=0 &&
        strcmp(dir,"up")!=0   && strcmp(dir,"down")!=0) {
        fprintf(stderr,"Invalid direction: %s\n",dir);
        return 1;
    }

    char sock[256]={0};
    if (resolve_socket_path(sock,sizeof(sock))<0) {
        fprintf(stderr,"Cannot find i3 socket (is i3 running?)\n");
        return 1;
    }

    int fd = connect_i3(sock);
    if (fd<0) { fprintf(stderr,"Cannot connect to i3 socket\n"); return 1; }

    i3_send(fd, I3_MSG_GET_TREE, NULL);
    char *tree = i3_recv(fd, NULL);
    if (!tree) { fprintf(stderr,"Failed to get tree\n"); close(fd); return 1; }

    long focused_id=0, neighbor_id=0;
    if (!find_focused_id(tree, &focused_id)) {
        free(tree); close(fd);
        fprintf(stderr,"No focused window\n");
        return 1;
    }

    if (!find_neighbor_id(tree, dir, focused_id, &neighbor_id)) {
        free(tree); close(fd);
        return 0;
    }
    free(tree);

    char cmd[128];
    snprintf(cmd,sizeof(cmd),
             "[con_id=%ld] swap container with con_id %ld",
             focused_id, neighbor_id);
    i3_send(fd, I3_MSG_COMMAND, cmd);
    char *r = i3_recv(fd, NULL);
    free(r);

    close(fd);
    return 0;
}
