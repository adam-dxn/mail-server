#include <unity.h>
#include <pop3_state_machine.h>
#include <pop3_parser.h>
#include <database.h>
#include <pop3_session.h>
#include <smtp_state_machine.h>
#include <smtp_session.h>
#include <smtp_parser.h>
#include <string.h>
#include <stdio.h>

#define DB_TEST_PATH "test_mailserver.db"

void setUp(void) {}
void tearDown(void) {}

static struct pop3_session *create_session_and_user(void)
{
	struct pop3_session *session = pop3_session_create(DB_TEST_PATH);
	TEST_ASSERT(session != NULL);

	if (!db_username_exists(session->db, "theericdoan")) {
		TEST_ASSERT(db_user_create(session->db, "theericdoan", "password123"));
	}
	return session;
}

static void authenticate_session(struct pop3_session *session)
{
	struct pop3_sm_result sm_result;

	sm_result = pop3_state_machine_cmd_run(POP3_STATE_WAIT_USER,
					       session, "USER theericdoan\r\n");
	TEST_ASSERT_EQUAL_INT(POP3_STATE_WAIT_PASS, sm_result.new_state);
	TEST_ASSERT_EQUAL_INT(POP3_RESP_OK_250, sm_result.response);

	sm_result = pop3_state_machine_cmd_run(POP3_STATE_WAIT_PASS,
					       session, "PASS password123\r\n");
	TEST_ASSERT_EQUAL_INT(POP3_STATE_AUTHENTICATED, sm_result.new_state);
	TEST_ASSERT_EQUAL_INT(POP3_RESP_OK_250, sm_result.response);
}

void test_pop3_user_cmd_transitions_to_wait_pass(void)
{
	struct pop3_session *session = create_session_and_user();

	struct pop3_sm_result result = pop3_state_machine_cmd_run(
		POP3_STATE_WAIT_USER, session, "USER theericdoan\r\n");

	TEST_ASSERT_EQUAL_INT(POP3_STATE_WAIT_PASS, result.new_state);
	TEST_ASSERT_EQUAL_INT(POP3_RESP_OK_250, result.response);

	pop3_session_free(session);
}

void test_pop3_pass_cmd_transitions_to_authenticated(void)
{
	struct pop3_session *session = create_session_and_user();

	struct pop3_sm_result result;

	result = pop3_state_machine_cmd_run(
		 POP3_STATE_WAIT_USER, session, "USER theericdoan\r\n");
	TEST_ASSERT_EQUAL_INT(POP3_STATE_WAIT_PASS, result.new_state);

	result = pop3_state_machine_cmd_run(
		 result.new_state, session, "PASS password123\r\n");
	TEST_ASSERT_EQUAL_INT(POP3_STATE_AUTHENTICATED, result.new_state);
	TEST_ASSERT_EQUAL_INT(POP3_RESP_OK_250, result.response);

	pop3_session_free(session);
}

void test_pop3_noop_cmd_stays_authenticated(void)
{
	struct pop3_session *session = create_session_and_user();
	authenticate_session(session);

	struct pop3_sm_result result = pop3_state_machine_cmd_run(
		POP3_STATE_AUTHENTICATED, session, "NOOP\r\n");

	TEST_ASSERT_EQUAL_INT(POP3_STATE_AUTHENTICATED, result.new_state);
	TEST_ASSERT_EQUAL_INT(POP3_RESP_OK_250, result.response);

	pop3_session_free(session);
}

void test_pop3_stat_returns_zero_messages(void)
{
	struct pop3_session *session = create_session_and_user();
	authenticate_session(session);

	struct pop3_sm_result result = pop3_state_machine_cmd_run(
		POP3_STATE_AUTHENTICATED, session, "STAT\r\n");

	TEST_ASSERT_EQUAL_INT(POP3_STATE_AUTHENTICATED, result.new_state);
	TEST_ASSERT_EQUAL_INT(POP3_STAT_OK, result.response);
	TEST_ASSERT_EQUAL_STRING("0 0\r\n", session->resp);

	pop3_session_free(session);
}

void test_pop3_list_returns_zero_messages(void)
{
	struct pop3_session *session = create_session_and_user();
	authenticate_session(session);

	struct pop3_sm_result result = pop3_state_machine_cmd_run(
		POP3_STATE_AUTHENTICATED, session, "LIST\r\n");

	TEST_ASSERT_EQUAL_INT(POP3_STATE_AUTHENTICATED, result.new_state);
	TEST_ASSERT_EQUAL_INT(POP3_LIST_OK, result.response);
	TEST_ASSERT_EQUAL_STRING("0 0\r\n", session->resp);

	pop3_session_free(session);
}

