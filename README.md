# Network File Sharing System

## Overview
A lightweight **client–server file sharing system** implemented in **C++** using raw TCP sockets and OpenSSL SHA-256 hashing for file integrity.  
It allows authenticated users to upload, download, and list shared files over a local network.

### Key Features
- ✅ Multi-client concurrent connections (threaded server)
- 🔐 Basic username/password authentication
- 📁 Upload, Download, and List commands
- 🧩 SHA-256 file integrity verification (via OpenSSL)
- 🧹 Filename sanitization (safe storage paths)
- ⚙️ Simple CLI-based client interface

---

## 🧠 Architecture

| Component | Description |
|------------|--------------|
| **Server** | Listens on a TCP port, authenticates clients, handles file transfer and hash verification. |
| **Client** | Connects to server, sends commands (LOGIN, UPLOAD, DOWNLOAD, LIST, QUIT). |
| **Data Store** | All uploaded files are stored in `server/data_store/`. |

---

## 🧰 Tech Stack
- **Language:** C++17  
- **Libraries:** POSIX sockets, pthreads, OpenSSL (SHA-256)  
- **Tools:** GCC / Clang, Make  
- **Platform:** macOS (works on Linux with minor tweaks)

---

## 4. Key Features

| Feature | Description |
|----------|-------------|
| **Authentication** | Users must log in using credentials stored in `users.txt`. |
| **Upload** | Clients can upload files to the server; SHA-256 checksum confirms success. |
| **Download** | Clients can request and download existing files from the server. |
| **List Files** | Displays all available files in the server’s data directory. |
| **Multi-Client Handling** | Server uses threads to serve multiple clients concurrently. |
| **Integrity Verification** | SHA-256 hashing ensures files are transferred without corruption. |
| **Synchronization** | Mutex locks prevent file access conflicts during concurrent uploads. |

---

## 5. Technologies Used

| Component | Technology |
|------------|-------------|
| Language | C++17 |
| OS | Linux / macOS (Terminal / WSL) |
| Networking | TCP Sockets |
| Libraries | `<thread>`, `<mutex>`, `<arpa/inet.h>`, `<openssl/sha.h>` |
| Build Tool | GNU Make |
| Hashing | OpenSSL SHA-256 |



## ⚙️ Project Structure

NetworkFileSharing/
│
├── server/
│ ├── Server.cpp # Server logic
│ ├── Makefile # Build file
│ ├── users.txt # Login credentials
│ └── data_store/ # Stored uploaded files
│
├── client/
│ ├── Client.cpp # Client logic
│ ├── Makefile # Build file
│ └── sample_upload.sh # Automation script (optional)
│
├── README.md # Project documentation
└── demo_instructions.txt # Demo command list


---

## 🧾 Credentials
Default credentials are defined in `server/users.txt`:
alice:password
bob:pass123
You can modify this file to add more users.

## 🧱 Compilation

### Prerequisites
Install dependencies:
```bash
sudo apt update
sudo apt install build-essential libssl-dev -y

# Build Server
cd server
make

# Build Client
cd ../client
make

🧩 Running the Project
1️⃣ Start the Server
cd server
./server 9000

Expected:
[*] Server listening on port 9000

2️⃣ Start the Client

In another terminal:

cd client
./client 127.0.0.1 9000


Expected:

[*] Connected to server 127.0.0.1:9000
cmd>

🧠 Available Commands
Command	Description	Example
LOGIN <username> <password>	Authenticate the user	LOGIN alice password
UPLOAD <filename>	Upload file to server	UPLOAD sample.txt
DOWNLOAD <filename>	Download file from server	DOWNLOAD sample.txt
LIST	Show all stored files	LIST
QUIT	Disconnect from server	QUIT


🧪 Demonstration Example
Client 1:
cmd> LOGIN alice password
< OK
cmd> UPLOAD test.txt
< OK 9b1a0d1c...

Client 2:
cmd> LOGIN bob pass123
< OK
cmd> LIST
test.txt
cmd> DOWNLOAD test.txt
< DONE 9b1a0d1c...

Server Output:
[*] Server listening on port 9000
[+] New client connected: 127.0.0.1
User alice logged in
Received file: test.txt (OK)
SHA256: 9b1a0d1c...
[-] Client disconnected: 127.0.0.1


💡 Concepts Demonstrated

TCP Socket programming

File streaming using byte transfer

Thread-per-client architecture

Synchronization using std::mutex

Data integrity with SHA-256

Error handling and session management



🚀 Future Enhancements

TLS/SSL encryption for secure data transfer

Resumable uploads and download progress tracking

Persistent logging with timestamps

GUI-based frontend (Qt / Flutter)