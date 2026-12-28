/* SPDX-License-Identifier: MIT */
#include "providers/gateway_error.h"

#include <jansson.h>
#include <stdlib.h>
#include <string.h>

#include "xalloc.h"

static int identifier(const char *value, size_t size, int spaces)
{
    static const char alphabet[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-";
    if (!value || !*value || strlen(value) >= size)
        return 0;
    for (const char *p = value; *p; p++)
        if (!strchr(alphabet, *p) && !(spaces && *p == ' '))
            return 0;
    return 1;
}

/* One common upstream reports input, reserved output and total window in that order. Leave
 * unrecognized prose out of the diagnostic; only the machine code triggers compaction. */
static void token_counts(const char *message, struct gateway_error *out)
{
    long counts[3];
    const char *p = message;
    for (int i = 0; i < 3; i++) {
        p += strcspn(p, "0123456789");
        char *end;
        counts[i] = strtol(p, &end, 10);
        if (end == p || end - p > 9 || strncmp(end, " tokens", 7) != 0)
            return;
        p = end + 7;
    }
    if (counts[2] > 0 && counts[0] > counts[2] - counts[1]) {
        out->input = counts[0];
        out->output = counts[1];
        out->limit = counts[2];
    }
}

int gateway_error_parse(const char *body, struct gateway_error *out)
{
    *out = (struct gateway_error){0};
    json_t *root = body ? json_loads(body, JSON_REJECT_DUPLICATES, NULL) : NULL;
    json_t *error = json_object_get(root, "error");
    json_t *meta = json_object_get(error, "metadata");
    const char *message = json_string_value(json_object_get(error, "message"));
    if (!json_is_object(meta) || !message || strcmp(message, "Provider returned error") != 0) {
        json_decref(root);
        return 0;
    }

    const char *name = json_string_value(json_object_get(meta, "provider_name"));
    if (identifier(name, sizeof(out->provider), 1))
        memcpy(out->provider, name, strlen(name) + 1);

    json_t *raw = json_object_get(meta, "raw");
    json_t *nested = json_is_string(raw)
                         ? json_loads(json_string_value(raw), JSON_REJECT_DUPLICATES, NULL)
                         : json_incref(raw);
    json_t *cause = json_object_get(nested, "error");
    const char *code = json_string_value(json_object_get(meta, "provider_error_code"));
    const char *nested_code = json_string_value(json_object_get(cause, "code"));
    if (nested_code && (!code || !strcmp(code, "400") || !strcmp(code, "invalid_argument") ||
                        !strcmp(code, "invalid_request_error")))
        code = nested_code;
    if (identifier(code, sizeof(out->code), 0))
        memcpy(out->code, code, strlen(code) + 1);
    const char *detail = json_string_value(json_object_get(cause, "message"));
    if (detail && strcmp(out->code, "context_length_exceeded") == 0)
        token_counts(detail, out);
    json_decref(nested);
    json_decref(root);
    return 1;
}

char *gateway_error_format(long status, const struct gateway_error *error)
{
    const char *provider = *error->provider ? error->provider : "Provider";
    const char *code = *error->code ? error->code : "request rejected";
    if (error->limit)
        return xasprintf("HTTP %ld: %s: %s (input %ld + reserved output %ld exceeds %ld tokens)",
                         status, provider, code, error->input, error->output, error->limit);
    return xasprintf("HTTP %ld: %s: %s", status, provider, code);
}
