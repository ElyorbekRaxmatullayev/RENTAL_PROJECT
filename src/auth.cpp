// auth.cpp - accounts and sessions.
//
// Passwords are never stored. Only a salted PBKDF2-SHA256 hash is kept, made by a
// standard library: Windows CNG on Windows, OpenSSL on Linux. A session is a long
// random token kept in an HttpOnly cookie; the database stores only the token's hash.
//
// AI acknowledgement: parts of this file were polished with help from an AI assistant
// (Claude, by Anthropic): readability, comments and small corrections. The team reviewed
// every change and can explain all of the code.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#else
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

#include "auth.hpp"

#include <cctype>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "db.hpp"

using namespace std;

const int HASH_ROUNDS = 600000;
const size_t MIN_PASSWORD = 8;
const size_t MAX_PASSWORD = 128;
const size_t MAX_NAME = 80;
const int SESSION_DAYS = 14;

// ---------- cryptography ----------

static string toHex(const unsigned char* bytes, size_t size) {
    static const char digits[] = "0123456789abcdef";
    string out;
    for (size_t i = 0; i < size; i++) {
        out += digits[bytes[i] >> 4];
        out += digits[bytes[i] & 15];
    }
    return out;
}

#ifndef _WIN32

static string randomHex(int size) {
    vector<unsigned char> bytes(size);
    if (RAND_bytes(bytes.data(), size) != 1) throw runtime_error("random generator failed");
    return toHex(bytes.data(), size);
}

static string pbkdf2(const string& password, const string& salt, int rounds) {
    unsigned char key[32];
    int ok = PKCS5_PBKDF2_HMAC(password.data(), (int)password.size(),
                               reinterpret_cast<const unsigned char*>(salt.data()), (int)salt.size(),
                               rounds, EVP_sha256(), sizeof key, key);
    if (ok != 1) throw runtime_error("hash failed");
    return toHex(key, sizeof key);
}

static string sha256(const string& text) {
    unsigned char digest[32];
    if (EVP_Digest(text.data(), text.size(), digest, nullptr, EVP_sha256(), nullptr) != 1)
        throw runtime_error("hash failed");
    return toHex(digest, sizeof digest);
}

#else

static string randomHex(int size) {
    vector<unsigned char> bytes(size);
    if (!BCRYPT_SUCCESS(BCryptGenRandom(nullptr, bytes.data(), (ULONG)size, BCRYPT_USE_SYSTEM_PREFERRED_RNG)))
        throw runtime_error("random generator failed");
    return toHex(bytes.data(), size);
}

static string pbkdf2(const string& password, const string& salt, int rounds) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    unsigned char key[32];
    NTSTATUS opened = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG);
    if (!BCRYPT_SUCCESS(opened)) throw runtime_error("hash unavailable");
    NTSTATUS derived = BCryptDeriveKeyPBKDF2(
        algorithm,
        reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())), (ULONG)password.size(),
        reinterpret_cast<PUCHAR>(const_cast<char*>(salt.data())), (ULONG)salt.size(),
        rounds, key, sizeof key, 0);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (!BCRYPT_SUCCESS(derived)) throw runtime_error("hash failed");
    return toHex(key, sizeof key);
}

static string sha256(const string& text) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    unsigned char digest[32];
    NTSTATUS opened = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    if (!BCRYPT_SUCCESS(opened)) throw runtime_error("hash unavailable");
    NTSTATUS hashed = BCryptHash(
        algorithm, nullptr, 0,
        reinterpret_cast<PUCHAR>(const_cast<char*>(text.data())), (ULONG)text.size(),
        digest, sizeof digest);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (!BCRYPT_SUCCESS(hashed)) throw runtime_error("hash failed");
    return toHex(digest, sizeof digest);
}

#endif

// Stored as rounds$salt$hash, so the number of rounds can grow later.
static string hashPassword(const string& password) {
    string salt = randomHex(16);
    return to_string(HASH_ROUNDS) + "$" + salt + "$" + pbkdf2(password, salt, HASH_ROUNDS);
}

// Compares every character, so the time taken reveals nothing about the hash.
static bool sameText(const string& a, const string& b) {
    if (a.size() != b.size()) return false;
    unsigned char difference = 0;
    for (size_t i = 0; i < a.size(); i++) difference |= (unsigned char)(a[i] ^ b[i]);
    return difference == 0;
}

static bool checkPassword(const string& password, const string& stored) {
    size_t first = stored.find('$');
    size_t second = first == string::npos ? string::npos : stored.find('$', first + 1);
    if (second == string::npos) return false;
    int rounds = 0;
    if (!parseInt(stored.substr(0, first), rounds) || rounds < 1) return false;
    return sameText(pbkdf2(password, stored.substr(first + 1, second - first - 1), rounds), stored.substr(second + 1));
}

// ---------- sessions ----------

static string sessionCookie(const string& token, int maxAge) {
    return "session=" + token + "; HttpOnly; SameSite=Strict; Path=/; Max-Age=" + to_string(maxAge);
}

static string startSession(int personId) {
    runSql("DELETE FROM sessions WHERE expires_at < datetime('now');");
    string token = randomHex(32);
    runSql("INSERT INTO sessions (token_hash, person_id, expires_at)"
           " VALUES (?, ?, datetime('now', '+' || ? || ' days'));",
           {sha256(token), personId, SESSION_DAYS});
    return token;
}

