#ifndef I3_TREE_H
#define I3_TREE_H

typedef struct {
    long id;
    long x, y;
    long width, height;
    int  fullscreen;
    int  depth;
    int  floating;
    char ws_num[16];
    char parent_layout[32];
} Con;

int get_focused(const char *tree, Con *c);
int find_focused_id(const char *tree, long *id_out);
int find_neighbor_id(const char *tree, const char *dir, long focused_id, long *neighbor_out);

#endif
