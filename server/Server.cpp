#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <openssl/sha.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;
const std::string STORAGE_DIR = "./data_store";
std::mutex cout_mtx;
std::mutex filelist_mtx;
std::unordered_map<std::string,std::string> users;

void load_users(const std::string& path="users.txt"){
    std::ifstream ifs(path);
    if(!ifs) return;
    std::string line;
    while(std::getline(ifs,line)){
        if(line.empty()) continue;
        auto pos = line.find(':');
        if(pos==std::string::npos) continue;
        std::string u = line.substr(0,pos);
        std::string p = line.substr(pos+1);
        users[u]=p;
    }
}

bool send_all(int sock, const void* data, size_t len){
    const char* ptr = (const char*)data;
    size_t sent = 0;
    while(sent < len){
        ssize_t n = send(sock, ptr + sent, len - sent, 0);
        if(n <= 0) return false;
        sent += n;
    }
    return true;
}

bool recv_all(int sock, void* buffer, size_t len){
    char* ptr = (char*)buffer;
    size_t recvd = 0;
    while(recvd < len){
        ssize_t n = recv(sock, ptr + recvd, len - recvd, 0);
        if(n <= 0) return false;
        recvd += n;
    }
    return true;
}

std::string sha256_of_file(const std::string& path){
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256_CTX sha256;
    SHA256_Init(&sha256);
    std::ifstream ifs(path, std::ios::binary);
    const size_t bufsize = 1<<16;
    std::vector<char> buf(bufsize);
    while(ifs){
        ifs.read(buf.data(), bufsize);
        std::streamsize s = ifs.gcount();
        if(s>0) SHA256_Update(&sha256, buf.data(), s);
    }
    SHA256_Final(hash, &sha256);
    std::ostringstream oss;
    for(int i=0;i<SHA256_DIGEST_LENGTH;i++) oss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
    return oss.str();
}

bool recv_line(int sock, std::string &out){
    out.clear();
    char c;
    while(true){
        ssize_t n = recv(sock, &c, 1, 0);
        if(n <= 0) return false;
        if(c == '\n') break;
        out.push_back(c);
    }
    return true;
}

