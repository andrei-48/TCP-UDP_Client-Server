#ifndef __COMMON_H__
#define __COMMON_H__

#include <stddef.h>
#include <stdint.h>
#include <netinet/in.h>

#define TOPIC_LEN 50
#define VALUE_LEN 1500
#define ID_LEN 20
#define MAX_RESP_LEN 1600

struct client_t {
	char id[ID_LEN];
	int sockfd;
	struct sockaddr_in addr;
};

enum msg_type {
	INT,
	SHORT_REAL,
	FLOAT,
	STRING
};

struct __attribute__((packed)) udp_msg {
	char topic[TOPIC_LEN];
	uint8_t type;
	char content[VALUE_LEN];
};

enum OP_CODES {
	OP_SUBSCRIBE = 1,
	OP_UNSUBSCRIBE = 2,
	OP_EXIT = 3
};

struct __attribute__((packed)) tcp_msg {
	uint8_t pack_len;
	uint8_t op_code;
	char topic[TOPIC_LEN + 1];
};

struct __attribute__((packed)) tcp_response {
	char ip[INET_ADDRSTRLEN];
	uint16_t port;
	char topic[TOPIC_LEN + 1];
	uint8_t data_type;
	char value[VALUE_LEN + 1];
};

struct __attribute__((packed)) server_response {
	uint16_t len;
	char response[MAX_RESP_LEN];
};

int send_all(int sockfd, void *buff, size_t len);
int recv_all(int sockfd, void *buff, size_t len);
bool match_topic(const char *pattern, const char *topic);

#endif
