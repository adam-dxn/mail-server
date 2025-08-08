#pragma once
#include <stdbool.h>
#include <pop3_state_machine.h>

enum pop3_response
pop3_parse_username(char *username, const char *client_buf, size_t username_buf_len);
bool pop3_parse_password(const char *client_buf, const char *username, struct database *db);
enum pop3_response pop3_parse_delete(const char *client_buf, int *email_id);
enum pop3_response pop3_parse_email_id(const char *client_buf, int *email_id);
enum pop3_cmd pop3_parse_cmd(const char *client_buf);