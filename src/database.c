#include "database.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

#define LIST_EMAIL_INITAIL_BUF_SIZE 512

static const char* CREATE_EMAILS_TABLE =
	"CREATE TABLE IF NOT EXISTS emails ("
	"  id INTEGER PRIMARY KEY AUTOINCREMENT,"
	"  message_id TEXT UNIQUE,"
	"  sender TEXT NOT NULL,"
	"  recipient TEXT NOT NULL,"
	"  full_email TEXT NOT NULL,"
	"  created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP"
	")";

static const char* CREATE_USERS_TABLE =
	"CREATE TABLE IF NOT EXISTS users ("
	"  id INTEGER PRIMARY KEY AUTOINCREMENT,"
	"  username TEXT UNIQUE NOT NULL,"
	"  password TEXT NOT NULL"
	")";

static const char* SQL_USERNAME_EXISTS = "SELECT 1 FROM users WHERE username = ?;";
static const char* SQL_USER_CREATE = "INSERT INTO users (username, password) VALUES (?, ?);";
static const char* SQL_PASSWORD_MATCHES = "SELECT password FROM users WHERE username = ?;";
static const char* SQL_STORE_EMAIL = "INSERT INTO emails (message_id, sender, recipient, full_email) VALUES (?, ?, ?, ?);";
static const char* SQL_DELETE_EMAIL = "DELETE FROM emails WHERE id = ?;";
static const char* SQL_MAILBOX_STATS = "SELECT id, LENGTH(full_email) FROM emails WHERE recipient = ?;";
static const char* SQL_LIST_EMAILS = "SELECT id, LENGTH(full_email) FROM emails WHERE recipient = ?;";
static const char* SQL_RETRIEVE_EMAIL = "SELECT full_email FROM emails WHERE id = ?;";

