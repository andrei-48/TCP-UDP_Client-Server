#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>
#include <netinet/tcp.h> 
#include <unordered_map>
#include <string>
#include <unordered_set>
#include <cmath>
 
#include "common.h"
#include "helpers.h"

using namespace std;

/**
 * @brief Handles a new request for a connection via the tcp socket of the server
 * can either accept the connection if it is valid or deny it if a user with the
 * same id is already connected
 * 
 * @param tcp_sock The socket where the server listens for requests
 * @param poll_fds The vector with all pollfds needed by the server
 * @param clients_by_fd A map linking a client via their socket
 * @param clients_by_id A map linking a client via their id
 */
void handle_new_tcp_connection(int tcp_sock,
	vector<struct pollfd> &poll_fds,
	unordered_map<int, client_t> &clients_by_fd,
	unordered_map<string, client_t> &clients_by_id) {

	// temporarily accept a new connection
	struct sockaddr_in cli_addr;
	socklen_t cli_len = sizeof(cli_addr);
	const int newsockfd = accept(tcp_sock, (struct sockaddr *)&cli_addr, &cli_len);
	DIE(newsockfd < 0, "accept");

	// create a new client profile
	client_t new_client;
	new_client.sockfd = newsockfd;
	new_client.addr = cli_addr;

	// receive the length of the user's id
	uint8_t len;
	int rc = recv_all(newsockfd, &len, sizeof(len));
	DIE(rc < 0, "recv id length");

	// receive the user's id of len bytes
	rc = recv_all(newsockfd, new_client.id, len);
	DIE(rc < 0, "recv id");
	new_client.id[len] = '\0';

	// check if a user with that id is already connected
	if (clients_by_id.find(new_client.id) != clients_by_id.end()) {
		printf("Client %s already connected.\n", new_client.id);

		// close the new client's socket beacuse the id exists already
		close(newsockfd);
		return;
	}

	// if the connection request is valid add the new user to the servers databases
	clients_by_fd[newsockfd] = new_client;
	clients_by_id[new_client.id] = new_client;

	struct pollfd newpfd;
	newpfd.events = POLLIN;
	newpfd.fd = newsockfd;
	poll_fds.push_back(newpfd);

	printf("New client %s connected from %s:%d\n", new_client.id,
		   inet_ntoa(cli_addr.sin_addr), ntohs(cli_addr.sin_port));
}

/**
 * @brief After receiving a tcp_msg packet from a client process it accordingly
 * 
 * @param sockfd The socket of the client
 * @param msg The packet with the required data
 * @param clients_by_fd A map linking a client via their socket 
 * @param clients_by_id A map linking a client via their id
 * @param subscriptions A database mapping each id with their subscribed topics
 */
void handle_tcp_msg(int sockfd, struct tcp_msg msg,
	unordered_map<int, client_t> &clients_by_fd,
	unordered_map<string, client_t> &clients_by_id,
	unordered_map<string, unordered_set<string>> &subscriptions) {

	// get the client via their socket
	client_t client = clients_by_fd[sockfd];

	// build a reponse to send to the client
	struct server_response sv_resp;
	memset(&sv_resp, 0, sizeof(struct server_response));

	switch (msg.op_code) {
		case OP_SUBSCRIBE: {
			// take the topic from the message and add it to the users subscriptions
			char sub_topic[TOPIC_LEN + 1];
			memcpy(sub_topic, msg.topic, TOPIC_LEN);
			sub_topic[TOPIC_LEN] = '\0';

			subscriptions[client.id].insert(sub_topic);
			sprintf(sv_resp.response, "Subscribed to topic %s", sub_topic);
			break;
		}

		case OP_UNSUBSCRIBE: {
			// take the topic from the message and remove it from the users subscriptions
			char unsub_topic[TOPIC_LEN + 1];
			memcpy(unsub_topic, msg.topic, TOPIC_LEN);
			unsub_topic[TOPIC_LEN] = '\0';

			subscriptions[client.id].erase(unsub_topic);
			sprintf(sv_resp.response, "Unsubscribed from topic %s", unsub_topic);
			break;
		}

		default: {
			fprintf(stderr, "Unknown op_code %d from client %s\n", msg.op_code, client.id);
			break;
		}
	}
	sv_resp.len = 2 + strlen(sv_resp.response);

	// send the response back to the client
	int rc = send_all(client.sockfd, &sv_resp, sv_resp.len);
	DIE(rc < 0, "send response");
}

