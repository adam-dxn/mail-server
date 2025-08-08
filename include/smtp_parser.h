#pragma once
#include "smtp_state_machine.h" /* enum smtp_response */

enum smtp_response
smtp_parse_email_address(char *, size_t, const char *);

enum smtp_response smtp_parse_data(struct smtp_session *, const char *);

enum smtp_cmd smtp_parse_cmd(const char *);
