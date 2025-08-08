#pragma once
#include <stdlib.h>
#include <database.h>
#include <smtp_session.h>

#define MAX_DATA (1024 * 1024) // 1MB
#define SMTP_DOMAIN "Adams-SMTP-server.com"

struct smtp_session;

enum smtp_response {
	SMTP_RESP_OK_250 = 0,
	SMTP_RESP_GREETING_250,
	SMTP_RESP_START_DATA_354,
	SMTP_RESP_BYE_221,
	SMTP_RESP_MALFORMED_REQ_500,
	SMTP_RESP_EMAIL_TOO_LARGE_500,
	SMTP_CMD_UNKNOWN_500,
	SMTP_CMD_NOT_ALLOWED_IN_STATE_500,
	SMTP_RESP_INTERNAL_ERR_451,
	SMTP_RESP_DATA_RECIEVED_250,
	SMTP_RECV_RESP_OK_250,
	RESP_NONE
};

enum smtp_state {
	SMTP_STATE_INITIAL = 0,
	SMTP_STATE_WAIT_MAIL_FROM,
	SMTP_STATE_WAIT_RCPT_TO,
	SMTP_STATE_WAIT_DATA,
	SMTP_STATE_RECIEVING_DATA,
	SMTP_STATE_MAX
};

enum smtp_cmd {
	SMTP_CMD_HELO = 0,
	SMTP_CMD_MAIL_FROM,
	SMTP_CMD_RCPT_TO,
	SMTP_CMD_DATA,
	SMTP_CMD_DATA_BODY,
	SMTP_CMD_QUIT,
	SMTP_CMD_RSET,
	SMTP_CMD_NOOP,
	SMTP_CMD_MAX
};

struct smtp_sm_result {
	enum smtp_state new_state;
	enum smtp_response response;
};

typedef struct smtp_sm_result (*smtp_sm_action_cb)(
	enum smtp_state current_state,
	struct smtp_session *session,
	const char *client_buf
);

void smtp_state_machine_table_init(void);

smtp_sm_action_cb
smtp_state_machine_action(const enum smtp_state, const enum smtp_cmd);

struct smtp_sm_result
smtp_state_machine_cmd_run(const enum smtp_state state,
			   struct smtp_session *session, const char *client_buf);

/* Utility functions */
char *smtp_state_to_str(const enum smtp_state);
char *smtp_cmd_to_str(const enum smtp_cmd);
char *smtp_response_to_str(const enum smtp_response);
