#include "core/version_cmp.h"

#include <ctype.h>
#include <stdio.h>

static bool parse(const char *s, int v[3]) {
    while (s && *s && !isdigit((unsigned char)*s))
        s++; // "v1.2.3" and "lumen-1.2.3" alike
    return s && sscanf(s, "%d.%d.%d", &v[0], &v[1], &v[2]) == 3;
}

bool version_is_newer(const char *tag, const char *installed) {
    int a[3], b[3];
    if (!parse(tag, a) || !parse(installed, b))
        return false;
    for (int i = 0; i < 3; i++)
        if (a[i] != b[i])
            return a[i] > b[i];
    return false;
}