/**
 * @brief Handle a message related to a topic and deliver it to all its
 * subscribers
 * 
 * @param msg The data received from the udp socket
 * @param cli_addr The data about the senders address
 * @param subscriptions A database mapping each id with their subscribed topics
 * @param clients_by_id A map linking a client via their id
 */
void handle_udp_msg(struct udp_msg msg, struct sockaddr_in cli_addr, 
					unordered_map<string, unordered_set<string>>& subscriptions,
					unordered_map<string, client_t>& clients_by_id) {

	// create an auxiliary response before converting it to a string (char*)
	struct tcp_response resp;
	memset(&resp, 0, sizeof(struct tcp_response));

	// extract dat from the received message: ip address, port, topic, type
	strncpy(resp.ip, inet_ntoa(cli_addr.sin_addr), INET_ADDRSTRLEN - 1);
	resp.port = ntohs(cli_addr.sin_port);
	strncpy(resp.topic, msg.topic, TOPIC_LEN);
	resp.topic[TOPIC_LEN] = '\0';
	resp.data_type = msg.type;

	// get the value of the message based on the type
	switch(msg.type) {
		case INT: {
			uint8_t sign = msg.content[0];
			uint32_t val;
			memcpy(&val, msg.content + 1, sizeof(uint32_t));
			val = ntohl(val);
			if (sign) {
				val *= -1;
			}
			sprintf(resp.value, "%d", val);
			break;
		}

		case SHORT_REAL: {
			uint16_t val;
			memcpy(&val, msg.content, sizeof(uint16_t));
			double number = ntohs(val) / 100.0;
			sprintf(resp.value, "%.2f", number);
			break;
		}

		case FLOAT: {
			uint8_t sign = msg.content[0];
			uint32_t val;
			memcpy(&val, msg.content + 1, sizeof(uint32_t));
			uint8_t exp = msg.content[5];
			double number = ntohl(val) / pow(10, exp);
			if (sign) {
				number *= -1;
			}
			sprintf(resp.value, "%.*f", exp, number);
			break;
		}

		case STRING: {
			strncpy(resp.value, msg.content, VALUE_LEN);
			resp.value[VALUE_LEN] = '\0';
			break;
		}
	}

	// using the aux struct create a message to send to the client
	struct server_response sv_resp;

	sprintf(sv_resp.response, "%s:%d - %s - %s - %s",
			resp.ip, resp.port, resp.topic,
			(msg.type == INT ? "INT" :
			 msg.type == SHORT_REAL ? "SHORT_REAL" :
			 msg.type == FLOAT ? "FLOAT" :
			 msg.type == STRING ? "STRING" : "UNKNOWN"), resp.value);
	sv_resp.len = strlen(sv_resp.response) + 2;

	// check who to send the message to
	for (auto& client : subscriptions) {
		// if the current client is directly subscribed to the topic
		if (client.second.find(msg.topic) != client.second.end()) {
			auto it = clients_by_id.find(client.first);
			if (it != clients_by_id.end()) {
				int clientfd = it->second.sockfd;

				// send them the response
				int rc = send_all(clientfd, &sv_resp, sv_resp.len);
				DIE(rc < 0, "send udp msg");
			}

		// try and look for a wildcard pattern that matches the topic
		} else {
			for (const auto& pattern : client.second) {
				if (match_topic(pattern.c_str(), msg.topic)) {
					auto it = clients_by_id.find(client.first);
					if (it != clients_by_id.end()) {
						int clientfd = it->second.sockfd;

						// send them the response
						int rc = send_all(clientfd, &sv_resp, sv_resp.len);
						DIE(rc < 0, "send udp msg (wildcard)");
					}
					break;
				}
			}
		}
	}
}

