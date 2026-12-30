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

#include <iostream>
#include <string>
#include <cstring>

#ifdef _WIN32
    #include <winsock2.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <unistd.h>
    typedef int SOCKET;
    const SOCKET INVALID_SOCKET = -1;
    const int SOCKET_ERROR = -1;
#endif

void process_command(const std::string& command, SOCKET client_socket);

void run_server(int port) {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif

    SOCKET server_fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY; // Listen on localhost
    address.sin_port = htons(port);       // Port to talk to

    bind(server_fd, (struct sockaddr*)&address, sizeof(address));
    listen(server_fd, 3);

    while (true) {
        socklen_t addrlen = sizeof(address);
        SOCKET client_socket = accept(server_fd, (struct sockaddr*)&address, &addrlen);

        if (client_socket != INVALID_SOCKET) {
            // Keep the connection open and serve commands until the client disconnects
            bool stop = false;
            while (true) {
                char buffer[1024] = {0};
#ifdef _WIN32
                int n = recv(client_socket, buffer, 1023, 0);
#else
                int n = read(client_socket, buffer, 1023);
#endif
                if (n <= 0) break;
                std::string command(buffer, n);
                while (!command.empty() && (command.back() == '\n' || command.back() == '\r')) command.pop_back();

                process_command(command, client_socket);
                if (command == "STOP") {
                    stop = true;
                    break;
                }
            }
            if (stop) break; // Exit background process loop

#ifdef _WIN32
            closesocket(client_socket);
#else
            close(client_socket);
#endif
        }
    }

#ifdef _WIN32
    closesocket(server_fd);
    WSACleanup();
#else
    close(server_fd);
#endif
}

void kill_socket(SOCKET sock) {
#ifdef _WIN32
    closesocket(sock);
#else
    close(sock);
#endif
}

