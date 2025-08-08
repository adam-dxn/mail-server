#pragma once
#include <stdlib.h>
#include <stdbool.h>
#include <sqlite3.h>
#include <linkedlist.h>
#include <pop3_state_machine.h>

#define POP3_RESPONSE_PTR_INITIAL_SIZE 128

enum pop3_response;

struct pop3_session {
	char username[128];
	/* Used for LIST, RETR and STAT. Must be free'd */
	char *resp;
	size_t resp_size;
	struct database *db;
	/* List of emails to be deleted on QUIT. */
	struct linked_list *email_delete_list;
};

struct pop3_session *pop3_session_create(const char *db_path);

void pop3_session_free(struct pop3_session *session);

bool pop3_session_resp_reset(char **resp, const size_t new_size);