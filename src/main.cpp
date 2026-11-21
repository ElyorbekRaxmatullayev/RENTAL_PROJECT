// main.cpp - a small web server: the browser shows the pages, C++ does the work.
//
//   rental.exe            start on http://127.0.0.1:8080 and open the browser
//   rental.exe 9000       use another port
//   rental.exe --no-open  do not open the browser
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "shell32.lib")
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
using SOCKET = int;
const int INVALID_SOCKET = -1;
const int SD_SEND = SHUT_WR;
#define closesocket close
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "auth.hpp"
#include "db.hpp"
#include "rental.hpp"

using namespace std;
namespace fs = std::filesystem;

const size_t MAX_REQUEST = 1024 * 1024;

static mutex dbMutex;           // one request at a time talks to the database
static fs::path webFolder;

struct Request {
    string method, path;
    Fields query, form;
    string origin, host, token;
    bool https = false;         // set by the HTTPS proxy in front of this program
};

struct Response {
    int status = 200;
    string type = "application/json; charset=utf-8";
    string body;
    string extraHeaders;
};

// ---------- text helpers ----------

static string urlDecode(const string& text) {
    string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '+') {
            out += ' ';
        } else if (text[i] == '%' && i + 2 < text.size() && isxdigit((unsigned char)text[i + 1]) && isxdigit((unsigned char)text[i + 2])) {
            out += static_cast<char>(stoi(text.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

static Fields parseFields(const string& text) {
    Fields fields;
    stringstream stream(text);
    string pair;
    while (getline(stream, pair, '&')) {
        size_t eq = pair.find('=');
        if (eq == string::npos) continue;
        fields[urlDecode(pair.substr(0, eq))] = urlDecode(pair.substr(eq + 1));
    }
    return fields;
}

static vector<string> splitPath(const string& path) {
    vector<string> parts;
    stringstream stream(path);
    string part;
    while (getline(stream, part, '/'))
        if (!part.empty()) parts.push_back(part);
    return parts;
}

static string lower(string text) {
    transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)tolower(c); });
    return text;
}

static const char* statusText(int status) {
    switch (status) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 402: return "Payment Required";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        default:  return "Internal Server Error";
    }
}

// ---------- API routes ----------

static Response toResponse(const Result& result) {
    Response r;
    r.status = result.status;
    r.body = result.body;
    if (!result.cookie.empty()) r.extraHeaders = "Set-Cookie: " + result.cookie + "\r\n";
    return r;
}

static Response notFound() {
    return toResponse({404, "{\"error\":\"Not found.\"}"});
}

static Response routeApi(const Request& request, const vector<string>& parts) {
    bool get = request.method == "GET";
    bool post = request.method == "POST";
    size_t n = parts.size();
    const string& first = n > 1 ? parts[1] : parts[0];

    lock_guard<mutex> lock(dbMutex);

    // These work without being signed in.
    if (n == 3 && first == "auth") {
        if (get && parts[2] == "me") return toResponse(currentUser(request.token));
        if (post && parts[2] == "register") return toResponse(registerUser(request.form));
        if (post && parts[2] == "login") return toResponse(loginUser(request.form));
        if (post && parts[2] == "logout") return toResponse(logoutUser(request.token));
        return notFound();
    }

    // Everything else needs an account.
    User user;
    if (!userFromToken(request.token, user))
        return toResponse({401, "{\"error\":\"Please sign in.\"}"});

    Response managerOnly = toResponse({403, "{\"error\":\"Only the desk manager can do that.\"}"});

    if (get && n == 2 && first == "desk") return toResponse(desk(user));
    if (get && n == 2 && first == "items") return toResponse(listItems(request.query));
    if (post && n == 2 && first == "items") return user.admin ? toResponse(addItem(request.form)) : managerOnly;
    if (get && n == 2 && first == "quote") return toResponse(quote(request.query, user));
    if (get && n == 2 && first == "notifications") return toResponse(notifications(user));
    if (post && n == 3 && first == "notifications" && parts[2] == "read") return toResponse(markNotificationsRead(user));
    if (first == "demo") {
        if (!user.admin) return managerOnly;
        if (get && n == 2) return toResponse(demoScreen(user));
        if (post && n == 3 && parts[2] == "run") return toResponse(runDemo(request.form, user));
        if (post && n == 3 && parts[2] == "clear") return toResponse(clearDemo(user));
        return notFound();
    }
    if (get && n == 2 && first == "balance") return toResponse(balanceScreen(user));
    if (post && n == 3 && first == "balance" && parts[2] == "top-up") return toResponse(topUp(request.form, user));
    if (get && n == 2 && first == "my-things") return toResponse(myThings(user));
    if (get && n == 2 && first == "history") return toResponse(history(request.query, user));
    if (get && n == 2 && first == "report") return user.admin ? toResponse(report(request.query)) : managerOnly;
    if (get && n == 2 && first == "people") return user.admin ? toResponse(listPeople()) : managerOnly;

    if (get && n == 2 && first == "history.csv") {
        if (!user.admin) return managerOnly;
        Response r;
        r.type = "text/csv; charset=utf-8";
        r.body = historyCsv();
        r.extraHeaders = "Content-Disposition: attachment; filename=\"rental-history.csv\"\r\n";
        return r;
    }

    int id = 0;
    if (n >= 3 && parseInt(parts[2], id)) {
        if (first == "items" && n == 3 && get) return toResponse(itemDetail(id, user));
        if (first == "items" && n == 4 && post) {
            if (parts[3] == "update") return user.admin ? toResponse(updateItem(id, request.form)) : managerOnly;
            if (parts[3] == "retire") return user.admin ? toResponse(retireItem(id)) : managerOnly;
            if (parts[3] == "rent") return toResponse(rentItem(id, request.form, user));
            if (parts[3] == "return") return toResponse(returnItem(id, user));
        }
        if (first == "rentals" && n == 4 && post && parts[3] == "extend")
            return toResponse(extendRental(id, request.form, user));
        if (first == "rentals" && n == 4 && post && parts[3] == "rate")
            return toResponse(rateRental(id, request.form, user));
    }
    return notFound();
}

