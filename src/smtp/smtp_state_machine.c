#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <smtp_state_machine.h>
#include <smtp_parser.h>
#include <database.h>

smtp_sm_action_cb smtp_fsm_table[SMTP_STATE_MAX][SMTP_CMD_MAX] = {{NULL}};

static struct smtp_sm_result
action_quit(__attribute__((unused)) enum smtp_state current_state,
	    __attribute__((unused)) struct smtp_session *session,
	    __attribute__((unused)) const char *client_buf)
{
	return (struct smtp_sm_result){.new_state = SMTP_STATE_INITIAL,
				       .response = SMTP_RESP_BYE_221};
}

static struct smtp_sm_result
action_helo(__attribute__((unused)) enum smtp_state current_state,
	    __attribute__((unused)) struct smtp_session *session,
	    __attribute__((unused)) const char *client_buf)
{
	return (struct smtp_sm_result){.new_state = SMTP_STATE_WAIT_MAIL_FROM,
				       .response = SMTP_RESP_GREETING_250};
}

static struct smtp_sm_result
action_mail_from(__attribute__((unused)) enum smtp_state current_state,
		 struct smtp_session *session,
		 const char *client_buf)
{
	enum smtp_response response;
	enum smtp_state new_state;
	
	response = smtp_parse_email_address(session->from, sizeof(session->from),
					    client_buf);
	new_state = (response == SMTP_RESP_OK_250)
		     ? SMTP_STATE_WAIT_RCPT_TO : SMTP_STATE_WAIT_MAIL_FROM;
	return (struct smtp_sm_result){.new_state = new_state, .response = response};
}

static struct smtp_sm_result
action_rcpt_to(__attribute__((unused)) enum smtp_state current_state,
	       struct smtp_session *session, const char *client_buf)
{
	enum smtp_response response;
	enum smtp_state new_state;
	
	response = smtp_parse_email_address(session->rcpt_to, sizeof(session->rcpt_to),
					    client_buf);
	new_state = (response == SMTP_RESP_OK_250)
		     ? SMTP_STATE_WAIT_DATA : SMTP_STATE_WAIT_RCPT_TO;
	return (struct smtp_sm_result){.new_state = new_state, .response = response};
}

static struct smtp_sm_result
action_reset(__attribute__((unused)) enum smtp_state current_state,
	     struct smtp_session *session,
	     __attribute__((unused)) const char *client_buf)
{
	char *realloc_buf = realloc(session->data, SMTP_DATA_INITIAL_BUF_LEN);
	if (!realloc_buf) {
		return (struct smtp_sm_result){.new_state = SMTP_STATE_WAIT_MAIL_FROM,
					       .response = SMTP_RESP_INTERNAL_ERR_451};
	}
	session->data = realloc_buf;
	memset(session->data, 0, SMTP_DATA_INITIAL_BUF_LEN);
	memset(session, 0, sizeof(*session));
	return (struct smtp_sm_result){.new_state = SMTP_STATE_WAIT_MAIL_FROM,
				       .response = SMTP_RESP_OK_250};
}

static struct smtp_sm_result
action_recieve_data_command(__attribute__((unused)) enum smtp_state current_state,
			    __attribute__((unused)) struct smtp_session *session,
			    __attribute__((unused)) const char *client_buf)
{
	return (struct smtp_sm_result){.new_state = SMTP_STATE_RECIEVING_DATA,
				       .response = SMTP_RESP_START_DATA_354};
}

static struct smtp_sm_result
action_recieve_data(__attribute__((unused)) enum smtp_state current_state,
		   struct smtp_session *session, const char *client_buf)
{
	enum smtp_response response;

