CFLAGS = -Wall -g -Werror -Wno-error=unused-variable

all: server subscriber

server: server.cpp common.cpp
	g++ $(CFLAGS) -o server server.cpp common.cpp

subscriber: subscriber.cpp common.cpp
	g++ $(CFLAGS) -o subscriber subscriber.cpp common.cpp

clean:
	rm -f server subscriber
