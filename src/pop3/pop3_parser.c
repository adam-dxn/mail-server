#include <pop3_parser.h>
#include <limits.h>
#include <string.h>
#include <database.h>
#include <stdio.h>

enum pop3_cmd
pop3_parse_cmd(const char *client_buf)
{
	if (!client_buf)
		return POP3_CMD_MAX;

	if (!strncasecmp(client_buf, "RSET", strlen("RSET")))
		return POP3_CMD_RSET;
	if (!strncasecmp(client_buf, "NOOP", strlen("NOOP")))
		return POP3_CMD_NOOP;
	if (!strncasecmp(client_buf, "QUIT", strlen("QUIT")))
		return POP3_CMD_QUIT;
	if (!strncasecmp(client_buf, "USER", strlen("USER"))) {
		return POP3_CMD_USER;
	} if (!strncasecmp(client_buf, "PASS", strlen("PASS")))
		return POP3_CMD_PASS;
	if (!strncasecmp(client_buf, "RETR", strlen("RETR")))
		return POP3_CMD_RETR;
	if (!strncasecmp(client_buf, "DELE", strlen("DELE")))
		return POP3_CMD_DELE;
	if (!strncasecmp(client_buf, "STAT", strlen("STAT")))
		return POP3_CMD_STAT;
	if (!strncasecmp(client_buf, "LIST", strlen("LIST")))
		return POP3_CMD_LIST;
	return POP3_CMD_MAX;
}

enum pop3_response
pop3_parse_username(char *username, const char *client_buf,
		    size_t username_buf_len)
{
	const char *start, *end;
	size_t len;

	if (strncmp(client_buf, "USER ", strlen("USER ")) != 0)	
		return POP3_RESP_MALFORMED_REQ_500;

	start = client_buf + strlen("USER ");
	end = strpbrk(start, "\r\n");

	if (!end) /* Can't find CRLF */
		return POP3_RESP_MALFORMED_REQ_500;
	
	len = end - start;
	if (len == 0)
		return POP3_RESP_MALFORMED_REQ_500;
	if (len >= username_buf_len)
		return POP3_RESP_USERNAME_TOO_LONG_500;

	memcpy(username, start, len);
	username[len] = '\0';
	return POP3_RESP_OK_250;
}

bool
pop3_parse_password(const char *client_buf, const char *username,
		    struct database *db)
{
	const char *start, *end;
	char password[256];
	size_t len;

	if (strncmp(client_buf, "PASS ", strlen("PASS ")) != 0)
		return false;

	start = client_buf + strlen("PASS ");
	end = strpbrk(start, "\r\n");
	if (!end)
		return false;

	len = end - start;
	if (len == 0 || len >= sizeof(password))
		return false;

	memcpy(password, start, len);
	password[len] = '\0';
	return db_password_matches(db, username, password);
}

enum pop3_response
pop3_parse_email_id(const char *client_buf, int *email_id)
{
	const char *start;
	char *endptr;
	long id;

	if (strncmp(client_buf, "RETR ", strlen("RETR ")) != 0)
		return POP3_RESP_MALFORMED_REQ_500;

	start = client_buf + strlen("RETR ");
	id = strtol(start, &endptr, 10);

	if (start == endptr || id <= 0 || id > INT_MAX)
		return POP3_RESP_MALFORMED_REQ_500;

	*email_id = id;
	return POP3_RESP_OK_250;
}

enum pop3_response
pop3_parse_delete(const char *client_buf, int *email_id)
{
	const char *start;
	char *endptr;
	long id;

	if (strncmp(client_buf, "DELE ", strlen("DELE ")) != 0)
		return POP3_RESP_MALFORMED_REQ_500;

	start = client_buf + strlen("DELE ");
	id = strtol(start, &endptr, 10);

	if (start == endptr || id <= 0 || id > INT_MAX)
		return POP3_RESP_MALFORMED_REQ_500;

	*email_id = id;
	return POP3_RESP_OK_250;
}