#include <pop3_server.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <unistd.h>
#include <database.h>

#include <pop3_state_machine.h>
#include <common.h>

static int respond_client(const int client, const char *msg)
{
	if (write(client, msg, strlen(msg)) < 0) {
		printf("write() error: '%s'\n", strerror(errno));
		return -1;
	}
	printf("sent: %s", msg);
	return 0;
}

static struct pop3_sm_result
pop3_session_cmd_process(int client_fd, enum pop3_state current_state,
			 struct pop3_session *session, char *client_buf)
{
	struct pop3_sm_result sm_result;

	/* Run the state machine given the state we're in AND cmd from the client. */
	sm_result = pop3_state_machine_cmd_run(current_state, session, client_buf);

	/* Send the response to the client. */
	respond_client(client_fd, pop3_response_to_str(sm_result.response, session->resp));

	/* Resize the session response pointer. */
	session->resp_size = POP3_RESPONSE_PTR_INITIAL_SIZE;
	pop3_session_resp_reset(&session->resp, session->resp_size);

	return sm_result;
}

static int pop3_session_begin(const int client_fd)
{
	char client_buf[64]; /* Small buffer as we're just accepting commands */
	enum pop3_state current_state;
	int ret = -1;
	struct pop3_session *session = pop3_session_create(DB_PATH);
	if (!session)
		return ret;

	current_state = POP3_STATE_WAIT_USER;
	/*
	 * POP3 session loop. Process commands from the client until they QUIT
	 * (or an unrecoverable error occurs when reading from the client socket).
	 */
	while (1) {
		struct pop3_sm_result sm_result;

		ssize_t len = read(client_fd, client_buf, sizeof(client_buf) - 1);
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
		sm_result = pop3_session_cmd_process(client_fd, current_state, session, client_buf);
		current_state = sm_result.new_state;
		if (sm_result.response == POP3_RESP_BYE_221) {
			printf("Client has QUIT the session\n");
			ret = 0;
			break;
		}
	}
	pop3_session_free(session);
	return ret;
}

int pop3_server_start()
{
	int server_fd, opt = 1;
	struct sockaddr_in addr = {
		.sin_family = AF_INET,
		.sin_port = htons(POP3_PORT),
		.sin_addr.s_addr = INADDR_ANY
	};
	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0) {
		printf("socket() error: '%s'\n", strerror(errno));
		goto socket_fail;
	}
	if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
		printf("setsockopt() fail: '%s'\n", strerror(errno));
		goto set_sock_opt_fail;
	}
	bind(server_fd, (struct sockaddr*)&addr, sizeof(addr));
	listen(server_fd, 5);
	printf("Ready on port %d\n", POP3_PORT);

	pop3_state_machine_table_init();
	while (1) {
		int session_ret, client_fd = accept(server_fd, NULL, NULL);
		if (!client_fd) {
			printf("accept() error: '%s'\n", strerror(errno));
			break;
		}
		if (respond_client(client_fd, "220 " POP3_DOMAIN "\r\n") == -1) {
			close(client_fd);
			continue;
		}
		session_ret = pop3_session_begin(client_fd);
		if (session_ret == 0) {
			printf("POP3 session ended normally (QUIT or connection closed by client)\n");
		} else if (session_ret == -1) {
			printf("POP3 session failed due to an unrecoverable error\n");
		} else {
			printf("POP3 session failed unexpectedly\n");
		}
		close(client_fd);
	}
set_sock_opt_fail:
	close(server_fd);
socket_fail:
	return 0;
}