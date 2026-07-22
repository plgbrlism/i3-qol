#include "i3-tree.h"
#include "i3-json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *focused;
    const char *parent;
    char        ws_num[16];
    int         depth;
    int         found;
} Walk;

static void walk_node(const char *node, const char *parent_node,
                      int depth, const char *ws_num, Walk *w)
{
    if (w->found || !node || *node!='{') return;

    const char *end = obj_end(node);

    char type[32]={0};
    jstr(node,"type",type,sizeof(type));

    char new_ws[16];
    memcpy(new_ws, ws_num, sizeof(new_ws));
    int new_depth = depth;

    if (strcmp(type,"workspace")==0) {
        long num = jint(node,"num");
        snprintf(new_ws,sizeof(new_ws),"%ld",num);
        new_depth = 0;
    }

    {
        const char *p = node+1;
        while (p < end && *p!='}') {
            while (p<end && (*p==' '||*p=='\n'||*p=='\r'||*p=='\t'||*p==',')) p++;
            if (*p!='"') break;
            const char *ks=p+1; p++;
            while (p<end && *p!='"') p++;
            size_t klen = (size_t)(p-ks);
            if (*p) p++;
            while (*p==' ') p++;
            if (*p==':') p++;
            while (*p==' ') p++;
            if (klen==7 && strncmp(ks,"focused",7)==0) {
                if (strncmp(p,"true",4)==0) {
                    w->found   = 1;
                    w->focused = node;
                    w->parent  = parent_node;
                    w->depth   = new_depth;
                    memcpy(w->ws_num,new_ws,sizeof(w->ws_num));
                    return;
                }
            }
            p = json_skip(p);
        }
    }

    const char *arr_keys[2] = {"\"nodes\":", "\"floating_nodes\":"};
    for (int ak=0; ak<2; ak++) {
        const char *ap = strstr(node, arr_keys[ak]);
        if (!ap || ap>=end) continue;
        ap += strlen(arr_keys[ak]);
        while (*ap==' ') ap++;
        if (*ap!='[') continue;
        ap++;

        int nchildren=0;
        {
            const char *cp=ap;
            while(*cp && *cp!=']') {
                while(*cp==' '||*cp==','||*cp=='\n') cp++;
                if(*cp=='{'){nchildren++; cp=obj_end(cp);}
                else if(*cp!=']') cp++;
            }
        }

        int child_depth = (nchildren > 1) ? new_depth+1 : new_depth;

        const char *cp=ap;
        while (*cp && *cp!=']' && !w->found) {
            while(*cp==' '||*cp==','||*cp=='\n'||*cp=='\r'||*cp=='\t') cp++;
            if (*cp=='{') {
                const char *child=cp;
                walk_node(child, node, child_depth, new_ws, w);
                cp=obj_end(child);
            } else if(*cp!=']') cp++;
        }
    }
}

int get_focused(const char *tree, Con *c)
{
    memset(c,0,sizeof(*c));
    Walk w={0};
    walk_node(tree, tree, 0, "-1", &w);
    if (!w.found) return 0;

    const char *f   = w.focused;
    const char *par = w.parent;

    c->id         = jint(f,"id");
    c->fullscreen = (int)jint(f,"fullscreen_mode");
    c->depth      = w.depth;
    memcpy(c->ws_num, w.ws_num, sizeof(c->ws_num));
    jstr(par,"layout",c->parent_layout,sizeof(c->parent_layout));

    char flo[32]={0};
    jstr(f,"floating",flo,sizeof(flo));
    char ntype[32]={0};
    jstr(f,"type",ntype,sizeof(ntype));
    c->floating = (strstr(flo,"_on")!=NULL) || (strcmp(ntype,"floating_con")==0);

    const char *fend   = obj_end(f);
    const char *rect_p = strstr(f,"\"rect\":");
    if (rect_p && rect_p < fend) {
        c->x      = jint(rect_p,"x");
        c->y      = jint(rect_p,"y");
        c->width  = jint(rect_p,"width");
        c->height = jint(rect_p,"height");
    }

    return (c->id != 0);
}

int find_focused_id(const char *tree, long *id_out)
{
    Walk w={0};
    walk_node(tree, tree, 0, "-1", &w);
    if (!w.found) return 0;
    *id_out = jint(w.focused,"id");
    return (*id_out != 0);
}

#define MAX_CHILDREN 67

static int collect_children(const char *arr, const char **nodes, long *ids, int max)
{
    int n = 0;
    const char *p = arr;
    while (*p && *p!=']' && n<max) {
        while (*p==' '||*p==','||*p=='\n'||*p=='\r'||*p=='\t') p++;
        if (*p=='{') {
            nodes[n] = p;
            ids[n]   = jint(p,"id");
            n++;
            p = obj_end(p);
        } else if (*p!=']') p++;
    }
    return n;
}

