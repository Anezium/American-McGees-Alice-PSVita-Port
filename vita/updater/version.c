#include "update.h"
#include <string.h>

static int digit(char c) { return c >= '0' && c <= '9'; }

// APP_VER packs one minor digit and one patch digit. v2.1 means 02.10.
int up_version(const char *p) {
    if (*p == 'v') ++p;
    if (!digit(*p)) return 0;
    int major = *p++ - '0';
    if (digit(*p)) major = major * 10 + *p++ - '0';
    if (!major || *p++ != '.' || !digit(*p)) return 0;
    int minor = *p++ - '0', patch = 0;
    if (*p == '.') {
        if (!digit(*++p)) return 0;
        patch = *p++ - '0';
    } else if (digit(*p)) {
        patch = *p++ - '0';
    }
    if (*p && strcmp(p, "-beta")) return 0;
    return major * 100 + minor * 10 + patch;
}
