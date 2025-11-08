OPENSSL_PREFIX=$(shell brew --prefix openssl@3 2>/dev/null || echo /opt/homebrew/opt/openssl@3)

CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -I$(OPENSSL_PREFIX)/include
LDFLAGS = -L$(OPENSSL_PREFIX)/lib -lssl -lcrypto

all: client

client: Client.cpp
	$(CXX) $(CXXFLAGS) Client.cpp -o client $(LDFLAGS)

clean:
	rm -f client
