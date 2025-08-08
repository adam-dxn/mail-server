#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <time.h>
#include <sys/time.h>
#include <common.h>
#include <smtp_state_machine.h>

static int respond_client(const int client, const char *msg)
{
	if (write(client, msg, strlen(msg)) < 0) {
		printf("write() error: '%s'\n", strerror(errno));
		return -1;
	}
	printf("sent: %s", msg);
	return 0;
}

static int
smtp_session_begin(const int client_fd)
{
	char client_buf[2048];
	enum smtp_state current_state = SMTP_STATE_INITIAL;
	int ret = 1;
	struct smtp_session *session = smtp_session_create(DB_PATH);

	if (!session)
		return -1;

	/* SMTP session loop. Process commands and email data from the client. */
	while (1) {
		struct smtp_sm_result sm_result;
		ssize_t len;

		len = read(client_fd, client_buf, sizeof(client_buf) - 1);
		if (len < 0) {
			/* Recoverable errors, try reading again. */
			if (errno == EAGAIN || errno == EINTR || errno == EWOULDBLOCK)
				continue;
			printf("read() errno %d, '%s'\n", errno, strerror(errno));
			ret = -1;
			break;
		} else if (len == 0) {
			printf("Client closed the connection\n");
			ret = 0;
			break;
		}
		client_buf[len] = '\0';
		printf("Client request read, %zu bytes\n", len);

		sm_result = smtp_session_process_input(client_buf, current_state, session);
		current_state = sm_result.new_state;
		if (!smtp_session_is_recieving_data(current_state))
			respond_client(client_fd, smtp_response_to_str(sm_result.response));
		if (sm_result.response == SMTP_RESP_BYE_221) {
			printf("Client has QUIT the session\n");
			ret = 0;
			break;
		}
		if (smtp_session_should_resize(sm_result.response))
			smtp_session_data_resize(&session->data, SMTP_DATA_INITIAL_BUF_LEN);
	}
	smtp_session_free(session);
	return ret;
}

int smtp_server_start()
{
	int server_fd, opt = 1;
	struct sockaddr_in addr = {
		.sin_family = AF_INET,
		.sin_port = htons(SMTP_PORT),
		.sin_addr.s_addr = INADDR_ANY
	};
	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
		printf("setsockopt() fail: '%s'\n", strerror(errno));
		close(server_fd);
		return 0;
	}
	bind(server_fd, (struct sockaddr*)&addr, sizeof(addr));
	listen(server_fd, 5);
	printf("Ready on port %d\n", SMTP_PORT);

	smtp_state_machine_table_init();
	while (1) {
		int client_fd = accept(server_fd, NULL, NULL);
		if (!client_fd) {
			printf("accept() error: '%s'\n", strerror(errno));
			break;
		}
		if (respond_client(client_fd, "220 " SMTP_DOMAIN "\r\n") == -1) {
			close(client_fd);
			continue;
		}
		if (!smtp_session_begin(client_fd)) {
			printf("Shutting down connection with client.\n");
			close(client_fd);
			continue;
		}
		close(client_fd);
	}
	close(server_fd);
	return 0;
}