/* SMTP TESTS... */
static struct smtp_session *create_smtp_session(void)
{
	struct smtp_session *session = smtp_session_create(DB_TEST_PATH);
	TEST_ASSERT_NOT_NULL(session);
	return session;
}

void test_smtp_helo_transitions_to_wait_mail_from(void)
{
	struct smtp_session *session = create_smtp_session();

	struct smtp_sm_result result = smtp_session_process_input(
		"HELO adam.com\r\n", SMTP_STATE_INITIAL, session);

	TEST_ASSERT_EQUAL_INT(SMTP_RESP_GREETING_250, result.response);
	TEST_ASSERT_EQUAL_INT(SMTP_STATE_WAIT_MAIL_FROM, result.new_state);

	smtp_session_free(session);
}

void test_smtp_mail_from_transitions_to_wait_rcpt_to(void)
{
	struct smtp_session *session = create_smtp_session();

	session->from[0] = '\0';
	struct smtp_sm_result result = smtp_session_process_input(
		"MAIL FROM:<sender@example.com>\r\n", SMTP_STATE_WAIT_MAIL_FROM, session);

	TEST_ASSERT_EQUAL_INT(SMTP_RESP_OK_250, result.response);
	TEST_ASSERT_EQUAL_INT(SMTP_STATE_WAIT_RCPT_TO, result.new_state);
	TEST_ASSERT_EQUAL_STRING("sender@example.com", session->from);

	smtp_session_free(session);
}

void test_smtp_rcpt_to_transitions_to_wait_data(void)
{
	struct smtp_session *session = create_smtp_session();

	struct smtp_sm_result result = smtp_session_process_input(
		"RCPT TO:<receiver@example.com>\r\n", SMTP_STATE_WAIT_RCPT_TO, session);

	TEST_ASSERT_EQUAL_INT(SMTP_RESP_OK_250, result.response);
	TEST_ASSERT_EQUAL_INT(SMTP_STATE_WAIT_DATA, result.new_state);
	TEST_ASSERT_EQUAL_STRING("receiver@example.com", session->rcpt_to);

	smtp_session_free(session);
}

void test_smtp_data_cmd_transitions_to_receiving_data(void)
{
	struct smtp_session *session = create_smtp_session();

	struct smtp_sm_result result = smtp_session_process_input(
		"DATA\r\n", SMTP_STATE_WAIT_DATA, session);

	TEST_ASSERT_EQUAL_INT(SMTP_RESP_START_DATA_354, result.response);
	TEST_ASSERT_EQUAL_INT(SMTP_STATE_RECIEVING_DATA, result.new_state);

	smtp_session_free(session);
}

void test_smtp_data_body_partial_input_stays_in_receiving_data(void)
{
	struct smtp_session *session = create_smtp_session();
	strncpy(session->msg_id, "msg-id-123", sizeof(session->msg_id));
	strncpy(session->from, "from@example.com", sizeof(session->from));
	strncpy(session->rcpt_to, "to@example.com", sizeof(session->rcpt_to));

	struct smtp_sm_result result = smtp_session_process_input(
		"Hello, this is part 1 of the email", SMTP_STATE_RECIEVING_DATA, session);

	TEST_ASSERT_EQUAL_INT(RESP_NONE, result.response);
	TEST_ASSERT_EQUAL_INT(SMTP_STATE_RECIEVING_DATA, result.new_state);

	smtp_session_free(session);
}

void test_smtp_data_body_complete_stores_email(void)
{
	struct smtp_session *session = create_smtp_session();
	strncpy(session->msg_id, "msg-id-123", sizeof(session->msg_id));
	strncpy(session->from, "from@example.com", sizeof(session->from));
	strncpy(session->rcpt_to, "to@example.com", sizeof(session->rcpt_to));

	struct smtp_sm_result result = smtp_session_process_input(
		"Hello\r\nThis is a complete email.\r\n.\r\n", SMTP_STATE_RECIEVING_DATA, session);

	TEST_ASSERT_EQUAL_INT(SMTP_RECV_RESP_OK_250, result.response);
	TEST_ASSERT_EQUAL_INT(SMTP_STATE_WAIT_MAIL_FROM, result.new_state);

	smtp_session_free(session);
}

