#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "common.h"
#include "helpers.h"

void run_client(int sockfd) {
	char line[100];
	struct pollfd pfds[2];

	pfds[0].fd = STDIN_FILENO;
	pfds[0].events = POLLIN;

	pfds[1].fd = sockfd;
	pfds[1].events = POLLIN;

	while (1) {
		int rc = poll(pfds, 2, -1);
		DIE(rc < 0, "poll");

		if (pfds[0].revents & POLLIN) {
			fgets(line, sizeof(line), stdin);

			char *cmd = strtok(line, " \n");
			if (!cmd) {
				printf("Please provide a command.\n");
				continue;
			}

			char *topic = strtok(NULL, " \n");

			// create a tcp_msg packet to send to the server
			struct tcp_msg msg;

			if (!strcmp(cmd, "subscribe")) {
				msg.op_code = OP_SUBSCRIBE;
				if (!topic) {
					printf("Please provide a topic to subscribe to.\n");
					continue;
				}
				strncpy(msg.topic, topic, TOPIC_LEN);
				msg.topic[TOPIC_LEN] = '\0';
				msg.pack_len = 2 + strlen(msg.topic) + 1;

			} else if (!strcmp(cmd, "unsubscribe")) {
				msg.op_code = OP_UNSUBSCRIBE;
				if (!topic) {
					printf("Please provide a topic to unsubscribe from.\n");
					continue;
				}
				strncpy(msg.topic, topic, TOPIC_LEN);
				msg.topic[TOPIC_LEN] = '\0';
				msg.pack_len = 2 + strlen(msg.topic) + 1;

			} else if (!strcmp(cmd, "exit")) {
				msg.op_code = OP_EXIT;
			} else {
				printf("Unknown command!\n");
				continue;
			}

			// send the packet 
			rc = send_all(sockfd, &msg, msg.pack_len);
			DIE(rc < 0, "send");

			if (msg.op_code == OP_EXIT) {
				break;
			}
		}

		if (pfds[1].revents & POLLIN) {
			struct server_response sv_rsp;

			memset(&sv_rsp, 0, sizeof(struct server_response));

			// receive the header of the packet (len)
			rc = recv_all(sockfd, &sv_rsp.len, 2);
			DIE(rc < 0, "recv header");

			// receive the payload of the packet
			rc = recv_all(sockfd, sv_rsp.response, sv_rsp.len - 2);
			DIE(rc < 0, "recv payload");
			if (rc == 0){
				break;
			}

			printf("%s\n", sv_rsp.response);
		}
	}
}


int main(int argc, char *argv[]) {
	setvbuf(stdout, NULL, _IONBF, BUFSIZ);

	if (argc != 4) {
		printf("\n Usage: %s .<ID_CLIENT> <IP_SERVER> <PORT_SERVER>\n", argv[0]);
		return 1;
	}

	uint16_t port;
	int rc = sscanf(argv[3], "%hu", &port);
	DIE(rc != 1, "Given port is invalid");

	const int sockfd = socket(AF_INET, SOCK_STREAM, 0);
	DIE(sockfd < 0, "socket");

	struct sockaddr_in serv_addr;
	socklen_t socket_len = sizeof(struct sockaddr_in);

	memset(&serv_addr, 0, socket_len);
	serv_addr.sin_family = AF_INET;
	serv_addr.sin_port = htons(port);
	rc = inet_pton(AF_INET, argv[2], &serv_addr.sin_addr.s_addr);
	DIE(rc <= 0, "inet_pton");

	rc = connect(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr));
	DIE(rc < 0, "connect");

	// send the length of the id to the server
	uint8_t len = strlen(argv[1]);
	rc = send_all(sockfd, &len, sizeof(len));
	DIE(rc < 0, "send id length");

	// send exactly len bytes of the client's id
	rc = send_all(sockfd, argv[1], len);
	DIE(rc < 0, "send id");

	run_client(sockfd);

	close(sockfd);

	return 0;
}
