#include <string.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
#include <database.h>
#include <pop3_state_machine.h>
#include <pop3_parser.h>

pop3_sm_action_cb pop3_fsm_table[POP3_STATE_MAX][POP3_CMD_MAX] = {{NULL}};

static struct pop3_sm_result
action_user(enum pop3_state current_state, struct pop3_session *session,
	    const char *client_buf)
{
	enum pop3_response resp;
	enum pop3_state new_state;

	assert(current_state == POP3_STATE_WAIT_USER);

	resp = pop3_parse_username(session->username, client_buf,
				   sizeof(session->username));
	if (resp == POP3_RESP_OK_250)
		new_state = POP3_STATE_WAIT_PASS;
	else
		new_state = current_state;

	return (struct pop3_sm_result){.new_state = new_state, .response = resp};
}

static struct pop3_sm_result
action_password(enum pop3_state current_state, struct pop3_session *session,
	        const char *client_buf)
{
	enum pop3_response resp;
	enum pop3_state new_state;
	bool auth;

	assert(current_state == POP3_STATE_WAIT_PASS);

	auth = pop3_parse_password(client_buf, session->username, session->db);
	if (auth) {
		new_state = POP3_STATE_AUTHENTICATED;
		resp = POP3_RESP_OK_250;
	} else {
		new_state = POP3_STATE_WAIT_USER;
		resp = POP3_RESP_UNAUTHORIZED_500;
	}
	return (struct pop3_sm_result){.new_state = new_state, .response = resp};
}

static struct pop3_sm_result
action_retrieve(enum pop3_state current_state, struct pop3_session *session,
	        const char *client_buf)
{
	enum pop3_response resp;
	int email_id;

	assert(current_state == POP3_STATE_AUTHENTICATED);

	resp = pop3_parse_email_id(client_buf, &email_id);
	if (resp != POP3_RESP_OK_250)
		return (struct pop3_sm_result){.new_state = current_state, .response = resp};
	if (!db_retrieve_email(session->db, email_id, session->email_delete_list, &session->resp)) {
		return (struct pop3_sm_result){.new_state = current_state,
					       .response = POP3_RESP_ERR_NO_SUCH_MESSAGE};
	}
	return (struct pop3_sm_result){.new_state = current_state, .response = POP3_RETR_OK};
}

static struct pop3_sm_result
action_stat(enum pop3_state current_state, struct pop3_session *session,
	    __attribute__((unused)) const char *client_buf)
{
	int msg_count, ret;
	size_t total_size;

	assert(current_state == POP3_STATE_AUTHENTICATED);
	if (!db_get_mailbox_stats(session->db, session->username, &msg_count,
				  &total_size, session->email_delete_list))
	{
		return (struct pop3_sm_result){.new_state = current_state,
					       .response = POP3_RESP_INTERNAL_ERR_451};
	}
	assert(session->resp_size >= POP3_RESPONSE_PTR_INITIAL_SIZE);
	ret = snprintf(session->resp, sizeof(session->resp_size), "%d %zu\r\n",
		       msg_count, total_size);
	if (ret < 0 || (size_t) ret > session->resp_size)
		printf("truncation or error\n");
	return (struct pop3_sm_result){.new_state = current_state, .response = POP3_STAT_OK};
}

static struct pop3_sm_result
action_list(enum pop3_state current_state, __attribute__((unused)) struct pop3_session *session,
	__attribute__((unused)) const char *client_buf)
{
	if (!db_list_all_emails(session->db, session->username,
				session->email_delete_list, &session->resp))
	{
		return (struct pop3_sm_result){.new_state = current_state,
					.response = POP3_RESP_INTERNAL_ERR_451};
	}
	if (session->resp[0] == '\0') /* There's nothing to list -> DB is currently empty */
		memcpy(session->resp, "0 0\r\n", sizeof("0 0\r\n"));
	return (struct pop3_sm_result){.new_state = current_state, .response = POP3_LIST_OK};
}