void run_server(int tcp_sock, int udp_sock) {
	vector<struct pollfd> poll_fds;
	unordered_map<int, client_t> clients_by_fd;
	unordered_map<string, client_t> clients_by_id;
	unordered_map<string, unordered_set<string>> subscriptions;

	int rc;

	// set the tcp sock for listening
	rc = listen(tcp_sock, SOMAXCONN);
	DIE(rc < 0, "listen");

	// add the relevant fd's to the poll vector
	// tcp for clients
	struct pollfd tcp_pfd;
	tcp_pfd.fd = tcp_sock;
	tcp_pfd.events = POLLIN;
	poll_fds.push_back(tcp_pfd);

	// udp for topic announcements
	struct pollfd udp_pfd;
	udp_pfd.fd = udp_sock;
	udp_pfd.events = POLLIN;
	poll_fds.push_back(udp_pfd);

	// stdin for exit command
	struct pollfd stdin_pfd;
	stdin_pfd.fd = STDIN_FILENO;
	stdin_pfd.events = POLLIN;
	poll_fds.push_back(stdin_pfd);

	while (1) {
		poll(&poll_fds[0], poll_fds.size(), -1);

		for (long unsigned i = 0; i < poll_fds.size(); i++) {
			if (poll_fds[i].revents & POLLIN) {
				// check if someone wants to connect to the server
				if (poll_fds[i].fd == tcp_sock) {
					handle_new_tcp_connection(tcp_sock, poll_fds, clients_by_fd, clients_by_id);

				// check if the server got any input from stdin
				} else if (poll_fds[i].fd == STDIN_FILENO) {
					char line[20];
					fgets(line, sizeof(line), stdin);
					if (!strncmp(line, "exit", 4)) {
						for (auto& pfd : poll_fds) {
							close(pfd.fd);
						}
						return;
					} else {
						printf("Unknown command.\n");
					}

				// check if we got a message about a topic
				} else if (poll_fds[i].fd == udp_sock) {
					struct udp_msg msg;
					memset(&msg, 0, sizeof(msg));
					struct sockaddr_in cli_addr;
					socklen_t cli_len = sizeof(cli_addr);

					// receive the packet from the udp socket
					int rc = recvfrom(udp_sock, &msg, sizeof(msg), 0,
				  			(struct sockaddr*)&cli_addr, &cli_len);
					DIE(rc < 0, "recvfrom");

					handle_udp_msg(msg, cli_addr, subscriptions, clients_by_id);

				// check if a tcp client wants to do something
				} else {
					// receive the header of the tcp packet pack_len and op_code
					struct tcp_msg msg;
					memset(&msg, 0, sizeof(struct tcp_msg));

					rc = recv_all(poll_fds[i].fd, &msg, 2);
					DIE(rc < 0, "recv header");

					// receive the rest of the payload
					rc = recv_all(poll_fds[i].fd, msg.topic, msg.pack_len - 2);
					DIE(rc < 0, "recv topic");

					// check if the connection closed or if the client wants to exit
					if (rc == 0 || (msg.op_code == OP_EXIT)) {
						client_t client = clients_by_fd[poll_fds[i].fd];
						printf("Client %s disconnected.\n", client.id);
						close(client.sockfd);
						poll_fds.erase(poll_fds.begin() + i);
						clients_by_fd.erase(client.sockfd);
						clients_by_id.erase(client.id);
						continue;
					}

					// handle any subscription request
					handle_tcp_msg(poll_fds[i].fd, msg, clients_by_fd, clients_by_id ,subscriptions);
				}
			}
		}
	}
}

int main(int argc, char *argv[]) {
	setvbuf(stdout, NULL, _IONBF, BUFSIZ);

	if (argc != 2) {
		printf("\n Usage: %s <port>\n", argv[0]);
		return 1;
	}

	uint16_t port;
	int rc = sscanf(argv[1], "%hu", &port);
	DIE(rc != 1, "Given port is invalid");

	// create tcp socket for clients to connect to
	const int tcp_sock = socket(AF_INET, SOCK_STREAM, 0);
	DIE(tcp_sock < 0, "tcp socket");

	// create udp socket to receive data about topics
	int udp_sock = socket(AF_INET, SOCK_DGRAM, 0);
	DIE(udp_sock < 0, "udp socket");

	struct sockaddr_in serv_addr;
	socklen_t socket_len = sizeof(struct sockaddr_in);

	const int enable = 1;
	if (setsockopt(tcp_sock, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int)) < 0)
		perror("setsockopt(SO_REUSEADDR) failed at tcp sock");
	if (setsockopt(udp_sock, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int)) < 0)
		perror("setsockopt(SO_REUSEADDR) failed at udp sock");

	// disable Nagle's algortihm
	const int no_delay = 1;
	if (setsockopt(tcp_sock, IPPROTO_TCP, TCP_NODELAY, &no_delay, sizeof(int)) < 0)
		perror("setsockopt(TCP_NODELAY) failed");


	memset(&serv_addr, 0, socket_len);
	serv_addr.sin_family = AF_INET;
	serv_addr.sin_port = htons(port);
	serv_addr.sin_addr.s_addr = INADDR_ANY;

	// bind both the tcp and the udp sockets to the server's address
	rc = bind(tcp_sock, (const struct sockaddr *)&serv_addr, sizeof(serv_addr));
	DIE(rc < 0, "bind tcp");

	rc = bind(udp_sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr));
	DIE(rc < 0, "bind udp");

	run_server(tcp_sock, udp_sock);

	close(tcp_sock);
	close(udp_sock);

	return 0;
}
