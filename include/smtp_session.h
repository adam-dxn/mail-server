#pragma once
#include <sqlite3.h>
#include <stdbool.h>
#include <smtp_state_machine.h>

#define SMTP_DATA_INITIAL_BUF_LEN 64

enum smtp_state;
enum smtp_response;

struct smtp_session {
	struct database *db;
	char from[256];
	char rcpt_to[256];
	char msg_id[64];
	char date[64];
	char *data; /* malloc'd => must be free'd */
};

struct smtp_session *smtp_session_create(const char *db_path);

bool smtp_session_is_recieving_data(enum smtp_state state);

bool smtp_session_should_resize(enum smtp_response resp);

bool smtp_session_data_resize(char **data, size_t len);

void smtp_session_free(struct smtp_session *session);

struct smtp_sm_result
smtp_session_process_input(char *client_buf, enum smtp_state current_state,
			   struct smtp_session *session);