void handle_client(int client_sock, sockaddr_in client_addr){
    {
        std::lock_guard<std::mutex> lock(cout_mtx);
        std::cout << "[+] New client: " << inet_ntoa(client_addr.sin_addr) << ":" << ntohs(client_addr.sin_port) << std::endl;
    }

    bool authenticated = false;
    std::string username;

    while(true){
        std::string line;
        if(!recv_line(client_sock, line)) break;
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;
        if(cmd == "LOGIN"){
            std::string user, pass;
            iss >> user >> pass;
            if(users.count(user) && users[user] == pass){
                authenticated = true; username = user;
                send_all(client_sock, "OK\n", 3);
            } else {
                send_all(client_sock, "ERR auth_failed\n", 16);
            }
        } else if(!authenticated){
            send_all(client_sock, "ERR not_authenticated\n", 22);
        } else if(cmd == "UPLOAD"){
            std::string filename; size_t filesize;
            iss >> filename >> filesize;
            if(filename.empty() || filesize==0){
                send_all(client_sock, "ERR bad_args\n", 13);
                continue;
            }
            fs::create_directories(STORAGE_DIR);
            std::string safe_name = filename;
            // sanitize separators
            std::replace(safe_name.begin(), safe_name.end(), '/', '_');
            std::replace(safe_name.begin(), safe_name.end(), '\\', '_');
            std::string outpath = STORAGE_DIR + "/" + safe_name;
            send_all(client_sock, "READY\n", 6);
            {
                std::lock_guard<std::mutex> lock(filelist_mtx);
                std::ofstream ofs(outpath, std::ios::binary);
                if(!ofs){ send_all(client_sock, "ERR file_write\n", 15); continue; }
                const size_t bufsize = 1<<16;
                std::vector<char> buf(bufsize);
                size_t remaining = filesize;
                while(remaining){
                    size_t toread = std::min(bufsize, remaining);
                    if(!recv_all(client_sock, buf.data(), toread)){ ofs.close(); fs::remove(outpath); goto CLIENT_DISCONNECT; }
                    ofs.write(buf.data(), toread);
                    remaining -= toread;
                }
                ofs.close();
            }
            std::string sha = sha256_of_file(outpath);
            std::ostringstream oss; oss << "OK " << sha << "\n";
            std::string resp = oss.str();
            send_all(client_sock, resp.c_str(), resp.size());
        } else if(cmd == "DOWNLOAD"){
            std::string filename; iss >> filename;
            std::string safe_name = filename;
            std::replace(safe_name.begin(), safe_name.end(), '/', '_');
            std::replace(safe_name.begin(), safe_name.end(), '\\', '_');
            std::string path = STORAGE_DIR + "/" + safe_name;
            if(!fs::exists(path)){ send_all(client_sock, "ERR no_such_file\n", 17); continue; }
            size_t fsize = fs::file_size(path);
            std::ostringstream header; header << "SIZE " << fsize << "\n";
            send_all(client_sock, header.str().c_str(), header.str().size());
            std::string line2;
            if(!recv_line(client_sock, line2)) break;
            if(line2 != "READY"){ send_all(client_sock, "ERR expected_READY\n", 19); continue; }
            {
                std::lock_guard<std::mutex> lock(filelist_mtx);
                std::ifstream ifs(path, std::ios::binary);
                const size_t bufsize = 1<<16;
                std::vector<char> buf(bufsize);
                while(ifs){
                    ifs.read(buf.data(), bufsize);
                    std::streamsize s = ifs.gcount();
                    if(s>0) if(!send_all(client_sock, buf.data(), s)) goto CLIENT_DISCONNECT;
                }
            }
            std::string sha = sha256_of_file(path);
            std::ostringstream done; done << "DONE " << sha << "\n";
            send_all(client_sock, done.str().c_str(), done.str().size());
        } else if(cmd == "LIST"){
            fs::create_directories(STORAGE_DIR);
            for(auto &p: fs::directory_iterator(STORAGE_DIR)){
                if(p.is_regular_file()){
                    std::string name = p.path().filename().string();
                    std::string lineout = name + "\n";
                    send_all(client_sock, lineout.c_str(), lineout.size());
                }
            }
            send_all(client_sock, "END\n", 4);
        } else if(cmd == "QUIT"){
            break;
        } else {
            send_all(client_sock, "ERR unknown_command\n", 20);
        }
    }

CLIENT_DISCONNECT:
    {
        std::lock_guard<std::mutex> lock(cout_mtx);
        std::cout << "[-] Client disconnected: " << inet_ntoa(client_addr.sin_addr) << std::endl;
    }
    close(client_sock);
}

int main(int argc, char** argv){
    if(argc < 2){ std::cerr << "Usage: ./server <port>\n"; return 1; }
    int port = atoi(argv[1]);
    load_users("users.txt");
    if(users.empty()){ users["alice"]="password"; users["bob"]="pass123"; }
    fs::create_directories(STORAGE_DIR);
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if(server_fd < 0){ perror("socket"); return 1; }
    int opt = 1; setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    sockaddr_in addr; addr.sin_family = AF_INET; addr.sin_addr.s_addr = INADDR_ANY; addr.sin_port = htons(port);
    if(bind(server_fd, (sockaddr*)&addr, sizeof(addr)) < 0){ perror("bind"); return 1; }
    if(listen(server_fd, 16) < 0){ perror("listen"); return 1; }
    {
        std::lock_guard<std::mutex> lock(cout_mtx);
        std::cout << "[*] Server listening on port " << port << std::endl;
    }
    while(true){
        sockaddr_in client_addr; socklen_t client_len = sizeof(client_addr);
        int client_sock = accept(server_fd, (sockaddr*)&client_addr, &client_len);
        if(client_sock < 0){ perror("accept"); continue; }
        std::thread t(handle_client, client_sock, client_addr); t.detach();
    }
    close(server_fd);
    return 0;
}