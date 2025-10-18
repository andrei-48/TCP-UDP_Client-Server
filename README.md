# PCOM-homework-2: TCP and UDP Client-Server Application for Message Management

**Marinescu Andrei-Bogdan 325CA**

## Task Description
This project implements a client-server messaging platform using both TCP and UDP communication protocols. It is designed to simulate a publish-subscribe model, where messages are published by UDP clients and selectively received by TCP clients based on their subscriptions.

## Functionalities

The server is the core component of the application and performs the following tasks:

- **Manages Connections:**
  - Accepts multiple simultaneous TCP client connections.
  - Listens for UDP datagrams sent by UDP clients.
  - Uses multiplexing to handle both TCP and UDP communication and listen to STDIN for any inputs (accepts only the `exit` command)

- **Handles Subscriptions:**
  - Maintains a database of which TCP clients are subscribed to which topics.
  - Supports both regular topic subscriptions and wildcard subscriptions (e.g., `+` for single-level and `*` for multi-level matches).

- **Message Routing:**
  - Receives messages from UDP clients.
  - For each received message, identifies all TCP clients subscribed to the corresponding topic and forwards the message to them.

- **Processes Client Commands:**
  - Interprets commands from TCP clients such as:
    - `subscribe <topic>` – subscribes the client to a topic.
    - `unsubscribe <topic>` – removes the client’s subscription.
  - Sends acknowledgment messages back to the client if needed (errors are invalidated in the client).

- **Manages Client State:**
  - Keeps track of each client's subscriptions even after a disconnect.
  - Cleans up resources when a client disconnects.

## Message Structures for TCP/UDP Protocol

The system utilizes efficient message structures over TCP and UDP for communication. The message formats are described below:

### 1. UDP Notification Message (`udp_msg`)

This structure is used when receiving UDP notifications. It contains the topic of the message, the type of notification, and the content of the message.

```cpp
struct __attribute__((packed)) udp_msg {
    char topic[TOPIC_LEN];
    uint8_t type;
    char content[VALUE_LEN];
};
```

### 2. TCP Request Message (`tcp_msg`)

This structure is used when a client sends a request to the server. It contains the length of the packet, the operation code (indicating the type of request), and the topic related to the request.

```cpp
enum OP_CODES {
    OP_SUBSCRIBE = 1,
    OP_UNSUBSCRIBE = 2,
    OP_EXIT = 3
};

struct __attribute__((packed)) tcp_msg {
    uint8_t pack_len;
    uint8_t op_code;
    char topic[TOPIC_LEN + 1];
}
```
### 3. Server Response Message (`server_response`)

This structure is used when the server sends a response back to the client. It contains the length of the response message and the actual response content. The response content can vary based on the client's request subscription confirmation or data related to topics.
```cpp
struct __attribute__((packed)) server_response {
    uint16_t len;
    char response[MAX_RESP_LEN];
};
```
## Workflow

The communication flow between the TCP client and the server is as follows:

1. **TCP Client Connection:**
   - The client establishes a TCP connection with the server.
   - Once connected, the client is able to send requests to subscribe or unsubscribe to different topics.

2. **Sending Requests:**
   - The client constructs a TCP packet, as described in the `tcp_msg` structure.
   - The packet contains:
     - The operation code (`op_code`), which specifies the type of request (subscribe, unsubscribe, etc.).
     - The topic to which the client wants to subscribe or unsubscribe.
   - The constructed packet is sent over the TCP connection to the server.

3. **Server Receives TCP Request:**
   - Upon receiving the TCP packet, the server processes the request.
   - Depending on the operation code (`op_code`), the server updates the subscriptions of that client or disconnects them (if that is the client's request).
   - After processing, the server constructs a `server_response` packet, containing:
     - A message indicating the success of the operation.
     - The length of the response packet (`len`) and the actual response(`response`).
   - The server then sends the response back to the client over the TCP connection.

4. **UDP Notifications:**
   - The server can also receive UDP notifications (`udp_msg`) related to certain topics.
   - When the server receives a UDP notification, it processes the message (extracting the topic and content).
   - The server then constructs a response message for the subscribed clients. This message is built into a `server_response` packet, which is sent back to the clients that are subscribed to the relevant topic.

## Resources:
Lab 7 implementation of server/client communication was used for basic functionalities, such as connecting to a server, accepting connections, setting up sockets (options and binding), and using `poll()` for multiplexing.