	response = smtp_parse_data(session, client_buf);
	if (response == RESP_NONE) {
		/* We haven't recieved all of the data yet. Stay in this state. */
		return (struct smtp_sm_result){.new_state = SMTP_STATE_RECIEVING_DATA,
					       .response = RESP_NONE};
	}
	if (!db_store_email(session->db, session->msg_id, session->from,
			    session->rcpt_to, session->data)) {
		return (struct smtp_sm_result){.new_state = SMTP_STATE_WAIT_MAIL_FROM,
					       .response = SMTP_RESP_INTERNAL_ERR_451};
	}
	return (struct smtp_sm_result){.new_state = SMTP_STATE_WAIT_MAIL_FROM, .response = SMTP_RECV_RESP_OK_250};
}

static struct smtp_sm_result
action_noop(enum smtp_state current_state,
	    __attribute__((unused)) struct smtp_session *session,
	    __attribute__((unused)) const char *client_buf)
{
	return (struct smtp_sm_result){.new_state = current_state, .response = SMTP_RESP_OK_250};
}

void smtp_state_machine_table_init()
{
	smtp_fsm_table[SMTP_STATE_INITIAL][SMTP_CMD_HELO] = action_helo;
	smtp_fsm_table[SMTP_STATE_INITIAL][SMTP_CMD_QUIT] = action_quit;

	smtp_fsm_table[SMTP_STATE_WAIT_MAIL_FROM][SMTP_CMD_MAIL_FROM] = action_mail_from;
	smtp_fsm_table[SMTP_STATE_WAIT_MAIL_FROM][SMTP_CMD_RSET] = action_reset;
	smtp_fsm_table[SMTP_STATE_WAIT_MAIL_FROM][SMTP_CMD_QUIT] = action_quit;
	smtp_fsm_table[SMTP_STATE_WAIT_MAIL_FROM][SMTP_CMD_NOOP] = action_noop;

	smtp_fsm_table[SMTP_STATE_WAIT_RCPT_TO][SMTP_CMD_RCPT_TO] = action_rcpt_to;
	smtp_fsm_table[SMTP_STATE_WAIT_RCPT_TO][SMTP_CMD_RSET] = action_reset;
	smtp_fsm_table[SMTP_STATE_WAIT_RCPT_TO][SMTP_CMD_QUIT] = action_quit;
	smtp_fsm_table[SMTP_STATE_WAIT_RCPT_TO][SMTP_CMD_NOOP] = action_noop;

	smtp_fsm_table[SMTP_STATE_WAIT_DATA][SMTP_CMD_DATA] = action_recieve_data_command;
	smtp_fsm_table[SMTP_STATE_WAIT_DATA][SMTP_CMD_RSET] = action_reset;
	smtp_fsm_table[SMTP_STATE_WAIT_DATA][SMTP_CMD_QUIT] = action_quit;
	smtp_fsm_table[SMTP_STATE_WAIT_DATA][SMTP_CMD_NOOP] = action_noop;

	smtp_fsm_table[SMTP_STATE_RECIEVING_DATA][SMTP_CMD_DATA_BODY] = action_recieve_data;
}

smtp_sm_action_cb
smtp_state_machine_action(const enum smtp_state state, const enum smtp_cmd cmd)
{
	assert(state < SMTP_STATE_MAX);
	assert(cmd < SMTP_CMD_MAX);
	return smtp_fsm_table[state][cmd];
}

struct smtp_sm_result
smtp_state_machine_cmd_run(const enum smtp_state state,
			   struct smtp_session *session, const char *client_buf)
{
	struct smtp_sm_result result;
	smtp_sm_action_cb action;
	const enum smtp_cmd cmd = smtp_parse_cmd(client_buf);

	if (cmd == SMTP_CMD_MAX) {
		result.response = SMTP_CMD_UNKNOWN_500;
		result.new_state = state;
		return result;
	}
	action = smtp_state_machine_action(state, cmd);
	if (!action) {
		result.response = SMTP_CMD_NOT_ALLOWED_IN_STATE_500;
		result.new_state = state;
		return result;
	}
	return action(state, session, client_buf);
	
}