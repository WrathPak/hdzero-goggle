#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// True when release tag (like "v1.0.1-lumen") carries a higher x.y.z than
// the installed version (like "1.0.0-lumen-7ac5fa9"). Anything without
// three numbers compares as not newer.
bool version_is_newer(const char *tag, const char *installed);

#ifdef __cplusplus
}
#endif
