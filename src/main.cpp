#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
using SocketType = SOCKET;
constexpr SocketType kInvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
using SocketType = int;
constexpr SocketType kInvalidSocket = -1;
#endif

#include "bmi_core.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::mutex g_log_mutex;

void log_message(const std::string& msg) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    std::cout << msg << std::endl;
}

void close_socket(SocketType sock) {
#ifdef _WIN32
    closesocket(sock);
#else
    close(sock);
#endif
}

void set_recv_timeout(SocketType sock, int timeout_ms) {
#ifdef _WIN32
    DWORD tv = static_cast<DWORD>(timeout_ms);
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
#else
    timeval tv{};
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif
}

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string url_decode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            auto hex = s.substr(i + 1, 2);
            char* endptr = nullptr;
            long val = std::strtol(hex.c_str(), &endptr, 16);
            if (endptr == hex.c_str() + 2) {
                out.push_back(static_cast<char>(val));
                i += 2;
                continue;
            }
        } else if (s[i] == '+') {
            out.push_back(' ');
            continue;
        }
        out.push_back(s[i]);
    }
    return out;
}

std::unordered_map<std::string, std::string> parse_query_params(const std::string& query) {
    std::unordered_map<std::string, std::string> params;
    std::istringstream iss(query);
    std::string pair;
    while (std::getline(iss, pair, '&')) {
        if (pair.empty()) continue;
        auto eq = pair.find('=');
        if (eq == std::string::npos) {
            params[url_decode(pair)] = "";
        } else {
            params[url_decode(pair.substr(0, eq))] = url_decode(pair.substr(eq + 1));
        }
    }
    return params;
}

std::string extract_json_field(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return "";
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size()) return "";
    if (json[pos] == '"') {
        ++pos;
        size_t end = json.find('"', pos);
        if (end == std::string::npos) return "";
        return json.substr(pos, end - pos);
    }
    size_t end = pos;
    while (end < json.size() && json[end] != ',' && json[end] != '}' &&
           !std::isspace(static_cast<unsigned char>(json[end]))) {
        ++end;
    }
    return json.substr(pos, end - pos);
}

std::string get_mime_type(const fs::path& path) {
    std::string ext = bmi_core::to_lower(path.extension().string());
    if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".js") return "application/javascript; charset=utf-8";
    if (ext == ".wasm") return "application/wasm";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".ico") return "image/x-icon";
    return "application/octet-stream";
}

bool read_file_bytes(const fs::path& path, std::string& out) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
}

