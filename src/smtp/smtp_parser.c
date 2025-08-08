#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <sys/time.h>
#include <smtp_parser.h>

enum smtp_cmd
smtp_parse_cmd(const char *client_buf)
{
	if (!client_buf)
		return SMTP_CMD_MAX;
	if (!strncasecmp(client_buf, "RSET", strlen("RSET")))
		return SMTP_CMD_RSET;
	if (!strncasecmp(client_buf, "NOOP", strlen("NOOP")))
		return SMTP_CMD_NOOP;
	if (!strncasecmp(client_buf, "QUIT", strlen("QUIT")))
		return SMTP_CMD_QUIT;
	if (!strncasecmp(client_buf, "HELO", strlen("HELO"))
	    || !strncasecmp(client_buf, "EHLO", strlen("EHLO"))) {
		return SMTP_CMD_HELO;
	} if (!strncasecmp(client_buf, "MAIL FROM", strlen("MAIL FROM")))
		return SMTP_CMD_MAIL_FROM;
	if (!strncasecmp(client_buf, "RCPT TO", strlen("RCPT TO")))
		return SMTP_CMD_RCPT_TO;
	if (!strncasecmp(client_buf, "DATA", strlen("DATA")))
		return SMTP_CMD_DATA;
	return SMTP_CMD_MAX;
}

/*
 * Populate buf with the current date. Follow RFC 5322 section 3.3, AKA
 * the format: "Day-of-week, DD Month YYYY HH:MM:SS ±ZZzz"
 */
static void smtp_date(char *buf, const size_t buf_size)
{
	const char *days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
	const char *months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
				"Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	time_t now = time(NULL);
	struct tm tm = *gmtime(&now);

	snprintf(buf, buf_size, "%s, %02d %s %04d %02d:%02d:%02d +0000",
		days[tm.tm_wday], tm.tm_mday, months[tm.tm_mon],
		tm.tm_year + 1900, tm.tm_hour, tm.tm_min, tm.tm_sec);
}

/*
 * Populate msgid_buf with the message-id according to RFC 5322 section
 * 3.6.4. To generate random message-ids, use the time of the day appended
 * with a random number:
 * 
 * <(current time in seconds)(current time in microseconds).(random number) @ SMTP_DOMAIN>
 */
static void smtp_message_id(char *msgid_buf, const size_t buf_size)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	snprintf(msgid_buf, buf_size, "<%lx%06lx.%x@%s>",
		 (long)tv.tv_sec, (long)tv.tv_usec,
		 rand() % 0xFFFF, SMTP_DOMAIN);
}

/*
 * Create the full email with proper headers to be stored
 * in the database. Prepend session->data with headers collected
 * throughout previous states.
 * 
 * Note: All buffers up to this point have been null-terminated.
 */
static enum smtp_response
smtp_create_full_email(struct smtp_session *session)
{
	char headers[2048];
	char *realloc_buf;
	size_t body_len, total_len;
	int header_len;
	
	smtp_date(session->date, sizeof(session->date));
	smtp_message_id(session->msg_id, sizeof(session->msg_id));
	header_len = snprintf(headers, sizeof(headers),
			      "From: %s\r\n"
			      "To: %s\r\n"
			      "Date: %s\r\n"
			      "Message-ID: %s\r\n"
			      "\r\n",
			      session->from, session->rcpt_to,
			      session->date, session->msg_id);
	if (header_len <= 0 || (size_t) header_len >= sizeof(headers))
	    return SMTP_RESP_INTERNAL_ERR_451;
    
	body_len = strlen(session->data);
	total_len = header_len + body_len;
    
	realloc_buf = realloc(session->data, total_len + 1);
	if (!realloc_buf)
	    return SMTP_RESP_INTERNAL_ERR_451;
    
	memmove(realloc_buf + header_len, realloc_buf, body_len + 1);
	memcpy(realloc_buf, headers, header_len);
	realloc_buf[total_len] = '\0';
	session->data = realloc_buf;
	
	return SMTP_RESP_OK_250;
}

/*
 * Append buf to session->data. If the CRLF . CRLF is at the end
 * of buf, then the client has finished sending us data. We
 * can prepend headers and store the email in the database.
 * On completion, SMTP_RESP_OK_250 will be returned.
 * 
 * Otherwise we will need to keep reading, return RESP_NONE to
 * indicate to the caller that we need to read more data.
 */
enum smtp_response
smtp_parse_data(struct smtp_session *session, const char *buf)
{
	char *new_buf;
	enum smtp_response resp;
	size_t buf_len, old_len, append_len;

	buf_len = strlen(buf);
	old_len = session->data ? strlen(session->data) : 0;
	append_len = old_len + buf_len;

	if (append_len > MAX_DATA) {
		resp = SMTP_RESP_MALFORMED_REQ_500;
		goto fail;
	}
	new_buf = realloc(session->data, append_len + 1);
	if (!new_buf) {
		resp = SMTP_RESP_INTERNAL_ERR_451;
		goto fail;
	}
	session->data = new_buf;
	memcpy(session->data + old_len, buf, buf_len);
	session->data[append_len] = '\0';

	size_t len = strlen(session->data);
	if ((len >= 5 && strcmp(session->data + len - 5, "\r\n.\r\n") == 0)
	    || (len >= 3 && strcmp(session->data + len - 3, "\n.\n") == 0)) {
		return smtp_create_full_email(session);
	} else {
		resp = RESP_NONE;
	}
fail:
	return resp;
}

/*
 * dest: The destination buffer to be populated. Either the "from"
 * 	 or "To" email address in the form: example@gmail.com. Will
 * 	 be null-terminated. Email addresses must live between the
 *       angle brackets < and >.
 * 
 * dest_len: Length of the destintation buffer.
 * 
 * buf: Points to the start of the MAIL FROM/TO: xxx information to
 *      be parsed.
 * 
 * Returns: The client message. Either "250 xxx" on success or a
 * 	    500 error code on failure.
 */
enum smtp_response
smtp_parse_email_address(char *dest, size_t dest_len, const char *buf)
{
	const char *start, *end;
	enum smtp_response resp;
	size_t mail_address_len;

	start = strchr(buf, '<');
	end = strchr(buf, '>');

	if (!start || !end || start > end) {
		resp = SMTP_RESP_MALFORMED_REQ_500;
		goto fail;
	}
	mail_address_len = end - start - 1;
	if (mail_address_len >= dest_len) {
		resp = SMTP_RESP_EMAIL_TOO_LARGE_500;
		goto fail;
	}
	strncpy(dest, start + 1, mail_address_len);
	dest[mail_address_len] = '\0';
	resp = SMTP_RESP_OK_250;
fail:
	return resp;
}
