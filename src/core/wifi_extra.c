#include "wifi_extra.h"

#include <string.h>

#ifndef WIFI_EXTRA_NO_PATHS
#include "platform/paths.h"
#endif

static void trim(char *s) {
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
    size_t i = 0;
    while (s[i] == ' ' || s[i] == '\t')
        i++;
    if (i)
        memmove(s, s + i, n - i + 1);
}

int wifi_extra_convert(FILE *in, FILE *out) {
    char line[160];
    int count = 0;
    // Strip a UTF-8 byte order mark that Windows editors like to add.
    int c0 = fgetc(in);
    if (c0 == 0xEF) {
        fgetc(in);
        fgetc(in);
    } else if (c0 != EOF) {
        ungetc(c0, in);
    }

    while (count < WIFI_EXTRA_MAX && fgets(line, sizeof(line), in)) {
        trim(line);
        if (line[0] == '\0' || line[0] == '#')
            continue;
        char *comma = strchr(line, ',');
        char *pass = "";
        if (comma) {
            *comma = '\0';
            pass = comma + 1;
            trim(line);
            trim(pass);
        }
        size_t const ssid_len = strlen(line);
        size_t const pass_len = strlen(pass);
        if (ssid_len == 0 || ssid_len > 32)
            continue;
        if (pass_len && (pass_len < 8 || pass_len > 63 || strpbrk(pass, "\"\\")))
            continue;

        // The name goes in hex so any character in it is safe.
        fprintf(out, "network={\nssid=");
        for (size_t i = 0; i < ssid_len; i++)
            fprintf(out, "%02x", (unsigned char)line[i]);
        fprintf(out, "\n");
        if (pass_len)
            fprintf(out, "psk=\"%s\"\n", pass);
        else
            fprintf(out, "key_mgmt=NONE\n");
        fprintf(out, "priority=%d\n}\n", 90 - count);
        count++;
    }
    return count;
}

#ifndef WIFI_EXTRA_NO_PATHS
int wifi_extra_networks_write(FILE *out) {
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", path_extsd(), WIFI_EXTRA_FILE);
    FILE *in = fopen(path, "r");
    if (in == NULL)
        return 0;
    int const n = wifi_extra_convert(in, out);
    fclose(in);
    return n;
}
#endif