bool send_all(SocketType sock, const char* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = send(sock, data + sent, static_cast<int>(len - sent), 0);
        if (n <= 0) {
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}

void send_http_response(SocketType sock,
                        int status_code,
                        const std::string& status_text,
                        const std::string& content_type,
                        const std::string& body) {
    std::ostringstream hdr;
    hdr << "HTTP/1.1 " << status_code << " " << status_text << "\r\n"
        << "Content-Type: " << content_type << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Access-Control-Allow-Origin: *\r\n"
        << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
        << "Access-Control-Allow-Headers: Content-Type\r\n"
        << "Cache-Control: no-store\r\n"
        << "Connection: close\r\n\r\n";
    std::string header_str = hdr.str();
    send_all(sock, header_str.data(), header_str.size());
    if (!body.empty()) {
        send_all(sock, body.data(), body.size());
    }
}

struct HttpRequest {
    std::string method;
    std::string target;
    std::string path;
    std::string query;
    std::unordered_map<std::string, std::string> headers;
    std::string body;
};

bool receive_http_request(SocketType sock, HttpRequest& req) {
    std::string raw;
    char buf[4096];
    size_t header_end = std::string::npos;

    while (raw.size() < 65536) {
        int n = recv(sock, buf, sizeof(buf), 0);
        if (n <= 0) break;
        raw.append(buf, static_cast<size_t>(n));
        header_end = raw.find("\r\n\r\n");
        if (header_end != std::string::npos) break;
    }

    if (header_end == std::string::npos) return false;

    std::string header_block = raw.substr(0, header_end);
    std::string remainder = raw.substr(header_end + 4);

    std::istringstream hss(header_block);
    std::string request_line;
    if (!std::getline(hss, request_line)) return false;
    if (!request_line.empty() && request_line.back() == '\r') request_line.pop_back();

    std::istringstream rls(request_line);
    std::string version;
    if (!(rls >> req.method >> req.target >> version)) return false;

    auto qpos = req.target.find('?');
    if (qpos == std::string::npos) {
        req.path = req.target;
    } else {
        req.path = req.target.substr(0, qpos);
        req.query = req.target.substr(qpos + 1);
    }

    std::string line;
    size_t content_length = 0;
    while (std::getline(hss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string key = bmi_core::to_lower(trim(line.substr(0, colon)));
        std::string val = trim(line.substr(colon + 1));
        req.headers[key] = val;
        if (key == "content-length") {
            content_length = static_cast<size_t>(std::strtoull(val.c_str(), nullptr, 10));
        }
    }

    if (content_length > 1048576) return false;
    req.body = std::move(remainder);
    while (req.body.size() < content_length) {
        int n = recv(sock, buf, sizeof(buf), 0);
        if (n <= 0) break;
        req.body.append(buf, static_cast<size_t>(n));
    }
    if (req.body.size() > content_length) {
        req.body.resize(content_length);
    }
    return true;
}

bool parse_double_safe(const std::string& s, double& out) {
    if (s.empty()) return false;
    char* endptr = nullptr;
    out = std::strtod(s.c_str(), &endptr);
    return endptr != s.c_str() && *trim(endptr).c_str() == '\0';
}

void handle_client(SocketType client_sock, std::string client_ip, fs::path public_dir) {
    set_recv_timeout(client_sock, 5000);

    HttpRequest req;
    if (!receive_http_request(client_sock, req)) {
        close_socket(client_sock);
        return;
    }

    log_message("[" + client_ip + "] " + req.method + " " + req.target);

    if (req.method == "OPTIONS") {
        send_http_response(client_sock, 204, "No Content", "text/plain; charset=utf-8", "");
        close_socket(client_sock);
        return;
    }

    if (req.path == "/health") {
        send_http_response(client_sock, 200, "OK", "application/json; charset=utf-8",
                           "{\"status\":\"ok\",\"engine\":\"cpp\"}");
        close_socket(client_sock);
        return;
    }

    if (req.path == "/api/bmi") {
        std::string w_str;
        std::string h_str;
        std::string std_str = "asia";

        if (req.method == "GET") {
            auto params = parse_query_params(req.query);
            w_str = params["weight"];
            h_str = params["height"];
            if (params.count("standard") && !params["standard"].empty()) {
                std_str = params["standard"];
            }
        } else if (req.method == "POST") {
            std::string ctype = req.headers.count("content-type") ? bmi_core::to_lower(req.headers["content-type"]) : "";
            if (ctype.find("application/json") != std::string::npos || trim(req.body).rfind("{", 0) == 0) {
                w_str = extract_json_field(req.body, "weight");
                h_str = extract_json_field(req.body, "height");
                std::string s = extract_json_field(req.body, "standard");
                if (!s.empty()) std_str = s;
            } else {
                auto params = parse_query_params(req.body);
                w_str = params["weight"];
                h_str = params["height"];
                if (params.count("standard") && !params["standard"].empty()) {
                    std_str = params["standard"];
                }
            }
        } else {
            send_http_response(client_sock, 405, "Method Not Allowed", "application/json; charset=utf-8",
                               "{\"ok\":false,\"error\":\"Method not allowed\"}");
            close_socket(client_sock);
            return;
        }

        double weight = 0.0;
        double height = 0.0;
        if (!parse_double_safe(w_str, weight) || !parse_double_safe(h_str, height)) {
            send_http_response(client_sock, 400, "Bad Request", "application/json; charset=utf-8",
                               "{\"ok\":false,\"error\":\"ข้อมูลน้ำหนักหรือส่วนสูงไม่ถูกต้อง\"}");
            close_socket(client_sock);
            return;
        }

        bmi_core::BmiEvaluation eval = bmi_core::evaluate_bmi(weight, height, std_str);
        int code = eval.ok ? 200 : 400;
        std::string status = eval.ok ? "OK" : "Bad Request";
        send_http_response(client_sock, code, status, "application/json; charset=utf-8",
                           bmi_core::build_bmi_json(eval));
        close_socket(client_sock);
        return;
    }

    std::string rel = (req.path == "/" || req.path.empty()) ? "index.html" : req.path.substr(1);
    if (rel.find("..") != std::string::npos || rel.find('\\') != std::string::npos) {
        send_http_response(client_sock, 403, "Forbidden", "text/plain; charset=utf-8", "Forbidden");
        close_socket(client_sock);
        return;
    }

    fs::path file_path = public_dir / fs::path(rel);
    std::error_code ec;
    fs::path canon_public = fs::weakly_canonical(public_dir, ec);
    fs::path canon_file = fs::weakly_canonical(file_path, ec);

    std::string content;
    if (!ec &&
        canon_file.string().rfind(canon_public.string(), 0) == 0 &&
        fs::is_regular_file(canon_file, ec) &&
        read_file_bytes(canon_file, content)) {
        send_http_response(client_sock, 200, "OK", get_mime_type(canon_file), content);
    } else {
        send_http_response(client_sock, 404, "Not Found", "text/html; charset=utf-8",
                           "<h1>404 Not Found</h1><p>ไม่พบหน้าที่ต้องการ</p>");
    }

    close_socket(client_sock);
}

std::vector<std::string> get_local_ipv4_addresses() {
    std::vector<std::string> ips;
#ifdef _WIN32
    char hostname[256] = {};
    if (gethostname(hostname, sizeof(hostname)) != 0) return ips;

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* res = nullptr;
    if (getaddrinfo(hostname, nullptr, &hints, &res) != 0) return ips;

    for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
        auto* addr = reinterpret_cast<sockaddr_in*>(p->ai_addr);
        char ip_str[INET_ADDRSTRLEN] = {};
        if (inet_ntop(AF_INET, &(addr->sin_addr), ip_str, sizeof(ip_str))) {
            std::string ip(ip_str);
            if (ip != "127.0.0.1" && std::find(ips.begin(), ips.end(), ip) == ips.end()) {
                ips.push_back(ip);
            }
        }
    }
    freeaddrinfo(res);
#else
    ifaddrs* ifaddr = nullptr;
    if (getifaddrs(&ifaddr) == -1) return ips;
    for (ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
        auto* addr = reinterpret_cast<sockaddr_in*>(ifa->ifa_addr);
        char ip_str[INET_ADDRSTRLEN] = {};
        if (inet_ntop(AF_INET, &(addr->sin_addr), ip_str, sizeof(ip_str))) {
            std::string ip(ip_str);
            if (ip != "127.0.0.1" && std::find(ips.begin(), ips.end(), ip) == ips.end()) {
                ips.push_back(ip);
            }
        }
    }
    freeifaddrs(ifaddr);
#endif
    return ips;
}

fs::path resolve_public_dir(const char* argv0) {
    fs::path cwd_public = fs::current_path() / "public";
    if (fs::exists(cwd_public / "index.html")) return cwd_public;

    if (argv0) {
        fs::path exe_dir = fs::path(argv0).parent_path();
        if (fs::exists(exe_dir / "public" / "index.html")) return exe_dir / "public";
        if (fs::exists(exe_dir.parent_path() / "public" / "index.html")) return exe_dir.parent_path() / "public";
    }
    return cwd_public;
}

} // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    WSADATA wsa_data{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        std::cerr << "WSAStartup failed.\n";
        return 1;
    }
