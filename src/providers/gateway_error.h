/* SPDX-License-Identifier: MIT */
#ifndef HAX_PROVIDERS_GATEWAY_ERROR_H
#define HAX_PROVIDERS_GATEWAY_ERROR_H

/* Only bounded identifiers and counts may leave the gateway envelope. In particular, the
 * upstream error message can quote the prompt or credentials. Empty fields are unknown. */
struct gateway_error {
    char provider[65];
    char code[65];
    long input;
    long output;
    long limit;
};

/* Return 1 for a gateway rejection, 0 for other error shapes. Always initializes out. */
int gateway_error_parse(const char *body, struct gateway_error *out);
char *gateway_error_format(long status, const struct gateway_error *error);

#endif /* HAX_PROVIDERS_GATEWAY_ERROR_H */
