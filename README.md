# Mail Server in C

This is my mail server implemented from scratch in C, supporting [SMTP](https://datatracker.ietf.org/doc/html/rfc5321) on port `2525` and [POP3](https://www.ietf.org/rfc/rfc1939.txt) on port `1100`.

The server uses a SQLite database to store user credentials and emails. Emails received via SMTP are saved in the database, and users can retrieve their messages via POP3.

## Prerequisites

Have [git](https://git-scm.com/book/en/v2/Getting-Started-Installing-Git), [sqlite3](https://sqlite.org/) and [gcc](https://gcc.gnu.org/install/),  installed on MacOS. Clone this repository, enter the git directory and run `make`.

## How to run the server

After building the mail server, you can start it via the executable:

```
./mailserver
SMTP server ready on port 2525
POP3 server ready on port 1100
```

## Commands

The server supports the following commands:

| [SMTP commands](https://mailtrap.io/blog/smtp-commands-and-responses/)      | [POP3 commands](https://www.suburbancomputer.com/tips_email.htm)  |
|-----------|-------|
| HELO      | USER  |
| MAIL FROM | PASS  |
| RCPT TO   | RETR  |
| DATA      | LIST  |
| RSET      | STAT  |
| QUIT      | DELE  |
| NOOP      | RSET  |
|           | QUIT  |
|           | NOOP  |

## Demo

1) Send an email from `adam` to `eric` via SMTP:

```
nc localhost 2525
220 Adams-SMTP-server.com
HELO 
250 welcome to Adam's SMTP server
MAIL FROM:<adam>
250 OK
RCPT TO:<eric>
250 OK
DATA
Hi eric,

fizzbuzz

ttyl!
.
250 data recieved OK
QUIT
221 Bye
```
2) Retrieve the email from `adam` to `eric` via POP3:
```
> nc localhost 1100
220 Adams-POP3-server.com
USER eric
+OK
PASS password123
+OK
LIST
+OK
8 147
9 138
STAT 
+OK
2 285
RETR 8
+OK
From: adam
To: eric
Date: Fri, 04 Jul 2025 00:44:10 +0000
Message-ID: <686723da010db0.4bc7@Adams-SMTP-server.com>

Hi eric,

fizzbuzz

ttyl
.

```


## Unit tests

The server has unit tests targeting core state machine features implemeted using the [Unity open source library](https://github.com/ThrowTheSwitch/Unity). To build the unit tests:

```
# Navigate to the project directory
cd mailserver

# Build the mailserver
make test
```

Run the executable `./unit_tests` and ensure all tests pass:

```
...
-----------------------
15 Tests 0 Failures 0 Ignored 
OK
```

- These unit tests run on each push and pull request, see `.github/actions/test.yml`