#endif

    int port = 8080;
    if (argc >= 2) {
        int parsed = std::atoi(argv[1]);
        if (parsed > 0 && parsed <= 65535) port = parsed;
    } else if (const char* env_port = std::getenv("PORT")) {
        int parsed = std::atoi(env_port);
        if (parsed > 0 && parsed <= 65535) port = parsed;
    }

    SocketType listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock == kInvalidSocket) {
        std::cerr << "Failed to create socket.\n";
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    int opt = 1;
    setsockopt(listen_sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(listen_sock, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) < 0) {
        std::cerr << "Bind failed on port " << port << ".\n";
        close_socket(listen_sock);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    if (listen(listen_sock, 128) < 0) {
        std::cerr << "Listen failed.\n";
        close_socket(listen_sock);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    fs::path public_dir = resolve_public_dir(argc > 0 ? argv[0] : nullptr);

    std::cout << "====================================================\n"
              << "  C++ BMI Web Server is running!\n"
              << "  Serving static files from: " << public_dir.string() << "\n"
              << "----------------------------------------------------\n"
              << "  Local:   http://localhost:" << port << "\n";
    for (const auto& ip : get_local_ipv4_addresses()) {
        std::cout << "  Network: http://" << ip << ":" << port << "\n";
    }
    std::cout << "====================================================" << std::endl;

    while (true) {
        sockaddr_in client_addr{};
        socklen_t addr_len = sizeof(client_addr);
        SocketType client_sock = accept(listen_sock, reinterpret_cast<sockaddr*>(&client_addr), &addr_len);
        if (client_sock == kInvalidSocket) {
            continue;
        }

        char ip_buf[INET_ADDRSTRLEN] = {};
        inet_ntop(AF_INET, &(client_addr.sin_addr), ip_buf, sizeof(ip_buf));
        std::string client_ip(ip_buf);

        std::thread([client_sock, client_ip, public_dir]() {
            handle_client(client_sock, client_ip, public_dir);
        }).detach();
    }

    close_socket(listen_sock);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
