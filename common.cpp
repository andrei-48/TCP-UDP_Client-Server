#include "common.h"

#include <sys/socket.h>
#include <sys/types.h>
#include <vector>
#include <string.h>

using namespace std;

/**
 * @brief Receive exactly len bytes from the socket
 * 
 * @param sockfd The socket used to receive the data
 * @param buffer The buffer where the data is stored
 * @param len The amount of bytes to receive
 * @return int The amount of bytes received
 */
int recv_all(int sockfd, void *buffer, size_t len) {
	size_t bytes_received = 0;
	size_t bytes_remaining = len;
	char *buff = (char *)buffer;

	while (bytes_remaining) {
		ssize_t ret = recv(sockfd, buff + bytes_received, bytes_remaining, 0);
		if (ret <= 0) {
			return ret;
		}
		bytes_received += ret;
		bytes_remaining -= ret;
	}

	return bytes_received;
}

/**
 * @brief Send exactly len bytes to the socket
 * 
 * @param sockfd The socket used to send the data
 * @param buffer The buffer where the data is stored
 * @param len The amount of bytes to send
 * @return int The amount of bytes sent
 */
int send_all(int sockfd, void *buffer, size_t len) {
	size_t bytes_sent = 0;
	size_t bytes_remaining = len;
	char *buff = (char *)buffer;

	while (bytes_remaining) {
		ssize_t ret = send(sockfd, buff + bytes_sent, bytes_remaining, 0);

		if (ret <= 0) {
			return ret;
		}
		bytes_sent += ret;
		bytes_remaining -= ret;
	}

	return bytes_sent;
}

/**
 * @brief Checks if a topic matches the pattern containing wildcards
 * that a users can be subscribed to
 * 
 * @param pattern The pattern that the users is subscribed to
 * @param topic The topic that recevied a message
 * @return true if the topic is a valid match for the pattern
 * @return false otherwise
 */
bool match_topic(const char *pattern, const char *topic) {
	char pat_copy[TOPIC_LEN + 1];
	char top_copy[TOPIC_LEN + 1];

	// copy the inputs to not alter the data
	strncpy(pat_copy, pattern, TOPIC_LEN);
	strncpy(top_copy, topic, TOPIC_LEN);
	pat_copy[TOPIC_LEN] = '\0';
	top_copy[TOPIC_LEN] = '\0';

	// vectors containing the tokens of both the pattern and the topic
	vector<char*> pat_tokens, top_tokens;

	// get all tokens from the pattern and store them
	char *tok = strtok(pat_copy, "/");
	while (tok != NULL) {
		pat_tokens.push_back(tok);
		tok = strtok(NULL, "/");
	}

	// get all tokens from the topic and store them
	tok = strtok(top_copy, "/");
	while (tok != NULL) {
		top_tokens.push_back(tok);
		tok = strtok(NULL, "/");
	}

	// the number of the token in both the pattern and the topic
	long unsigned pat_pos = 0, top_pos = 0;
	while (pat_pos < pat_tokens.size() && top_pos < top_tokens.size()) {
		if (strcmp(pat_tokens[pat_pos], "+") == 0) {
			// if the pattern contians '+' go to the next tokens in both the topic
			// and the pattern
			pat_pos++;
			top_pos++;
		} else if (strcmp(pat_tokens[pat_pos], "*") == 0) {
			// if '*' is the last token then anything left in the topic is a match
			if(pat_pos == pat_tokens.size() - 1) {
				return true;
			}

			// otherwise check until we find a match for the next token topic
			pat_pos++;

			while (top_pos < top_tokens.size()) {
				if (!strcmp(top_tokens[top_pos], pat_tokens[pat_pos])) {
					break;
				} else {
					top_pos++;
				}
			}
		} else {
			if (strcmp(pat_tokens[pat_pos], top_tokens[top_pos]) ) {
				// if the pattern and the topic contain different tokens, then
				// the topic is not a valid match
				return false;
			}
			// otherwise advance both the topic token and the pattern token
			pat_pos++;
			top_pos++;
		}
	}

	// after checking tokens one by one we should reach the end of both vectors
	// (might not be the case when meeting '*' in the pattern)
	return pat_pos == pat_tokens.size() && top_pos == top_tokens.size();
}
