#if !defined(_WIN32) && !defined(__linux__)
#error "Unsupported platform"
#endif

#include <cinttypes>

#include <ostream>
#include <iostream>
#define DEBUG 0
#if DEBUG
std::wostream& _wcout = std::wcout;
#else
std::wostream& _wcout = *new std::wostream(nullptr);
#endif

#include "libs/socket.hpp"
#include "libs/_main.hpp"
#include "libs/filesystem.hpp"
#include "libs/security.hpp"

void process_command(const std::string& command, SOCKET client_socket) {
    if (command == "PING") {
        const char* reply = "PONG\n";
        send(client_socket, reply, strlen(reply), 0);
    } else if (command == "SPACE") {
        const std::string drives_info = wide_to_utf8(fs::GetDrivesFormatted(), true) + "\n";
        send(client_socket, drives_info.c_str(), drives_info.size(), 0);
        _wcout << L"space req" << std::endl;
    } else if (command == "RELOAD") {
        try {
            fs::ReloadDrives();
        } catch (const std::exception& e) {
            std::cerr << "ReloadDrives: " << e.what() << std::endl;
        }
        Security::Initialize();
    } else if (command[0] == 'P') {  // path requests
        std::wstring path;
        std::wstring key;
        bool flip = false;
        for (size_t i = 1; i < command.size(); ++i) {
            if (command[i] == '\r' || command[i] == '\n') continue;
            if (!flip && command[i] == ':') {
                flip = true;
                continue;
            }
            if (flip) key += command[i];
            else path += command[i];
        }
        std::vector<Security::SecureNode> nodes = Security::RequestAccessToContentOfDirectory(path, key);
        if (nodes.empty()) {  // return "{contents:[]}"
            const char* empty_reply = "{\"contents\":[]}\n";
            send(client_socket, empty_reply, strlen(empty_reply), 0);
            return;
        }
        send(client_socket, "{\"contents\":[", strlen("{\"contents\":["), 0);
        for (size_t i = 0; i < nodes.size(); ++i) {
            std::string utf8_reply = wide_to_utf8(nodes[i].ToJson(), true);
            send(client_socket, utf8_reply.c_str(), utf8_reply.size(), 0);
            if (i < nodes.size() - 1) send(client_socket, ",", 1, 0);
        }
        send(client_socket, "]}\n", strlen("]}\n"), 0);
    } else if (command[0] == 'F' && command.size() > 1 && command[1] == 'P') {
        std::wstring subpath;
        for (size_t i = 2; i < command.size(); ++i) {
            if (command[i] == '\r' || command[i] == '\n') continue;
            subpath += command[i];
        }
        std::wstring full_path = fs::FullPathOf(subpath);
        if (full_path.empty()) {
            const char* empty_reply = "\n";
            send(client_socket, empty_reply, strlen(empty_reply), 0);
            return;
        }
        const std::string utf8_reply = wide_to_utf8(full_path, true) + "\n";
        send(client_socket, utf8_reply.c_str(), utf8_reply.size(), 0);
    } else if (command[0] == 'U') {  // tryUpload        ;U<n[2](len)><n[len](size)><string(subpath)>;
        std::wstring subpath;
        uint64_t size = 0;

        size_t i = 1;
        uint32_t len = 0;
        for (int j = 0; j < 2 && i < command.size(); ++j, ++i) {
            len *= 10;
            len += command[i] - '0';
        }

        uint64_t last_size = 0;
        for (int j = 0; j < len && i < command.size(); ++j, ++i) {
            size *= 10;
            size += command[i] - '0';
            if (size < last_size) {  // overflow check
                size = UINT64_MAX;
                break;
            }
            last_size = size;
        }

        // Read the rest as subpath
        for (; i < command.size(); ++i) {
            if (command[i] == '\r' || command[i] == '\n') continue;
            subpath += command[i];
        }

        _wcout << L"TryUpload: " << subpath << L", size: " << size << std::endl;

        std::wstring full_path = fs::TryGetUploadFullPath(subpath, size);
        _wcout << L"Upload path: " << full_path << std::endl;
        if (full_path.empty()) {
            const char* empty_reply = "\n";
            send(client_socket, empty_reply, strlen(empty_reply), 0);
            return;
        }
        const std::string utf8_reply = wide_to_utf8(full_path, true) + "\n";
        send(client_socket, utf8_reply.c_str(), utf8_reply.size(), 0);
    }
    else if (command == "STOP") {
        kill_socket(client_socket);
    }
}

int __main() {
    try {
        fs::ReloadDrives();
    } catch (const std::exception& e) {
        std::cerr << "ReloadDrives: " << e.what() << std::endl;
        return 1;
    }

    Security::Initialize();

    Security::WriteSecurityDetails(Security::ReadSecurityDetails());

    run_server(6969);

    Security::WriteSecurityDetails(Security::UnifiedSecurityDetails);

    return 0;
}