static const char *top_level_key(const char *node, const char *end, const char *key)
{
    size_t klen = strlen(key);
    const char *p = node+1;
    while (p < end && *p!='}') {
        while (p<end && (*p==' '||*p=='\n'||*p=='\r'||*p=='\t'||*p==',')) p++;
        if (*p!='"') break;
        const char *ks=p+1; p++;
        while (p<end && *p!='"') p++;
        size_t kl = (size_t)(p-ks);
        if (*p) p++;
        while (*p==' ') p++;
        if (*p==':') p++;
        while (*p==' ') p++;
        if (kl==klen && strncmp(ks,key,klen)==0) return p;
        p = json_skip(p);
    }
    return NULL;
}

static int collect_path(const char *node, long focused_id,
                        long *path, int maxdepth, int depth)
{
    if (!node || *node!='{') return 0;
    const char *end = obj_end(node);
    const char *ap = top_level_key(node, end, "nodes");
    if (!ap) return 0;
    while (*ap==' ') ap++;
    if (*ap!='[') return 0;
    ap++;

    const char *cnodes[MAX_CHILDREN]; long cids[MAX_CHILDREN];
    int n = collect_children(ap, cnodes, cids, MAX_CHILDREN);

    for (int i=0;i<n;i++) {
        if (cids[i]==focused_id) {
            if (depth<maxdepth) path[depth]=jint(node,"id");
            return depth+1;
        }
        int r = collect_path(cnodes[i], focused_id, path, maxdepth, depth+1);
        if (r) { if (depth<maxdepth) path[depth]=jint(node,"id"); return r; }
    }
    return 0;
}

static int sibling_in_dir(const char *node, long child_id,
                           const char *dir, long *neighbor_out)
{
    const char *end = obj_end(node);
    const char *ap = top_level_key(node, end, "nodes");
    if (!ap) return 0;
    while (*ap==' ') ap++;
    if (*ap!='[') return 0;
    ap++;

    const char *cnodes[MAX_CHILDREN]; long cids[MAX_CHILDREN];
    int n = collect_children(ap, cnodes, cids, MAX_CHILDREN);
    for (int fi=0; fi<n; fi++) {
        if (cids[fi]!=child_id) continue;

        char layout[32]={0};
        jstr(node,"layout",layout,sizeof(layout));

        int horiz = strcmp(layout,"splith")==0 || strcmp(layout,"tabbed")==0;
        int vert  = strcmp(layout,"splitv")==0 || strcmp(layout,"stacked")==0;

        int want_prev = (horiz && !strcmp(dir,"left")) || (vert && !strcmp(dir,"up"));
        int want_next = (horiz && !strcmp(dir,"right"))|| (vert && !strcmp(dir,"down"));

        if (want_prev && fi>0)   { *neighbor_out = cids[fi-1]; return 1; }
        if (want_next && fi<n-1) { *neighbor_out = cids[fi+1]; return 1; }
        return 0;
    }
    return 0;
}

static const char *find_node_by_id(const char *node, long id)
{
    if (!node || *node!='{') return NULL;
    if (jint(node,"id")==id) return node;
    const char *end = obj_end(node);
    const char *ap = top_level_key(node, end, "nodes");
    if (!ap) return NULL;
    while (*ap==' ') ap++;
    if (*ap!='[') return NULL;
    ap++;
    const char *cnodes[MAX_CHILDREN]; long cids[MAX_CHILDREN];
    int n = collect_children(ap, cnodes, cids, MAX_CHILDREN);
    for (int i=0;i<n;i++) {
        const char *r = find_node_by_id(cnodes[i], id);
        if (r) return r;
    }
    return NULL;
}

int find_neighbor_id(const char *tree, const char *dir, long focused_id, long *neighbor_out)
{
    *neighbor_out = 0;

#define MAX_DEPTH 32
    long path[MAX_DEPTH]={0};
    int depth = collect_path(tree, focused_id, path, MAX_DEPTH, 0);
    if (!depth) return 0;

    long child_id = focused_id;
    for (int d=depth-1; d>=0; d--) {
        long ancestor_id = path[d];
        const char *ancestor = find_node_by_id(tree, ancestor_id);
        if (!ancestor) break;
        if (sibling_in_dir(ancestor, child_id, dir, neighbor_out)) return 1;

        char atype[32]={0};
        jstr(ancestor,"type",atype,sizeof(atype));
        if (strcmp(atype,"workspace")==0 || strcmp(atype,"output")==0) break;

        child_id = ancestor_id;
    }
    return 0;
}