void test_smtp_rset_resets_session(void)
{
	struct smtp_session *session = create_smtp_session();

	strncpy(session->from, "from@example.com", sizeof(session->from));
	strncpy(session->rcpt_to, "to@example.com", sizeof(session->rcpt_to));
	session->data = malloc(SMTP_DATA_INITIAL_BUF_LEN);
	snprintf(session->data, SMTP_DATA_INITIAL_BUF_LEN, "Test data");

	struct smtp_sm_result result = smtp_session_process_input(
		"RSET\r\n", SMTP_STATE_WAIT_MAIL_FROM, session);

	TEST_ASSERT_EQUAL_INT(SMTP_RESP_OK_250, result.response);
	TEST_ASSERT_EQUAL_INT(SMTP_STATE_WAIT_MAIL_FROM, result.new_state);
	TEST_ASSERT_EQUAL_CHAR('\0', session->from[0]);
	TEST_ASSERT_EQUAL_CHAR('\0', session->rcpt_to[0]);

	smtp_session_free(session);
}

void test_smtp_noop_stays_in_same_state(void)
{
	struct smtp_session *session = create_smtp_session();

	struct smtp_sm_result result = smtp_session_process_input(
		"NOOP\r\n", SMTP_STATE_WAIT_MAIL_FROM, session);

	TEST_ASSERT_EQUAL_INT(SMTP_RESP_OK_250, result.response);
	TEST_ASSERT_EQUAL_INT(SMTP_STATE_WAIT_MAIL_FROM, result.new_state);

	smtp_session_free(session);
}

void test_smtp_quit_responds_221(void)
{
	struct smtp_session *session = create_smtp_session();

	struct smtp_sm_result result = smtp_session_process_input(
		"QUIT\r\n", SMTP_STATE_WAIT_MAIL_FROM, session);

	TEST_ASSERT_EQUAL_INT(SMTP_RESP_BYE_221, result.response);
	TEST_ASSERT_EQUAL_INT(SMTP_STATE_INITIAL, result.new_state);

	smtp_session_free(session);
}

void test_smtp_parse_data_ignores_date_and_msg_id(void)
{
	struct smtp_session *session = smtp_session_create(DB_TEST_PATH);
	TEST_ASSERT_NOT_NULL(session);

	strncpy(session->from, "alice@example.com", sizeof(session->from));
	strncpy(session->rcpt_to, "bob@example.com", sizeof(session->rcpt_to));

	const char *body_input = "Hello Bob,\r\nThis is a test.\r\n.\r\n";
	enum smtp_response resp = smtp_parse_data(session, body_input);
	TEST_ASSERT_EQUAL(SMTP_RESP_OK_250, resp);
	TEST_ASSERT_NOT_NULL(session->data);

	const char *expected_start = "From: alice@example.com\r\nTo: bob@example.com\r\n";
	TEST_ASSERT_TRUE_MESSAGE(
		strncmp(session->data, expected_start, strlen(expected_start)) == 0,
		"Header does not start with From and To as expected"
	);

	const char *header_end = strstr(session->data, "\r\n\r\n");
	TEST_ASSERT_NOT_NULL_MESSAGE(header_end, "Missing blank line between headers and body");
	header_end += 4;

	const char *expected_body = "Hello Bob,\r\nThis is a test.\r\n.\r\n";
	TEST_ASSERT_EQUAL_STRING(expected_body, header_end);

	smtp_session_free(session);
}



int main(void) {
	UNITY_BEGIN();

	pop3_state_machine_table_init();
	RUN_TEST(test_pop3_user_cmd_transitions_to_wait_pass);
	RUN_TEST(test_pop3_pass_cmd_transitions_to_authenticated);
	RUN_TEST(test_pop3_noop_cmd_stays_authenticated);
	RUN_TEST(test_pop3_stat_returns_zero_messages);
	RUN_TEST(test_pop3_list_returns_zero_messages);

	smtp_state_machine_table_init();
	RUN_TEST(test_smtp_helo_transitions_to_wait_mail_from);
	RUN_TEST(test_smtp_mail_from_transitions_to_wait_rcpt_to);
	RUN_TEST(test_smtp_rcpt_to_transitions_to_wait_data);
	RUN_TEST(test_smtp_data_cmd_transitions_to_receiving_data);
	RUN_TEST(test_smtp_data_body_partial_input_stays_in_receiving_data);
	RUN_TEST(test_smtp_data_body_complete_stores_email);
	RUN_TEST(test_smtp_rset_resets_session);
	RUN_TEST(test_smtp_noop_stays_in_same_state);
	RUN_TEST(test_smtp_quit_responds_221);

	RUN_TEST(test_smtp_parse_data_ignores_date_and_msg_id);
	return UNITY_END();
}