static string userJson(int id) {
    return queryOneJson("SELECT id, name, student_id, is_admin, balance FROM people WHERE id = ?;", {id});
}

bool userFromToken(const string& token, User& user) {
    if (token.empty()) return false;
    auto rows = queryRows(
        "SELECT p.id, p.name, p.student_id, p.is_admin FROM sessions s JOIN people p ON p.id = s.person_id"
        " WHERE s.token_hash = ? AND s.expires_at > datetime('now');",
        {sha256(token)});
    if (rows.empty()) return false;
    parseInt(rows[0][0], user.id);
    user.name = rows[0][1];
    user.studentId = rows[0][2];
    user.admin = rows[0][3] == "1";
    return true;
}

// ---------- register, sign in, sign out ----------

static bool isStudentId(const string& text) {
    if (text.size() != 6) return false;
    for (unsigned char c : text)
        if (!isdigit(c)) return false;
    return true;
}

static Result signedIn(int personId) {
    Result result;
    result.body = "{\"user\":" + userJson(personId) + "}";
    result.cookie = sessionCookie(startSession(personId), SESSION_DAYS * 24 * 60 * 60);
    return result;
}

Result registerUser(const Fields& form) {
    string name = trim(field(form, "name"));
    string studentId = trim(field(form, "student_id"));
    string password = field(form, "password");

    if (name.empty()) return fail(400, "Enter your name.");
    if (name.size() > MAX_NAME) return fail(400, "That name is too long.");
    if (!isStudentId(studentId)) return fail(400, "A student ID has 6 digits.");
    if (password.size() < MIN_PASSWORD) return fail(400, "Use at least 8 characters for the password.");
    if (password.size() > MAX_PASSWORD) return fail(400, "That password is too long.");
    if (queryInt("SELECT COUNT(*) FROM people WHERE student_id = ?;", {studentId}))
        return fail(409, "That student ID already has an account.");

    // The first person to register runs the desk.
    int admin = queryInt("SELECT COUNT(*) FROM people WHERE password IS NOT NULL;") == 0 ? 1 : 0;
    if (!runSql("INSERT INTO people (name, student_id, password, is_admin, joined_on) VALUES (?, ?, ?, ?, today());",
                {name, studentId, hashPassword(password), admin}))
        return fail(500, "The account could not be saved.");
    return signedIn((int)lastInsertId());
}

Result loginUser(const Fields& form) {
    string studentId = trim(field(form, "student_id"));
    string password = field(form, "password");
    const string wrong = "That student ID or password is not right.";
    if (password.size() > MAX_PASSWORD) return fail(401, wrong);

    auto rows = queryRows("SELECT id, password FROM people WHERE student_id = ? AND password IS NOT NULL;", {studentId});
    if (rows.empty()) {
        // Do the same work as a real check, so timing does not reveal which IDs exist.
        pbkdf2(password, "no-such-account", HASH_ROUNDS);
        return fail(401, wrong);
    }
    if (!checkPassword(password, rows[0][1])) return fail(401, wrong);

    int id = 0;
    parseInt(rows[0][0], id);
    return signedIn(id);
}

Result logoutUser(const string& token) {
    if (!token.empty()) runSql("DELETE FROM sessions WHERE token_hash = ?;", {sha256(token)});
    Result result;
    result.body = "{\"ok\":true}";
    result.cookie = sessionCookie("", 0);
    return result;
}

Result currentUser(const string& token) {
    User user;
    string json = userFromToken(token, user) ? userJson(user.id) : "null";
    long long accounts = queryInt("SELECT COUNT(*) FROM people WHERE password IS NOT NULL;");
    return {200, "{\"user\":" + json + ",\"hasAccounts\":" + (accounts ? "true" : "false") + "}"};
}

// ---------- profile ----------

Result renameUser(const Fields& form, const User& user) {
    string name = trim(field(form, "name"));
    if (name.empty()) return fail(400, "Enter your name.");
    if (name.size() > MAX_NAME) return fail(400, "That name is too long.");
    runSql("UPDATE people SET name = ? WHERE id = ?;", {name, user.id});
    return {200, "{\"ok\":true,\"message\":\"Name saved.\",\"user\":" + userJson(user.id) + "}"};
}

// A new password signs the account out everywhere except here.
Result changePassword(const Fields& form, const User& user, const string& token) {
    string current = field(form, "current");
    string next = field(form, "password");
    string stored = queryText("SELECT password FROM people WHERE id = ?;", {user.id});
    if (current.size() > MAX_PASSWORD || !checkPassword(current, stored)) return fail(400, "Your current password is not right.");
    if (next.size() < MIN_PASSWORD) return fail(400, "Use at least 8 characters for the new password.");
    if (next.size() > MAX_PASSWORD) return fail(400, "That password is too long.");
    if (next == current) return fail(400, "The new password is the same as the old one.");
    runSql("UPDATE people SET password = ? WHERE id = ?;", {hashPassword(next), user.id});
    runSql("DELETE FROM sessions WHERE person_id = ? AND token_hash <> ?;", {user.id, sha256(token)});
    return {200, "{\"ok\":true,\"message\":\"Password changed. Other devices are signed out.\"}"};
}
