#include <pop3_session.h>
#include <database.h>
#include <string.h>
#include <stdio.h>

void
pop3_session_free(struct pop3_session *session)
{
	if (session->resp)
		free(session->resp);
	db_close(session->db);
	list_free(session->email_delete_list);
	free(session);
}

struct pop3_session *pop3_session_create(const char *db_path)
{
	struct pop3_session *session = calloc(1, sizeof(struct pop3_session));
	if (!session) {
		goto session_malloc_fail;
	}
	session->db = db_init(db_path);
	if (!session->db) {
		goto db_init_fail;
	}
	session->resp_size = POP3_RESPONSE_PTR_INITIAL_SIZE;
	session->resp = calloc(1, session->resp_size);
	if (!session->resp) {
		goto resp_malloc_fail;
	}
	session->email_delete_list = list_create();
	if (!session->email_delete_list) {
		goto delete_list_fail;
	}
	return session;

delete_list_fail:
	free(session->resp);
resp_malloc_fail:
	db_close(session->db);
db_init_fail:
	free(session);
session_malloc_fail:
	printf("pop3_session_create() fail\n");
	return NULL;

}

bool pop3_session_resp_reset(char **resp, const size_t new_size)
{
	char *realloc_buf = realloc(*resp, new_size);
	if (!realloc_buf)
		return false;
	*resp = realloc_buf;
	memset(*resp, 0, new_size);
	return true;
}