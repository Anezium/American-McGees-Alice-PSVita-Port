#include "update.h"
#include <string.h>

int up_allowed(const char *url) {
    static const char *const hosts[] = {
        "api.github.com", "github.com", "objects.githubusercontent.com",
        "release-assets.githubusercontent.com", "github-releases.githubusercontent.com"
    };
    if (!url || strncmp(url, "https://", 8)) return 0;
    for (const unsigned char *p = (const unsigned char *)url; *p; ++p)
        if (*p <= 32 || *p >= 127 || *p == '\\' || *p == '#') return 0;
    const char *host = url + 8, *slash = strchr(host, '/');
    if (!slash) return 0;
    for (unsigned i = 0; i < sizeof hosts / sizeof *hosts; ++i)
        if ((size_t)(slash - host) == strlen(hosts[i]) &&
            !memcmp(host, hosts[i], slash - host)) return 1;
    return 0;
}
