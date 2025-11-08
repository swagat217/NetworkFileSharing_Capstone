CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall
LDFLAGS = -lssl -lcrypto -pthread

all: server

server: Server.cpp
	$(CXX) $(CXXFLAGS) Server.cpp -o server $(LDFLAGS)

clean:
	rm -f server