static struct pop3_sm_result
action_delete(enum pop3_state current_state, struct pop3_session *session,
	      const char *client_buf)
{
	enum pop3_response resp;
	int email_id;

	assert(current_state == POP3_STATE_AUTHENTICATED);

	resp = pop3_parse_delete(client_buf, &email_id);
	if (resp != POP3_RESP_OK_250)
		return (struct pop3_sm_result){.new_state = current_state, .response = resp};
	/* Actually remove from database when the user quits. */
	list_add(session->email_delete_list, email_id);
	return (struct pop3_sm_result){.new_state = current_state, .response = POP3_RESP_OK_250};
}

static struct pop3_sm_result
action_noop(enum pop3_state current_state, __attribute__((unused)) struct pop3_session *session,
	    __attribute__((unused)) const char *client_buf)
{
	assert(current_state == POP3_STATE_AUTHENTICATED);
	return (struct pop3_sm_result){.new_state = current_state, .response = POP3_RESP_OK_250};
}

static struct pop3_sm_result
action_reset(enum pop3_state current_state, struct pop3_session *session,
	     __attribute__((unused)) const char *client_buf)
{
	assert(current_state == POP3_STATE_AUTHENTICATED);
	/* Remove all email_id's we've queue'd up to be deleted. */
	list_remove_all(session->email_delete_list);
	return (struct pop3_sm_result){.new_state = POP3_STATE_AUTHENTICATED, .response = POP3_RESP_OK_250};
}

static struct pop3_sm_result
action_quit(enum pop3_state current_state, struct pop3_session *session,
	   __attribute__((unused)) const char *client_buf)
{
	struct node *cur = session->email_delete_list->head;

	assert(current_state == POP3_STATE_AUTHENTICATED);
	while (cur) {
		if (!db_delete_email(session->db, cur->id))
			printf("failed to delete email %u\n", cur->id);
		cur = cur->next;
	}
	list_remove_all(session->email_delete_list);
	return (struct pop3_sm_result){.new_state = POP3_STATE_WAIT_USER, .response = POP3_RESP_BYE_221};
}

void pop3_state_machine_table_init()
{
	pop3_fsm_table[POP3_STATE_WAIT_USER][POP3_CMD_USER] = action_user;
	pop3_fsm_table[POP3_STATE_WAIT_USER][POP3_CMD_QUIT] = action_quit;

	pop3_fsm_table[POP3_STATE_WAIT_PASS][POP3_CMD_PASS] = action_password;

	pop3_fsm_table[POP3_STATE_AUTHENTICATED][POP3_CMD_RETR] = action_retrieve;
	pop3_fsm_table[POP3_STATE_AUTHENTICATED][POP3_CMD_STAT] = action_stat;
	pop3_fsm_table[POP3_STATE_AUTHENTICATED][POP3_CMD_LIST] = action_list;
	pop3_fsm_table[POP3_STATE_AUTHENTICATED][POP3_CMD_DELE] = action_delete;
	pop3_fsm_table[POP3_STATE_AUTHENTICATED][POP3_CMD_NOOP] = action_noop;
	pop3_fsm_table[POP3_STATE_AUTHENTICATED][POP3_CMD_RSET] = action_reset;
	pop3_fsm_table[POP3_STATE_AUTHENTICATED][POP3_CMD_QUIT] = action_quit;
}

struct pop3_sm_result
pop3_state_machine_cmd_run(const enum pop3_state state,
			   struct pop3_session *session, const char *client_buf)
{
	struct pop3_sm_result result;
	pop3_sm_action_cb action;
	const enum pop3_cmd cmd = pop3_parse_cmd(client_buf);

	if (cmd == POP3_CMD_MAX) {
		result.response = POP3_CMD_UNKNOWN_500;
		result.new_state = state;
		return result;
	}
	action = pop3_fsm_table[state][cmd];
	if (!action) {
		result.response = POP3_RESP_CMD_NOT_ALLOWED_IN_STATE_500;
		result.new_state = state;
		return result;
	}
	return action(state, session, client_buf);
	
}