// ---------- static files ----------

static string contentType(const fs::path& file) {
    string extension = lower(file.extension().string());
    if (extension == ".html") return "text/html; charset=utf-8";
    if (extension == ".css") return "text/css; charset=utf-8";
    if (extension == ".js") return "text/javascript; charset=utf-8";
    if (extension == ".svg") return "image/svg+xml";
    if (extension == ".png") return "image/png";
    if (extension == ".jpg") return "image/jpeg";
    if (extension == ".webp") return "image/webp";
    if (extension == ".woff2") return "font/woff2";
    return "application/octet-stream";
}

static Response serveFile(string path) {
    if (path.empty() || path[0] != '/') return notFound();
    if (path == "/") path = "/index.html";
    // Only files inside the web folder may be read.
    error_code error;
    fs::path wanted = fs::weakly_canonical(webFolder / fs::u8path(path.substr(1)), error);
    fs::path root = fs::weakly_canonical(webFolder, error);
    auto mismatch = std::mismatch(root.begin(), root.end(), wanted.begin(), wanted.end());
    if (error || mismatch.first != root.end() || !fs::is_regular_file(wanted, error)) return notFound();

    ifstream in(wanted, ios::binary);
    stringstream content;
    content << in.rdbuf();
    Response r;
    r.type = contentType(wanted);
    r.body = content.str();
    r.extraHeaders = "Cache-Control: no-cache\r\n";
    return r;
}

// ---------- HTTP ----------

static bool readRequest(SOCKET client, Request& request, int& problem) {
    string data;
    char buffer[8192];
    size_t headerEnd = string::npos;
    size_t contentLength = 0;

    while (true) {
        if (headerEnd == string::npos) {
            headerEnd = data.find("\r\n\r\n");
            if (headerEnd != string::npos) {
                stringstream head(data.substr(0, headerEnd));
                string line, target, version;
                getline(head, line);
                stringstream(line) >> request.method >> target >> version;
                while (getline(head, line)) {
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    size_t colon = line.find(':');
                    if (colon == string::npos) continue;
                    string key = lower(line.substr(0, colon));
                    string value = line.substr(colon + 1);
                    value.erase(0, value.find_first_not_of(" \t"));
                    if (key == "content-length") {
                        int length = 0;
                        if (!parseInt(value, length) || length < 0) { problem = 400; return false; }
                        contentLength = (size_t)length;
                    } else if (key == "origin") {
                        request.origin = value;
                    } else if (key == "host") {
                        request.host = value;
                    } else if (key == "x-forwarded-proto") {
                        request.https = value == "https";
                    } else if (key == "cookie") {
                        size_t at = value.find("session=");
                        if (at != string::npos) request.token = value.substr(at + 8, value.find(';', at) - (at + 8));
                    }
                }
                if (contentLength > MAX_REQUEST) { problem = 413; return false; }
                size_t mark = target.find('?');
                request.path = urlDecode(target.substr(0, mark));
                if (mark != string::npos) request.query = parseFields(target.substr(mark + 1));
            }
        }
        if (headerEnd != string::npos && data.size() >= headerEnd + 4 + contentLength) break;
        if (data.size() > MAX_REQUEST + 16384) { problem = 413; return false; }

        int received = recv(client, buffer, sizeof buffer, 0);
        if (received <= 0) return false;      // the browser closed an idle connection
        data.append(buffer, received);
    }
    request.form = parseFields(data.substr(headerEnd + 4, contentLength));
    return true;
}