// encoded -> \n => %0A
std::string wide_to_utf8(const std::wstring& w, bool encoded = false) {
    std::string out;
    for (size_t i = 0; i < w.size(); i++) {
        uint32_t c = static_cast<uint32_t>(w[i]);
        if (sizeof(wchar_t) == 2 && c >= 0xD800 && c <= 0xDBFF && i + 1 < w.size()) {
            uint32_t lo = static_cast<uint32_t>(w[i + 1]);
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
                i++;
            }
        }
        if (c < 0x80) out += static_cast<char>(c);
        else if (c < 0x800) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    if (encoded) {
        std::string encoded_out;
        for (char c : out) {
            if (c == '\n') encoded_out += "%0A";
            else encoded_out += c;
        }
        return encoded_out;
    }
    return out;
}
int __main();
void __pre_main() {
    // is <this file name> already running?

}
#if defined(_WIN32)
#include <windows.h>
#include <tlhelp32.h>
void KillPreviousInstances(const std::wstring& processName) {
    // A saját programunk Process ID-jának lekérése, hogy ezt NE zárjuk be
    DWORD currentPid = GetCurrentProcessId();

    // Pillanatkép készítése a rendszerről
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        std::wcerr << L"Nem sikerult elerni a folyamatok listajat." << std::endl;
        return;
    }

    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(PROCESSENTRY32W);

    if (Process32FirstW(snapshot, &entry)) {
        do {
            // Név egyezés ellenőrzése és annak kiszűrése, hogy ne a saját PID-ünk legyen
            if (_wcsicmp(entry.szExeFile, processName.c_str()) == 0 && entry.th32ProcessID != currentPid) {
                _wcout << L"Korabbi peldany megtalalva (PID: " << entry.th32ProcessID << L"). Bezaras..." << std::endl;

                // A folyamat megnyitása leállítási (TERMINATE) jogosultsággal
                HANDLE processHandle = OpenProcess(PROCESS_TERMINATE, FALSE, entry.th32ProcessID);
                if (processHandle != NULL) {
                    // A folyamat kényszerített bezárása (0-s kilépési kóddal)
                    if (TerminateProcess(processHandle, 0)) {
                        _wcout << L"Sikeresen bezarva." << std::endl;
                    } else {
                        std::wcerr << L"Hiba a bezaras soran. Hibakod: " << GetLastError() << std::endl;
                    }
                    // Mindig be kell zárni a megnyitott handle-t
                    CloseHandle(processHandle);
                } else {
                    std::wcerr << L"Nem sikerult megnyitni a folyamatot. Jogosultsag hiba? Hibakod: " << GetLastError() << std::endl;
                }
            }
        } while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
}
int WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    int argc;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc > 0) {
        KillPreviousInstances(args[0]);
    }
    LocalFree(args);
    return __main();
}
#else
#include <fstream>
#include <unistd.h>
#include <signal.h>
#include <filesystem>
#include <algorithm>
void KillPreviousInstances(const char* processName) {
    pid_t currentPid = getpid();

    try {
        // Végigmegyünk a /proc mappa tartalmán
        for (const auto& entry : std::filesystem::directory_iterator("/proc")) {
            if (!entry.is_directory()) continue;

            // Csak azokat a mappákat nézzük, amik tisztán számok (ezek a PID-ek)
            std::string folderName = entry.path().filename().string();
            if (!std::all_of(folderName.begin(), folderName.end(), ::isdigit)) continue;

            pid_t pid = std::stoi(folderName);
            if (pid == currentPid) continue; // Saját magunkat átugorjuk

            // Olvassuk be a folyamat indítási parancsát / nevét
            std::ifstream cmdFile(entry.path() / "cmdline");
            std::string cmdline;
            if (std::getline(cmdFile, cmdline)) {
                // A cmdline gyakran a teljes elérési utat tartalmazza, vagy null-byte-al elválasztott argumentumokat
                // Kivonjuk belőle csak a futtatható fájl nevét
                size_t lastSlash = cmdline.find_last_of('/');
                std::string exeName = (lastSlash == std::string::npos) ? cmdline : cmdline.substr(lastSlash + 1);

                // A cmdline végén vagy az argumentumok között null karakterek lehetnek, vágjuk le a szemetet
                size_t nullTerminator = exeName.find('\0');
                if (nullTerminator != std::string::npos) {
                    exeName = exeName.substr(0, nullTerminator);
                }

                // Ha egyezik a keresett névvel
                if (exeName == processName) {
                    std::cout << "Korabbi peldany megtalalva (PID: " << pid << "). Bezaras..." << std::endl;

                    // 1. lépés: Küldünk egy barátságos SIGTERM (15) jelet a tiszta bezáráshoz
                    if (kill(pid, SIGTERM) == 0) {
                        std::cout << "SIGTERM elkuldve." << std::endl;
                    } else {
                        std::cerr << "Nem sikerult leallitani. Hiba: " << strerror(errno) << std::endl;
                    }
                    
                    // Opcionális: Ha nagyon makacs a folyamat, a SIGKILL (9) azonnal kinyírja:
                    // kill(pid, SIGKILL);
                }
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Hiba a /proc bejarasa kozben: " << e.what() << std::endl;
    }

}
void make_daemon(int argc, char* argv[]) {
    pid_t pid = fork();
    if (pid < 0) exit(EXIT_FAILURE);
    if (pid > 0) exit(EXIT_SUCCESS);

    if (setsid() < 0) exit(EXIT_FAILURE);

    chdir("/");

    #if not DEBUG
    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);
    #endif
    // for (int x = sysconf(_SC_OPEN_MAX); x>=0; x--) {
    //     close(x);
    // }
    if (argc > 0) {
        KillPreviousInstances(argv[0]);
    }
    __main();
}
int main(int argc, char* argv[]) {
    make_daemon(argc, argv);
    return 0;
}
#endif

#include <vector>
#include <algorithm>
#include <string>
#include <filesystem>

#include <vector>

template<typename T>
struct Node {
    T data;
    std::vector<Node<T>*> next;
    Node(const T& d) : data(d) {}
    ~Node() {
        for (auto& child : next) {
            delete child;
        }
    }
    size_t getDepth() const {
        if (next.empty()) return 1;
        size_t max_depth = 0;
        for (const auto& child : next) {
            if (child) {
                max_depth = std::max(max_depth, child->getDepth());
            }
        }
        return max_depth + 1;
    }
    size_t countNodes() const {
        size_t count = 1; // Count the current node
        for (const auto& child : next) {
            if (child) {
                count += child->countNodes();
            }
        }
        return count;
    }
};

#define EXESSIVE_ERRORCHECK 1

namespace fs {
    using namespace std;
    namespace fs = filesystem;

    static const wstring TARGET_NAME = L"__fs_public";
    #ifdef _WIN32
    static const wstring BASE_FOLDER = L"D:\\MyApps\\akoss\\_drive\\sfs\\fs_test";
    static const wstring SEPARATOR = L"\\";
    #else
    static const wstring BASE_FOLDER = L"/mnt";
    static const wstring SEPARATOR = L"/";
    #endif

    static const size_t MAX_SIZE_CALCULATION_DEPTH = 6;

    #if DEBUG
    wstring FormatSize(size_t size);
    #endif

    struct Drive {
        wstring path;
        size_t max_space;
        size_t available_space;
        Drive(const wstring& p) : path(p) {
            auto space_info = fs::space(path);
            max_space = space_info.capacity;
            available_space = space_info.available;
        }
        size_t GetUsedSpace() const { return max_space - available_space; }
    };
    static vector<wstring> roots;
    static vector<Drive> drives;
    wstring RecurseTargetFolderPath(size_t depth, const wstring& base) {
        if (depth == 0) return wstring(L"");
        error_code ec;
        fs::directory_iterator it(base, fs::directory_options::skip_permission_denied, ec), end;
        if (ec) return L"";
        vector<wstring> subdirs;
        for (; it != end; it.increment(ec)) {
            if (ec) break;
            error_code ec2;
            if (!it->is_directory(ec2)) continue;
            if (it->path().filename() == TARGET_NAME) return it->path().wstring();
            subdirs.push_back(it->path().wstring());
        }
        if (depth > 1) {
            for (const auto& sub : subdirs) {
                wstring found = RecurseTargetFolderPath(depth - 1, sub);
                if (!found.empty()) return found;
            }
        }
        return L"";
        // throw runtime_error("Target folder not found");
    }
    void RediscoverRoots() {
        roots.clear();
        error_code ec;
        fs::directory_iterator it(BASE_FOLDER, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            wstring fn = RecurseTargetFolderPath(1, it->path().wstring());
            if (!fn.empty()) roots.push_back(fn);
        }
        #if DEBUG
       _wcout << L"Discovered roots:" << endl;
        for (const auto& root : roots) {
           _wcout << L"  " << root << endl;
        }
        #endif
    }
    void ReloadDrives() {
        RediscoverRoots();
        drives.clear();
        for (const auto& root : roots) {
            drives.emplace_back(root);
        }
        #if DEBUG
       _wcout << L"Reloaded drives:" << endl;
        for (const auto& drive : drives) {
           _wcout << L"  " << drive.path << L" (" << FormatSize(drive.GetUsedSpace()) << L" / " << FormatSize(drive.max_space) << L")" << endl;
        }
        #endif
    }
    size_t GetDriveSize(const Drive& drive) {
        size_t total_size = 0;
        for (const auto& entry : fs::recursive_directory_iterator(drive.path)) {
            if (entry.is_regular_file()) {
                total_size += entry.file_size();
            }
        }
        return total_size;
    }
    wstring FormatSize(size_t size) {
        const wstring units[] = {L"B", L"KB", L"MB", L"GB", L"TB", L"PB"};
        size_t unit_index = 0;
        double size_d = static_cast<double>(size);
        while (size_d >= 1024 && unit_index < 5) {
            size_d /= 1024;
            ++unit_index;
        }
        wchar_t buffer[64];
        swprintf(buffer, 64, L"%.2f %ls", size_d, units[unit_index].c_str());
        return wstring(buffer);
    }
    wstring GetDrivesFormatted() {
        wstring result;
        for (const auto& drive : drives) {
            result += drive.path + L": " + FormatSize(drive.GetUsedSpace()) + L" / " + FormatSize(drive.max_space) + L"\n";
        }
        result = result.substr(0, result.size() - 1); // Remove the trailing newline
        return result;
    }
    Node<wstring>* getNodeForPath(const wstring& path) {
        vector<wstring> paths;
        for (const auto& entry : fs::directory_iterator(path)) {
            if (entry.is_directory()) {
                paths.push_back(entry.path().wstring());
            }
        }
        Node<wstring>* node = new Node(path);
        for (const auto& subpath : paths) {
            node->next.push_back(new Node(subpath));
        }
        return node;
    }
    Node<wstring>* GetMasterDirectoryTree() {
        vector<Node<wstring>*> nodes;
        for (const auto& drive : drives) {
            vector<Node<wstring>*> subnodes;
            for (const auto& entry : fs::directory_iterator(drive.path)) {
                if (entry.is_directory()) {
                    subnodes.push_back(getNodeForPath(entry.path().wstring()));
                }
            }
            Node<wstring>* drive_node = new Node(drive.path);
            drive_node->next = subnodes;
            nodes.push_back(drive_node);
        }
        Node<wstring>* root = new Node(TARGET_NAME);
        root->next = nodes;
        return root;
    }
    Node<wstring>* GetUnifiedDirectoryTree() {
        Node<wstring>* root = new Node(TARGET_NAME);
        vector<Node<wstring>*> nodes;
        for (const auto& drive : drives) {
            nodes.push_back(getNodeForPath(drive.path));
        }
        root->next = nodes;
        return root;
    }
    wstring FullPathOf(const wstring& subpath) {
        #if EXCESSIVE_ERRORCHECK
        vector<wstring> found;
        #endif
        for (const auto& drive : drives) {
            wstring full_path = drive.path + subpath;
            if (fs::exists(full_path)) {
                #if EXCESSIVE_ERRORCHECK
                found.push_back(full_path);
                #else
                return full_path;
                #endif
            }
        }
        #if EXCESSIVE_ERRORCHECK
        if (found.size() > 1) {
            wcerr << "Multiple matches found for subpath: " << subpath << L"\n";
            for (const auto& f : found) {
                wcerr << f << L"\n";
            }
        }
        #endif
        return L"";
    }
    wstring TryGetUploadFullPath(const wstring& subpath, size_t upload_size) {
        Drive* best_drive = nullptr;
        for (const auto& drive : drives) {
            if (drive.available_space >= upload_size) {
                if (!best_drive || drive.available_space < best_drive->available_space) {
                    best_drive = const_cast<Drive*>(&drive);
                }
            }
        }
        if (best_drive) {
            return best_drive->path + subpath;
        }
        return L"";
    }
    uint64_t GetSizeOfPath(const wstring& path, const size_t depth = 0) {
        if (depth > MAX_SIZE_CALCULATION_DEPTH) return 0;
        error_code ec;
        if (fs::is_regular_file(path, ec)) {
            const uintmax_t size = fs::file_size(path, ec);
            return ec ? 0 : size;
        }
        if (ec || !fs::is_directory(path, ec)) return 0;

        uint64_t total_size = 0;
        fs::directory_iterator it(path, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            error_code entry_ec;
            if (it->is_regular_file(entry_ec)) {
                const uintmax_t size = it->file_size(entry_ec);
                if (!entry_ec) total_size += size;
            } else if (!entry_ec && it->is_directory(entry_ec)) {
                total_size += GetSizeOfPath(it->path().wstring(), depth + 1);
            }
        }
        return total_size;
    }
}

#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#include <cwctype>
#include <sstream>
namespace Security {
    using namespace std;
    #pragma region Types
    enum class FileType : uint8_t {
        File = 1 << 0,
        Directory = 1 << 1
    };
    enum class SecurityPermission : uint8_t {
        Read = 1 << 0,
        Write = 1 << 1,

        Default = Read | Write
    };
    constexpr SecurityPermission operator|(SecurityPermission lhs, SecurityPermission rhs) {
        return static_cast<SecurityPermission>(static_cast<uint8_t>(lhs) | static_cast<uint8_t>(rhs));
    }
    constexpr SecurityPermission operator&(SecurityPermission lhs, SecurityPermission rhs) {
        return static_cast<SecurityPermission>(static_cast<uint8_t>(lhs) & static_cast<uint8_t>(rhs));
    }
    struct SecurityKey {
        wstring key;
        SecurityPermission permission = SecurityPermission::Read | SecurityPermission::Write;
    };
    struct SecurityInformation {
        vector<SecurityKey> keys;
        uint8_t GetPermissionFor(const wstring& key) const {
            SecurityKey* default_key = nullptr;
            for (const auto& k : keys) {
                if (k.key == key) {
                    return static_cast<uint8_t>(k.permission);
                }
                if (k.key == L"default") default_key = const_cast<SecurityKey*>(&k);
            }
            if (default_key) return static_cast<uint8_t>(default_key->permission);
            return 0;
        }
        bool HasPermission(const wstring& key, SecurityPermission permission) const {
            uint8_t perm = GetPermissionFor(key);
            return (perm & static_cast<uint8_t>(permission)) == static_cast<uint8_t>(permission);
        }
        static SecurityInformation Default() {
            SecurityInformation info;
            info.keys.push_back(SecurityKey{ L"default", SecurityPermission::Read | SecurityPermission::Write });
            return info;
        }
    };
    struct SecureNode {
        wstring data;
        SecureNode* parent = nullptr;
        vector<SecureNode> children;
        FileType type;
        uint64_t cachedSize = 0;
        SecurityInformation security;
        wstring basePath = L"/";  // containing directory, used when there is no parent (listing results)
        void AddChild(SecureNode child) {
            child.parent = this;
            children.push_back(std::move(child));
        }
        wstring toWString() const {
            wstring result = data == L"/" ? L"" : data;
            if (type == FileType::Directory) result += L"/";
            result += L'[';
            bool inherits = parent != nullptr && security.keys.size() == parent->security.keys.size();
            if (inherits) {
                for (size_t k = 0; k < security.keys.size(); ++k) {
                    if (security.keys[k].key != parent->security.keys[k].key ||
                        security.keys[k].permission != parent->security.keys[k].permission) { inherits = false; break; }
                }
            }
            if (inherits || security.keys.empty()) result += L"#";
            else for (const auto& key : security.keys) {
                result += key.key + L"#" + to_wstring(static_cast<uint8_t>(key.permission)) + L',';
            }
            result += L']';
            for (const auto& child : children) {
                result += L"\n" + child.toWString();
            }
            result += L"#";
            return result;
        }
        SecureNode* FindChild(const wstring& name) {
            for (auto& child : children) {
                if (child.data == name) return &child;
            }
            return nullptr;
        }
        SecureNode* FindChildRecursive(const wstring& path) {
            if (path.empty() || path == L"/") return this;
            size_t pos = path.find(L'/');
            wstring next = (pos == wstring::npos) ? path : path.substr(0, pos);
            wstring remaining = (pos == wstring::npos) ? L"" : path.substr(pos + 1);
            SecureNode* child = FindChild(next);
            if (!child) return nullptr;
            return child->FindChildRecursive(remaining);
        }
        const SecureNode* FindChildRecursive(const wstring& path) const {
            if (path.empty() || path == L"/") return this;
            size_t pos = path.find(L'/');
            wstring next = (pos == wstring::npos) ? path : path.substr(0, pos);
            wstring remaining = (pos == wstring::npos) ? L"" : path.substr(pos + 1);
            for (const auto& child : children) {
                if (child.data == next) return child.FindChildRecursive(remaining);
            }
            return nullptr;
        }
        wstring ToJson() const {
            wstring result = L"{";
            wstring escaped;
            wstring size = fs::FormatSize(cachedSize);
            for (wchar_t ch : data) {
                if (ch == L'"' || ch == L'\\') escaped += L'\\';
                escaped += ch;
            }
            result += L"\"name\":\"" + escaped + L"\",";
            result += L"\"isDirectory\":";
            result += (type == FileType::Directory ? L"true" : L"false");
            result += L',';
            result += L"\"fullpath\":\"" + GetFullPath() + L"\"";
            result += L",\"size\":\"";
            result += size;
            result += L'\"';
            result += L"}";
            return result;
        }
        wstring GetPath() const {
            if (!parent) return basePath;
            wstring path = parent->GetFullPath();
            if (path.back() != L'/') path += L'/';
            return path;
        }
        wstring GetFullPath() const {
            return GetPath() + data + (type == FileType::Directory ? L"/" : L"");
        }
    };
    struct SecurityDetails {
        SecureNode node = SecureNode{L"/", nullptr, {}, FileType::Directory, 0, SecurityInformation::Default()};
        wstring toWString() const {
            return node.toWString();
        }
        bool HasPermissionFor(const wstring& subpath, const wstring& key, SecurityPermission permission) const {
            const SecureNode* current = &node;
            const SecureNode* target = current->FindChildRecursive(subpath);
            if (!target) return false;
            for (const auto& k : target->security.keys) {
                if (k.key == key && (k.permission & permission) == permission) return true;
            }
            return false;
        }
    };
    #pragma endregion
    SecurityDetails ReadSecurityDetails();
    static Node<wstring>* UnifiedStructure;
    static SecurityDetails UnifiedSecurityDetails;
    void FixParents(SecureNode& node);
    void Initialize() {
        UnifiedStructure = fs::GetUnifiedDirectoryTree();
        UnifiedSecurityDetails = ReadSecurityDetails();
        FixParents(UnifiedSecurityDetails.node);  // the copy out of ReadSecurityDetails leaves stale parent pointers
    }
    // Lists the real contents of `path` (merged across all drives), keeping only entries `key` may read.
    // Entries without their own security node inherit from the nearest ancestor that has one.
    vector<SecureNode> RequestAccessToContentOfDirectory(const wstring& path, const wstring& key) {
        vector<wstring> parts;
        wstring part;
        for (size_t i = 0; i <= path.size(); ++i) {
            if (i == path.size() || path[i] == L'/') {
                if (part == L"." || part == L"..") return {};
                if (!part.empty()) parts.push_back(part);
                part.clear();
            } else if (path[i] == L'\\' || path[i] == L':') {
                return {};
            } else {
                part += path[i];
            }
        }

        const SecureNode* node = &UnifiedSecurityDetails.node;
        const SecurityInformation* info = &node->security;
        for (const auto& p : parts) {
            const SecureNode* next = node ? node->FindChildRecursive(p) : nullptr;
            if (next) info = &next->security;
            node = next;
        }
        if (!info->HasPermission(key, SecurityPermission::Read)) return {};

        wstring basePath = L"/";
        for (const auto& p : parts) basePath += p + L"/";
        vector<SecureNode> result;
        for (const auto& drive : fs::drives) {
            std::filesystem::path dir(drive.path);
            for (const auto& p : parts) dir /= p;
            error_code ec;
            if (!std::filesystem::is_directory(dir, ec)) continue;
            std::filesystem::directory_iterator it(dir, std::filesystem::directory_options::skip_permission_denied, ec), end;
            for (; !ec && it != end; it.increment(ec)) {
                error_code ec2;
                const bool isDir = it->is_directory(ec2);
                const wstring name = it->path().filename().wstring();
                bool duplicate = false;
                for (const auto& r : result) if (r.data == name) { duplicate = true; break; }
                if (duplicate) continue;
                const SecureNode* childNode = node ? node->FindChildRecursive(name) : nullptr;
                const SecurityInformation& childInfo = childNode ? childNode->security : *info;
                if (!childInfo.HasPermission(key, SecurityPermission::Read)) continue;
                uint64_t size = fs::GetSizeOfPath(it->path().wstring());
                result.push_back(SecureNode{ name, nullptr, {}, isDir ? FileType::Directory : FileType::File, size, childInfo, basePath });
            }
        }
        return result;
    }
    wstring GetContentsOfFile(const wstring& path) {
        wifstream file{std::filesystem::path(path)};
        wstringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }
    // `i` must point at '['; on return it points at the matching ']'.
    SecurityInformation ReadSecurityInformation(const wstring& content, size_t& i, const SecurityInformation& parentInfo) {
        SecurityInformation info;
        if (i >= content.size() || content[i] != L'[') return parentInfo;
        ++i;
        wstring buffer;
        while (i < content.size() && content[i] != L']') {
            const wchar_t c = content[i];
            if (c == L'\n' || c == L'\r' || c == L' ' || c == L',') { ++i; continue; }
            if (c == L'#') {
                if (buffer.empty()) {  // "[#]" = inherit from parent
                    info = parentInfo;
                } else {
                    ++i;
                    int permission = (i < content.size() && iswdigit(content[i])) ? content[i] - L'0' : 3;
                    SecurityKey newKey{ buffer, static_cast<SecurityPermission>(permission) };
                    bool replaced = false;
                    for (auto& existing : info.keys) {
                        if (existing.key == newKey.key) { existing = newKey; replaced = true; break; }
                    }
                    if (!replaced) info.keys.push_back(newKey);
                    buffer.clear();
                }
            } else {
                buffer += c;
            }
            ++i;
        }
        if (!buffer.empty()) {
            bool found = false;
            for (auto& existing : info.keys) {
                if (existing.key == buffer) { existing.permission = SecurityPermission::Default; found = true; break; }
            }
            if (!found) info.keys.push_back(SecurityKey{ buffer, SecurityPermission::Default });
        }
        return info;
    }
    void FixParents(SecureNode& node) {
        for (auto& child : node.children) {
            child.parent = &node;
            FixParents(child);
        }
    }
    SecurityDetails ReadSecurityDetails() {
        static wstring Path = L"security.ini";
        SecurityDetails details;
        wstring content = GetContentsOfFile(Path);
        wstring currentPath = L"/";
        wstring buffer;
        SecureNode* topNode = &details.node;
        for (size_t i = 0; i < content.size(); ++i) {
            const wchar_t c = content[i];
            if (c == L'\n' || c == L'\r' || c == L' ') continue;
            if (c == L'/' || c == L'[') {
                if (c == L'/') ++i;
                SecurityInformation info = ReadSecurityInformation(content, i, topNode->security);
                if (!buffer.empty()) {
                    SecureNode child = SecureNode{buffer, topNode, {}, c == L'[' ? FileType::File : FileType::Directory, 0, info};
                    topNode->AddChild(std::move(child));
                    topNode = &topNode->children.back();
                    buffer.clear();
                } else if (topNode == &details.node) {  // leading "/[...]" describes the root
                    topNode->security = info;
                }
            } else if (c == L'#') {  // go up 1
                if (topNode->parent) {
                    topNode = topNode->parent;
                }
            } else {
                buffer += c;
            }
        }
        FixParents(details.node);
        return details;
    }
    void WriteSecurityDetails(const SecurityDetails& details) {
        static wstring Path = L"security_test.ini";
        const wstring content = details.node.toWString();
        wofstream file{std::filesystem::path(Path)};
        if (file.is_open()) {
            file << content;
            file.close();
        } else {
            wcerr << L"Failed to open file for writing: " << Path << endl;
        }
    }
}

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