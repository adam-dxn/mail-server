#include "smtp_state_machine.h"
#include <stdlib.h>
#include <assert.h>

char *smtp_state_to_str(const enum smtp_state state)
{
	switch (state) {
	case SMTP_STATE_INITIAL: return "SMTP_STATE_INITIAL";
	case SMTP_STATE_WAIT_MAIL_FROM: return "SMTP_STATE_WAIT_MAIL_FROM";
	case SMTP_STATE_WAIT_RCPT_TO: return "SMTP_STATE_WAIT_RCPT_TO";
	case SMTP_STATE_WAIT_DATA: return "SMTP_STATE_WAIT_DATA";
	case SMTP_STATE_RECIEVING_DATA:  return "SMTP_STATE_RECIEVING_DATA";
	case SMTP_STATE_MAX:
		assert(0);
		return "error";
	}
	assert(0);
	return "unknown";
}

char *smtp_cmd_to_str(const enum smtp_cmd cmd)
{
	switch (cmd) {
	case SMTP_CMD_HELO: return "HELO";
	case SMTP_CMD_MAIL_FROM: return "MAIL_FROM";
	case SMTP_CMD_RCPT_TO: return "RCPT_TO";
	case SMTP_CMD_DATA: return "DATA";
	case SMTP_CMD_RSET: return "RSET";
	case SMTP_CMD_NOOP: return "NOOP";
	case SMTP_CMD_QUIT: return "QUIT";
	case SMTP_CMD_DATA_BODY: return "SMTP_CMD_DATA_BODY";
	case SMTP_CMD_MAX:
		assert(0);
		return "error";
	}
	assert(0);
	return "unknown";
}

char *smtp_response_to_str(const enum smtp_response r)
{
	switch(r) {
	case SMTP_RESP_OK_250: return "250 OK\r\n";
	case SMTP_RECV_RESP_OK_250: return "250 data recieved OK\r\n";
	case SMTP_RESP_GREETING_250: return "250 welcome to Adam's SMTP server\r\n";
	case SMTP_RESP_START_DATA_354: return "354 start data\r\n";
	case SMTP_RESP_BYE_221: return "221 Bye\r\n";
	case SMTP_CMD_UNKNOWN_500: return "500 command unknown\r\n";
	case SMTP_CMD_NOT_ALLOWED_IN_STATE_500: return "500 command not allowed in state\r\n";
	case SMTP_RESP_MALFORMED_REQ_500: return "500 request malformed\r\n";
	case SMTP_RESP_EMAIL_TOO_LARGE_500: return "500 email address too large. 255 character limit\r\n";
	case SMTP_RESP_INTERNAL_ERR_451: return "451 internal error\r\n";
	case SMTP_RESP_DATA_RECIEVED_250: return "250 data recieved\r\n";
	case RESP_NONE:
		assert(0);
		return "error";
	}
	assert(0);
	return "unknown";
}