static void sendAll(SOCKET client, const string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        int n = send(client, data.data() + sent, (int)min<size_t>(data.size() - sent, 65536), 0);
        if (n <= 0) return;
        sent += (size_t)n;
    }
}

static void handleClient(SOCKET client) {
#ifdef _WIN32
    DWORD timeout = 15000;
#else
    timeval timeout{15, 0};
#endif
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof timeout);

    Request request;
    Response response;
    int problem = 0;
    if (!readRequest(client, request, problem)) {
        if (!problem) { closesocket(client); return; }
        response = toResponse({problem, "{\"error\":\"Bad request.\"}"});
    } else try {
        vector<string> parts = splitPath(request.path);
        bool isApi = !parts.empty() && parts[0] == "api";
        // Another web site open in the same browser must not be able to rent or return things.
        bool sameSite = request.origin == "http://" + request.host || request.origin == "https://" + request.host;
        if (request.method == "POST" && !request.origin.empty() && !sameSite) {
            response = toResponse({403, "{\"error\":\"Requests from other sites are not allowed.\"}"});
        } else if (isApi) {
            response = routeApi(request, parts);
        } else if (request.method == "GET") {
            response = serveFile(request.path);
        } else {
            response = toResponse({405, "{\"error\":\"Method not allowed.\"}"});
        }
    } catch (const exception&) {
        // A strange request must never bring the whole program down.
        response = toResponse({500, "{\"error\":\"Something went wrong on the server.\"}"});
    }

    // Over HTTPS the browser must never send the session cookie on a plain connection.
    if (request.https) {
        size_t at = response.extraHeaders.find("; HttpOnly");
        if (at != string::npos) response.extraHeaders.insert(at, "; Secure");
    }

    string head = "HTTP/1.1 " + to_string(response.status) + " " + statusText(response.status) + "\r\n";
    head += "Content-Type: " + response.type + "\r\n";
    head += "Content-Length: " + to_string(response.body.size()) + "\r\n";
    head += "X-Content-Type-Options: nosniff\r\n";
    head += response.extraHeaders;
    head += "Connection: close\r\n\r\n";
    sendAll(client, head + response.body);
    shutdown(client, SD_SEND);
    closesocket(client);
}

// The web folder sits next to the program, or one or two levels above it.
static fs::path findWebFolder(const char* programPath) {
    error_code error;
    vector<fs::path> starts = {fs::current_path()};
    fs::path program = fs::absolute(programPath, error).parent_path();
    starts.push_back(program);
    starts.push_back(program.parent_path());
    starts.push_back(program.parent_path().parent_path());
    for (const fs::path& start : starts)
        if (fs::is_regular_file(start / "web" / "index.html", error)) return start / "web";
    return {};
}

// ---------- main ----------

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#else
    signal(SIGPIPE, SIG_IGN);    // a browser that hangs up must not stop the server
#endif

    int port = 8080;
    bool openBrowser = true;
    for (int i = 1; i < argc; i++) {
        string argument = argv[i];
        if (argument == "--no-open") openBrowser = false;
        else if (!parseInt(argument, port) || port < 1 || port > 65535) {
            cout << "Usage: rental [port] [--no-open]" << endl;
            return 1;
        }
    }

    webFolder = findWebFolder(argv[0]);
    if (webFolder.empty()) {
        cout << "Cannot find the web folder. Run the program from the project folder." << endl;
        return 1;
    }

    // rental.db lives next to the web folder, so it is the same file wherever the program starts from.
    string databasePath = (webFolder.parent_path() / "rental.db").u8string();
    if (sqlite3_open(databasePath.c_str(), &db) != SQLITE_OK) {
        cout << "Cannot open database: " << sqlite3_errmsg(db) << endl;
        return 1;
    }
    setupDatabase();

#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Cannot start networking." << endl;
        return 1;
    }
#endif

    SOCKET server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    int on = 1;
#ifdef _WIN32
    setsockopt(server, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&on, sizeof on);
#else
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, (const char*)&on, sizeof on);
#endif

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons((u_short)port);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);   // this computer only

    if (bind(server, (sockaddr*)&address, sizeof address) != 0 || listen(server, SOMAXCONN) != 0) {
        cout << "Port " << port << " is busy. Try another one: rental " << (port + 1) << endl;
        return 1;
    }

    string url = "http://127.0.0.1:" + to_string(port) + "/";
    cout << "RENTAL is running at " << url << "\nPress Ctrl+C to stop." << endl;
#ifdef _WIN32
    if (openBrowser) ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
    (void)openBrowser;
#endif

    while (true) {
        SOCKET client = accept(server, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            this_thread::sleep_for(chrono::milliseconds(50));   // e.g. too many open connections
            continue;
        }
        thread(handleClient, client).detach();
    }
}
