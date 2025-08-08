#include <pop3_state_machine.h>
#include <string.h>
#include <assert.h>

char *pop3_state_to_str(const enum pop3_state state)
{
	switch (state) {
	case POP3_STATE_WAIT_USER: return "POP3_STATE_WAIT_USER";
	case POP3_STATE_WAIT_PASS: return "POP3_STATE_WAIT_PASS";
	case POP3_STATE_AUTHENTICATED: return "POP3_STATE_AUTHENTICATED";
	case POP3_STATE_MAX:
		assert(0);
		return "error";
	}
	assert(0);
	return "unknown";
}

char *pop3_cmd_to_str(const enum pop3_cmd cmd)
{
	switch (cmd) {
	case POP3_CMD_USER: return "USER";
	case POP3_CMD_PASS: return "PASS";
	case POP3_CMD_STAT: return "STAT";
	case POP3_CMD_LIST: return "LIST";
	case POP3_CMD_RETR: return "RETR";
	case POP3_CMD_DELE: return "DELE";
	case POP3_CMD_NOOP: return "NOOP";
	case POP3_CMD_RSET: return "RSET";
	case POP3_CMD_QUIT: return "QUIT";
	case POP3_CMD_MAX:
		assert(0);
		return "error";
	}
	assert(0);
	return "unknown";
}

static bool pop3_prepend_ok(char **email_body_ptr)
{
	size_t ok_len, old_len, new_len;
	char *realloc_buf;

	if (!email_body_ptr || !*email_body_ptr)
		return false;

	ok_len = strlen("+OK\r\n");
	old_len = strlen(*email_body_ptr);
	new_len = ok_len + old_len;

	realloc_buf = realloc(*email_body_ptr, new_len + 1);
	if (!realloc_buf)
		return false;

	memmove(realloc_buf + ok_len, realloc_buf, old_len + 1);
	memcpy(realloc_buf, "+OK\r\n", ok_len);
	*email_body_ptr = realloc_buf;
	return true;
}

char *pop3_response_to_str(const enum pop3_response r, char *db_response)
{
	switch (r) {
	case POP3_STAT_OK:
	case POP3_LIST_OK:
	case POP3_RETR_OK:
		assert(db_response != NULL);
		if (!pop3_prepend_ok(&db_response))
			return "-ERR internal server error\r\n";
		return db_response;
	case POP3_RESP_OK_250: return "+OK\r\n";
	case POP3_RESP_GREETING_250: return "+OK POP3 server ready\r\n";
	case POP3_RESP_BYE_221: return "+OK goodbye\r\n";
	case POP3_RESP_MALFORMED_REQ_500: return "-ERR request malformed\r\n";
	case POP3_RESP_UNAUTHORIZED_500: return "-ERR unauthorized\r\n";
	case POP3_RESP_USERNAME_TOO_LONG_500: return "-ERR username too long\r\n";
	case POP3_RESP_INTERNAL_ERR_451: return "-ERR internal server error\r\n";
	case POP3_RESP_CMD_NOT_ALLOWED_IN_STATE_500: return "-ERR command not allowed in state\r\n";
	case POP3_CMD_UNKNOWN_500: return "-ERR unknown command\r\n";
	case POP3_RESP_ERR_NO_SUCH_MESSAGE: return "-ERR no such message\r\n";
	case POP3_RESP_NONE:
		assert(0);
		return "error";
	}
	assert(0);
	return "unknown";
}