#define PREPARE_STATEMENT(db, stmt_var, sql) \
	do { \
		if (sqlite3_prepare_v2((db)->db, (sql), -1, &(db)->stmt_var, NULL) != SQLITE_OK) { \
			printf("Failed to prepare statement %s: %s\n", #stmt_var, sqlite3_errmsg((db)->db)); \
			db_close(db); \
			return NULL; \
		} \
	} while(0)

#define EXEC_SQL(db, sql) \
	do { \
		if (sqlite3_exec((db)->db, (sql), NULL, NULL, NULL) != SQLITE_OK) { \
			printf("SQL execution failed: %s\nError: %s\n", (sql), sqlite3_errmsg((db)->db)); \
			sqlite3_close((db)->db); \
			free(db); \
			return NULL; \
		} \
	} while (0)

struct database *db_init(const char *db_path)
{
	struct database *db = calloc(1, sizeof(struct database));
	if (!db) {
		return NULL;
	}	
	if (sqlite3_open(db_path, &db->db) != SQLITE_OK) {
		printf("sqlite3_open() fail: '%s'\n", sqlite3_errmsg(db->db));
		free(db);
		return NULL;
	}
	EXEC_SQL(db, CREATE_EMAILS_TABLE);
	EXEC_SQL(db, CREATE_USERS_TABLE);
	PREPARE_STATEMENT(db, username_exists_stmt, SQL_USERNAME_EXISTS);
	PREPARE_STATEMENT(db, user_create_stmt, SQL_USER_CREATE);
	PREPARE_STATEMENT(db, password_matches_stmt, SQL_PASSWORD_MATCHES);
	PREPARE_STATEMENT(db, store_email_stmt, SQL_STORE_EMAIL);
	PREPARE_STATEMENT(db, delete_email_stmt, SQL_DELETE_EMAIL);
	PREPARE_STATEMENT(db, mailbox_stats_stmt, SQL_MAILBOX_STATS);
	PREPARE_STATEMENT(db, list_emails_stmt, SQL_LIST_EMAILS);
	PREPARE_STATEMENT(db, retrieve_email_stmt, SQL_RETRIEVE_EMAIL);
	return db;
}

static void db_reset_stmt(sqlite3_stmt *stmt)
{
	assert(stmt);
	sqlite3_reset(stmt);
	sqlite3_clear_bindings(stmt);
}

bool db_username_exists(struct database *db, const char *username)
{
	int ret;

	db_reset_stmt(db->username_exists_stmt);
	sqlite3_bind_text(db->username_exists_stmt, 1, username, -1, SQLITE_STATIC);
	ret = sqlite3_step(db->username_exists_stmt);
	if (ret == SQLITE_ROW) {
		return true;
	}
	return false;
}

bool db_user_create(struct database *db, const char *username, const char *password)
{
	int ret;

	if (db_username_exists(db, username)) {
		printf("User creation failed - username '%s' already exists\n", username);
		return false;
	}
	db_reset_stmt(db->user_create_stmt);
	sqlite3_bind_text(db->user_create_stmt, 1, username, -1, SQLITE_STATIC);
	sqlite3_bind_text(db->user_create_stmt, 2, password, -1, SQLITE_STATIC);

	ret = sqlite3_step(db->user_create_stmt);
	if (ret != SQLITE_DONE) {
		printf("sqlite3_step() fail: '%s'\n", sqlite3_errmsg(db->db));
		return false;
	}
	printf("db_user_create success - created user '%s'\n", username);
	return true;
}

bool db_password_matches(struct database *db, const char *username, const char *password)
{
	const char *retrieved_password;
	int ret;

	db_reset_stmt(db->password_matches_stmt);
	sqlite3_bind_text(db->password_matches_stmt, 1, username, -1, SQLITE_STATIC);

	ret = sqlite3_step(db->password_matches_stmt);
	if (ret != SQLITE_ROW) {
		printf("sqlite3_step() fail: '%s'\n", sqlite3_errmsg(db->db));
		return false;
	}
	retrieved_password = (const char *)sqlite3_column_text(db->password_matches_stmt, 0);
	return retrieved_password && !strncmp(retrieved_password, password,
					      strlen(retrieved_password));
}

bool db_store_email(struct database *db, const char *msg_id, const char *from,
					const char *rcpt_to, const char *data)
{
	sqlite3_stmt *stmt = db->store_email_stmt;

	db_reset_stmt(stmt);
	sqlite3_bind_text(stmt, 1, msg_id, -1, SQLITE_STATIC);
	sqlite3_bind_text(stmt, 2, from, -1, SQLITE_STATIC);
	sqlite3_bind_text(stmt, 3, rcpt_to, -1, SQLITE_STATIC);
	sqlite3_bind_text(stmt, 4, data, -1, SQLITE_STATIC);

	if (sqlite3_step(stmt) != SQLITE_DONE) {
		printf("sqlite3_step() fail: '%s'\n", sqlite3_errmsg(db->db));
		return false;
	}
	return true;
}

bool db_delete_email(struct database *db, const int email_id)
{
	sqlite3_stmt *stmt = db->delete_email_stmt;

	db_reset_stmt(stmt);
	sqlite3_bind_int(stmt, 1, email_id);
	if (sqlite3_step(stmt) != SQLITE_DONE) {
		printf("sqlite3_step() fail: '%s'\n", sqlite3_errmsg(db->db));
		return false;
	}
	return true;
}

bool db_get_mailbox_stats(struct database *db, const char *recipient, int *msg_count,
			  size_t *total_size, struct linked_list *deleted_list)
{
	sqlite3_stmt *stmt = db->mailbox_stats_stmt;

	db_reset_stmt(stmt);
	sqlite3_bind_text(stmt, 1, recipient, -1, SQLITE_STATIC);
	*msg_count = 0;
	*total_size = 0;

	while (sqlite3_step(stmt) == SQLITE_ROW) {
		int email_id = sqlite3_column_int(stmt, 0);
		int size = sqlite3_column_type(stmt, 1) != SQLITE_NULL ? sqlite3_column_int(stmt, 1) : 0;

		if (list_contains(deleted_list, email_id)) {
			printf("email_id %d is queued to be deleted, skipping.\n", email_id);
			continue;
		}
		(*msg_count)++;
		*total_size += (size_t) size;
	}
	return true;
}

static bool
append_email_line(int email_id, int email_size, char **output,
		  size_t *output_len, size_t *output_cap)
{
	char line[64];
	int len = snprintf(line, sizeof(line), "%d %d\r\n", email_id, email_size);

	if (*output_len + len + 1 > *output_cap) {
		*output_cap *= 2;
		char *new_output = realloc(*output, *output_cap);
		if (!new_output)
			return false;
		*output = new_output;
	}
	strcat(*output + *output_len, line);
	*output_len += len;
	return true;
}

bool db_list_all_emails(struct database *db, const char *username,
			struct linked_list *email_delete_list, char **email_out)
{
	char *output = NULL;
	size_t output_len = 0, output_cap = LIST_EMAIL_INITAIL_BUF_SIZE;
	*email_out = NULL;
	
	output = malloc(output_cap);
	if (!output)
		return false;
	output[0] = '\0';

	db_reset_stmt(db->list_emails_stmt);
	sqlite3_bind_text(db->list_emails_stmt, 1, username, -1, SQLITE_STATIC);
	
	while (sqlite3_step(db->list_emails_stmt) == SQLITE_ROW) {
		int email_id = sqlite3_column_int(db->list_emails_stmt, 0);
		int email_size = sqlite3_column_int(db->list_emails_stmt, 1);

		if (list_contains(email_delete_list, email_id))
			continue;
			
		if (!append_email_line(email_id, email_size, &output,
				       &output_len, &output_cap)) {
			free(output);
			return false;
		}
	}
	
	*email_out = output;
	return true;
}

bool db_retrieve_email(struct database *db, int email_id, 
		       struct linked_list *email_delete_list, char **email_out)
{
	const unsigned char *email;

	if (list_contains(email_delete_list, email_id)) {
		printf("email_id %d is queued up to be deleted\n", email_id);
		return false;
	}
	db_reset_stmt(db->retrieve_email_stmt);
	sqlite3_bind_int(db->retrieve_email_stmt, 1, email_id);
	
	if (sqlite3_step(db->retrieve_email_stmt) != SQLITE_ROW) {
		printf("sqlite3_step() fail: '%s'\n", sqlite3_errmsg(db->db));
		return false;
	}
	email = sqlite3_column_text(db->retrieve_email_stmt, 0);
	if (!email) {
		printf("sqlite3_column_text() fail: '%s'\n", sqlite3_errmsg(db->db));
		return false;
	}
	*email_out = strdup((const char *)email);
	return true;
}

void db_close(struct database *db)
{
	if (!db)
		return;
	sqlite3_finalize(db->username_exists_stmt);
	sqlite3_finalize(db->user_create_stmt);
	sqlite3_finalize(db->password_matches_stmt);
	sqlite3_finalize(db->store_email_stmt);
	sqlite3_finalize(db->delete_email_stmt);
	sqlite3_finalize(db->mailbox_stats_stmt);
	sqlite3_finalize(db->list_emails_stmt);
	sqlite3_finalize(db->retrieve_email_stmt);
	sqlite3_close(db->db);
	free(db);
}