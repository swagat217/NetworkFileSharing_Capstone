#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <openssl/sha.h>

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

bool send_all(int sock, const void* data, size_t len) {
    const char* ptr = (const char*)data;
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(sock, ptr + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

bool recv_all(int sock, void* buffer, size_t len) {
    char* ptr = (char*)buffer;
    size_t recvd = 0;
    while (recvd < len) {
        ssize_t n = recv(sock, ptr + recvd, len - recvd, 0);
        if (n <= 0) return false;
        recvd += n;
    }
    return true;
}

bool recv_line(int sock, std::string &out) {
    out.clear();
    char c;
    while (true) {
        ssize_t n = recv(sock, &c, 1, 0);
        if (n <= 0) return false;
        if (c == '\n') break;
        out.push_back(c);
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: ./client <server_ip> <server_port>\n";
        return 1;
    }
    std::string server_ip = argv[1];
    int port = atoi(argv[2]);

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket"); return 1; }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, server_ip.c_str(), &addr.sin_addr) <= 0) { perror("inet_pton"); return 1; }

    if (connect(sock, (sockaddr*)&addr, sizeof(addr)) < 0) { perror("connect"); return 1; }

    std::cout << "[*] Connected to server " << server_ip << ":" << port << "\n";

    std::string input;
    while (true) {
        std::cout << "cmd> ";
        if (!std::getline(std::cin, input)) break;
        if (input.empty()) continue;

        std::istringstream iss(input);
        std::string op;
        iss >> op;

        if (op == "LOGIN") {
            std::string rest = input + "\n";
            send_all(sock, rest.c_str(), rest.size());
            std::string resp;
            if (!recv_line(sock, resp)) { std::cerr << "Disconnected\n"; break; }
            std::cout << "< " << resp << "\n";
        } else if (op == "UPLOAD") {
            std::string filename;
            iss >> filename;
            if (filename.empty()) { std::cerr << "Usage: UPLOAD <filename>\n"; continue; }

            std::ifstream ifs(filename, std::ios::binary);
            if (!ifs) { std::cerr << "Cannot open file\n"; continue; }
            ifs.seekg(0, std::ios::end);
            size_t fsize = (size_t)ifs.tellg();
            ifs.seekg(0, std::ios::beg);

            std::ostringstream hdr;
            hdr << "UPLOAD " << filename << " " << fsize << "\n";
            std::string hdrs = hdr.str();
            send_all(sock, hdrs.c_str(), hdrs.size());

            std::string resp;
            if (!recv_line(sock, resp)) { std::cerr << "Disconnected\n"; break; }
            if (resp != "READY") { std::cerr << "< " << resp << "\n"; continue; }

            const size_t bufsize = 1<<16;
            std::vector<char> buf(bufsize);
            size_t sent = 0;
            while (ifs) {
                ifs.read(buf.data(), bufsize);
                std::streamsize s = ifs.gcount();
                if (s>0) {
                    if (!send_all(sock, buf.data(), s)) { std::cerr << "Send error\n"; break; }
                    sent += s;
                    std::cout << "\rSent " << sent << " / " << fsize << " bytes" << std::flush;
                }
            }
            std::cout << "\n";
            if (!recv_line(sock, resp)) { std::cerr << "Disconnected\n"; break; }
            std::cout << "< " << resp << "\n";

        } else if (op == "DOWNLOAD") {
            std::string filename;
            iss >> filename;
            if (filename.empty()) { std::cerr << "Usage: DOWNLOAD <filename>\n"; continue; }
            std::ostringstream hdr;
            hdr << "DOWNLOAD " << filename << "\n";
            std::string hdrs = hdr.str();
            send_all(sock, hdrs.c_str(), hdrs.size());

            std::string resp;
            if (!recv_line(sock, resp)) { std::cerr << "Disconnected\n"; break; }
            std::istringstream riss(resp);
            std::string token;
            riss >> token;
            if (token != "SIZE") { std::cout << "< " << resp << "\n"; continue; }
            size_t size;
            riss >> size;
            send_all(sock, std::string("READY\n").c_str(), 6);

            std::ofstream ofs(filename, std::ios::binary);
            if (!ofs) { std::cerr << "Cannot write file\n"; continue; }
            const size_t bufsize = 1<<16;
            std::vector<char> buf(bufsize);
            size_t remaining = size;
            while (remaining) {
                size_t toread = std::min(bufsize, remaining);
                if (!recv_all(sock, buf.data(), toread)) { std::cerr << "Recv error\n"; break; }
                ofs.write(buf.data(), toread);
                remaining -= toread;
                std::cout << "\rReceived " << (size-remaining) << " / " << size << " bytes" << std::flush;
            }
            std::cout << "\n";
            ofs.close();
            if (!recv_line(sock, resp)) { std::cerr << "Disconnected\n"; break; }
            std::cout << "< " << resp << "\n";

        } else if (op == "LIST") {
            send_all(sock, std::string("LIST\n").c_str(), 5);
            std::string line;
            while (true) {
                if (!recv_line(sock, line)) { std::cerr << "Disconnected\n"; break; }
                if (line == "END") break;
                std::cout << line << "\n";
            }
        } else if (op == "QUIT") {
            send_all(sock, std::string("QUIT\n").c_str(), 5);
            break;
        } else {
            std::cout << "Unknown command. Use: LOGIN, UPLOAD, DOWNLOAD, LIST, QUIT\n";
        }
    }

    close(sock);
    return 0;
}