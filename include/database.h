#pragma once

#include <sqlite3.h>
#include <stdbool.h>
#include <linkedlist.h>
#include <stdlib.h>

struct database {
	sqlite3 *db;
	sqlite3_stmt *username_exists_stmt;
	sqlite3_stmt *user_create_stmt;
	sqlite3_stmt *password_matches_stmt;
	sqlite3_stmt *store_email_stmt;
	sqlite3_stmt *delete_email_stmt;
	sqlite3_stmt *mailbox_stats_stmt;
	sqlite3_stmt *list_emails_stmt;
	sqlite3_stmt *retrieve_email_stmt;
};

struct database *db_init(const char *db_path);
bool db_username_exists(struct database *db, const char *username);
bool db_user_create(struct database *db, const char *username, const char *password);
bool db_store_email(struct database *db, const char *msg_id, const char *from,
		    const char *rcpt_to, const char *data);
bool db_delete_email(struct database *db, const int email_id);
bool db_get_mailbox_stats(struct database *db, const char *recipient,
			  int *msg_count, size_t *total_size,
			  struct linked_list *email_delete_list);
bool db_password_matches(struct database *db, const char *username,
			 const char *password);
bool db_retrieve_email(struct database *db, int email_id, struct linked_list *email_delete_list, char **email_out);
bool db_list_all_emails(struct database *db, const char *username,
			struct linked_list *email_delete_list, char **email_out);
void db_close(struct database *db);

