#pragma once
#include <pop3_session.h>

/* Small enough for STAT. RETR and LIST will most likely require a realloc. */

struct pop3_session;

enum pop3_cmd {
	POP3_CMD_USER = 0,
	POP3_CMD_PASS,
	POP3_CMD_STAT,
	POP3_CMD_LIST,
	POP3_CMD_RETR,
	POP3_CMD_DELE,
	POP3_CMD_NOOP,
	POP3_CMD_RSET,
	POP3_CMD_QUIT,
	POP3_CMD_MAX
};

enum pop3_state {
	POP3_STATE_WAIT_USER,
	POP3_STATE_WAIT_PASS,
	POP3_STATE_AUTHENTICATED,
	POP3_STATE_MAX
};

enum pop3_response {
	POP3_RESP_OK_250 = 0,
	POP3_STAT_OK,
	POP3_LIST_OK,
	POP3_RETR_OK,
	POP3_RESP_GREETING_250,
	POP3_RESP_BYE_221,
	POP3_RESP_MALFORMED_REQ_500,
	POP3_RESP_UNAUTHORIZED_500,
	POP3_RESP_USERNAME_TOO_LONG_500,
	POP3_RESP_INTERNAL_ERR_451,
	POP3_RESP_CMD_NOT_ALLOWED_IN_STATE_500,
	POP3_CMD_UNKNOWN_500,
	POP3_RESP_ERR_NO_SUCH_MESSAGE,
	POP3_RESP_NONE
};

struct pop3_sm_result {
	enum pop3_state new_state;
	enum pop3_response response;
};

typedef struct pop3_sm_result (*pop3_sm_action_cb)(
	enum pop3_state current_state,
	struct pop3_session *session,
	const char *client_buf
);

void pop3_state_machine_table_init();

pop3_sm_action_cb
pop3_state_machine_action(const enum pop3_state, const enum pop3_cmd);

struct pop3_sm_result
pop3_state_machine_cmd_run(const enum pop3_state state,
			   struct pop3_session *session, const char *client_buf);

/* Utility functions */
char *pop3_state_to_str(const enum pop3_state);
char *pop3_cmd_to_str(const enum pop3_cmd);
char *pop3_response_to_str(const enum pop3_response, char *);