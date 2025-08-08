#include <stdlib.h>
#include <smtp_session.h>
#include <string.h>
#include <smtp_parser.h>

struct smtp_session *smtp_session_create(const char *db_path)
{
	struct smtp_session *session = calloc(1, sizeof(struct smtp_session));
	if (!session)
		return NULL;
	session->db = db_init(db_path);
	/* Session data is allocated as needed. */
	return session;
}

void smtp_session_free(struct smtp_session *session)
{
	if (session->data)
		free(session->data);
	free(session);
}

bool smtp_session_is_recieving_data(enum smtp_state state)
{
	return state == SMTP_STATE_RECIEVING_DATA;
}

bool smtp_session_should_resize(enum smtp_response resp)
{
	return resp == SMTP_RECV_RESP_OK_250;
}

bool
smtp_session_data_resize(char **data, size_t len)
{
	char *realloc_buf = realloc(*data, len);
	if (!realloc_buf)
		return false;
	*data = realloc_buf;
	memset(*data, 0, len);
	return true;
}

struct smtp_sm_result
smtp_session_process_input(char *client_buf,
			   enum smtp_state current_state,
			   struct smtp_session *session)
{
	if (smtp_session_is_recieving_data(current_state)) {
		struct smtp_sm_result result;
		smtp_sm_action_cb action;

		action = smtp_state_machine_action(SMTP_STATE_RECIEVING_DATA,
						   SMTP_CMD_DATA_BODY);
		result = action(current_state, session, client_buf);
		return result;
	}
	return smtp_state_machine_cmd_run(current_state, session, client_buf);
}
