#ifndef I3_JSON_H
#define I3_JSON_H

#include <stddef.h>

const char *json_skip(const char *p);
const char *obj_end(const char *p);
const char *jstr(const char *src, const char *key, char *out, size_t outlen);
long jint(const char *src, const char *key);

#endif
