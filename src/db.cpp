// db.cpp - SQLite helpers, the schema and the starter data.
//
// AI acknowledgement: parts of this file were polished with help from an AI assistant
// (Claude, by Anthropic): readability, comments and small corrections. The team reviewed
// every change and can explain all of the code.
#include "db.hpp"

#include <cstdio>
#include <ctime>
#include <iostream>

using namespace std;

sqlite3* db = nullptr;

// ---------- small helpers ----------

static sqlite3_stmt* prepare(const string& sql, const Params& params) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        cout << "Database error: " << sqlite3_errmsg(db) << endl;
        return nullptr;
    }
    int index = 1;
    for (const Param& p : params) {
        if (p.kind == Param::Integer) sqlite3_bind_int64(stmt, index, p.number);
        else if (p.kind == Param::Text) sqlite3_bind_text(stmt, index, p.text.c_str(), -1, SQLITE_TRANSIENT);
        else sqlite3_bind_null(stmt, index);
        index++;
    }
    return stmt;
}

bool runSql(const string& sql, const Params& params) {
    sqlite3_stmt* stmt = prepare(sql, params);
    if (!stmt) return false;
    int result = sqlite3_step(stmt);
    if (result != SQLITE_DONE && result != SQLITE_ROW) {
        cout << "Database error: " << sqlite3_errmsg(db) << endl;
        sqlite3_finalize(stmt);
        return false;
    }
    sqlite3_finalize(stmt);
    return true;
}

int changedRows() { return sqlite3_changes(db); }
long long lastInsertId() { return sqlite3_last_insert_rowid(db); }

long long queryInt(const string& sql, const Params& params, long long fallback) {
    sqlite3_stmt* stmt = prepare(sql, params);
    if (!stmt) return fallback;
    long long value = fallback;
    if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_type(stmt, 0) != SQLITE_NULL)
        value = sqlite3_column_int64(stmt, 0);
    sqlite3_finalize(stmt);
    return value;
}

string queryText(const string& sql, const Params& params) {
    sqlite3_stmt* stmt = prepare(sql, params);
    if (!stmt) return "";
    string value;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char* text = sqlite3_column_text(stmt, 0);
        if (text) value = reinterpret_cast<const char*>(text);
    }
    sqlite3_finalize(stmt);
    return value;
}

string jsonString(const string& text) {
    string out = "\"";
    for (unsigned char c : text) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buffer[8];
                    snprintf(buffer, sizeof buffer, "\\u%04x", c);
                    out += buffer;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out + "\"";
}

static string rowToJson(sqlite3_stmt* stmt) {
    string row = "{";
    int columns = sqlite3_column_count(stmt);
    for (int i = 0; i < columns; i++) {
        if (i) row += ",";
        row += jsonString(sqlite3_column_name(stmt, i)) + ":";
        switch (sqlite3_column_type(stmt, i)) {
            case SQLITE_INTEGER: row += to_string(sqlite3_column_int64(stmt, i)); break;
            case SQLITE_FLOAT:   row += to_string(sqlite3_column_double(stmt, i)); break;
            case SQLITE_NULL:    row += "null"; break;
            default: row += jsonString(reinterpret_cast<const char*>(sqlite3_column_text(stmt, i)));
        }
    }
    return row + "}";
}

string queryJson(const string& sql, const Params& params) {
    sqlite3_stmt* stmt = prepare(sql, params);
    if (!stmt) return "[]";
    string out = "[";
    bool first = true;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first) out += ",";
        out += rowToJson(stmt);
        first = false;
    }
    sqlite3_finalize(stmt);
    return out + "]";
}

string queryOneJson(const string& sql, const Params& params) {
    sqlite3_stmt* stmt = prepare(sql, params);
    if (!stmt) return "null";
    string out = "null";
    if (sqlite3_step(stmt) == SQLITE_ROW) out = rowToJson(stmt);
    sqlite3_finalize(stmt);
    return out;
}

vector<vector<string>> queryRows(const string& sql, const Params& params) {
    vector<vector<string>> rows;
    sqlite3_stmt* stmt = prepare(sql, params);
    if (!stmt) return rows;
    int columns = sqlite3_column_count(stmt);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        vector<string> row;
        for (int i = 0; i < columns; i++) {
            const unsigned char* text = sqlite3_column_text(stmt, i);
            row.push_back(text ? reinterpret_cast<const char*>(text) : "");
        }
        rows.push_back(row);
    }
    sqlite3_finalize(stmt);
    return rows;
}

// ---------- database setup ----------

// SQL function today(): the local date. The SQLite built into Windows has no
// 'localtime' modifier, so C++ supplies the date instead.
static void SQLITE_CALLBACK todayFunction(sqlite3_context* context, int, sqlite3_value**) {
    time_t now = time(nullptr);
    tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[16];
    strftime(text, sizeof text, "%Y-%m-%d", &local);
    sqlite3_result_text(context, text, -1, SQLITE_TRANSIENT);
}

// Adds a column to an existing table if it is missing, so a rental.db made by
// the old console program keeps working.
static bool ensureColumn(const string& table, const string& column, const string& definition) {
    if (queryInt("SELECT COUNT(*) FROM pragma_table_info(?) WHERE name = ?;", {table, column})) return false;
    return runSql("ALTER TABLE " + table + " ADD COLUMN " + column + " " + definition + ";");
}

struct StarterRental { int item, person, startAgo, days, returnedAgo; };  // returnedAgo < 0 means still out

static void addStarterData() {
    // The first eight are the starter items of the console program, in the same order.
    runSql("INSERT INTO items (name, category, price_per_day) VALUES"
           "('Dell XPS 13 laptop',   'Laptop',        60000),"
           "('HP ProBook laptop',    'Laptop',        45000),"
           "('Winter jacket (M)',    'Clothes',       15000),"
           "('Formal suit (L)',      'Clothes',       30000),"
           "('Denim jeans (32)',     'Clothes',       10000),"
           "('Canon DSLR camera',    'Electronics',   70000),"
           "('Projector',            'Electronics',   55000),"
           "('Digital oscilloscope', 'Lab equipment', 80000),"
           "('Camera tripod',        'Electronics',   15000),"
           "('Lab coat (M)',         'Clothes',        8000),"
           "('Student microscope',   'Lab equipment', 40000),"
           "('Portable speaker',     'Electronics',   20000);");

    runSql("INSERT INTO people (name, student_id, balance) VALUES"
           "('Madina Karimova', '260114', 200000),"
           "('Jasur Toshmatov', '260187', 150000),"
           "('Nodira Yusupova', '260226', 300000),"
           "('Bekzod Aliyev',   '260342', 100000);");

    // Sample history, written relative to today so the screens always look current.
    const StarterRental rentals[] = {
        {7, 3, 62, 2, 60}, {1, 1, 58, 7, 50}, {4, 2, 55, 1, 54}, {6, 4, 52, 3, 49}, {8, 1, 47, 5, 42},
        {3, 3, 45, 10, 33}, {2, 4, 41, 6, 35}, {9, 2, 39, 3, 36}, {7, 1, 34, 1, 33}, {6, 2, 31, 4, 26},
        {11, 3, 29, 5, 24}, {4, 4, 26, 2, 24}, {1, 2, 24, 5, 17}, {5, 1, 21, 3, 18}, {12, 4, 19, 2, 17},
        {8, 3, 17, 4, 13}, {7, 2, 13, 2, 11}, {10, 1, 11, 7, 4},  {6, 3, 10, 3, 7},  {2, 2, 8, 4, 3},
        // still out: one overdue, the rest due in the coming days
        {6, 2, 6, 4, -1}, {1, 1, 4, 7, -1}, {4, 3, 2, 3, -1}, {11, 4, 3, 5, -1}, {3, 1, 1, 9, -1},
    };
    runSql("BEGIN;");
    for (const StarterRental& r : rentals) {
        string startDate = "date(today(),'-" + to_string(r.startAgo) + " days')";
        string dueDate = "date(today(),'" + to_string(r.days - r.startAgo) + " days')";
        if (r.returnedAgo < 0) {
            runSql("INSERT INTO rentals (item_id, person_id, start_date, due_date, price_per_day, paid) "
                   "SELECT id, ?, " + startDate + ", " + dueDate + ", price_per_day, price_per_day * ? FROM items WHERE id = ?;",
                   {r.person, r.days, r.item});
            runSql("UPDATE items SET rented = 1 WHERE id = ?;", {r.item});
        } else {
            string returnedDate = "date(today(),'-" + to_string(r.returnedAgo) + " days')";
            int usedDays = r.startAgo - r.returnedAgo;
            int lateDays = usedDays > r.days ? usedDays - r.days : 0;
            int chargedDays = usedDays - lateDays;
            if (chargedDays < 1) chargedDays = 1;
            runSql("INSERT INTO rentals (item_id, person_id, start_date, due_date, returned_date, price_per_day, total) "
                   "SELECT id, ?, " + startDate + ", " + dueDate + ", " + returnedDate + ", price_per_day, "
                   "price_per_day * ? + price_per_day * ? * 3 / 2 FROM items WHERE id = ?;",
                   {r.person, chargedDays, lateDays, r.item});
        }
    }
    runSql("UPDATE rentals SET paid = total WHERE total IS NOT NULL;");
    runSql("COMMIT;");
}

// Sample ratings for the sample people, so the catalogue shows what ratings look like.
static void addStarterRatings() {
    runSql("UPDATE rentals SET rating = 3 + (id * 7) % 3,"
           " review = CASE id % 4 WHEN 0 THEN 'Worked perfectly.' WHEN 1 THEN 'Clean and ready on time.'"
           " WHEN 3 THEN 'Good value for a few days.' END"
           " WHERE returned_date IS NOT NULL AND person_id IN (SELECT id FROM people WHERE password IS NULL);");
}

void setupDatabase() {
    sqlite3_create_function_v2(db, "today", 0, SQLITE_UTF8, nullptr, todayFunction, nullptr, nullptr, nullptr);

    // Same items table as the console program: rented 0 = available, 1 = rented.
    runSql("CREATE TABLE IF NOT EXISTS items ("
           "id INTEGER PRIMARY KEY AUTOINCREMENT,"
           "name TEXT NOT NULL,"
           "category TEXT NOT NULL,"
           "rented INTEGER NOT NULL DEFAULT 0);");

    ensureColumn("items", "price_per_day", "INTEGER NOT NULL DEFAULT 20000");
    ensureColumn("items", "retired", "INTEGER NOT NULL DEFAULT 0");
    ensureColumn("items", "owner_id", "INTEGER REFERENCES people(id)");  // NULL = the rental desk's own item
    ensureColumn("items", "held_for", "INTEGER REFERENCES people(id)");  // reserved for this person ...
    ensureColumn("items", "held_until", "TEXT");                          // ... up to and including this date

    runSql("CREATE TABLE IF NOT EXISTS people ("
           "id INTEGER PRIMARY KEY AUTOINCREMENT,"
           "name TEXT NOT NULL,"
           "student_id TEXT NOT NULL UNIQUE);");
    ensureColumn("people", "password", "TEXT");                          // salted hash; NULL = cannot sign in
    ensureColumn("people", "is_admin", "INTEGER NOT NULL DEFAULT 0");
    ensureColumn("people", "balance", "INTEGER NOT NULL DEFAULT 0");     // so'm
    ensureColumn("people", "joined_on", "TEXT");                          // NULL for sample people

    runSql("CREATE TABLE IF NOT EXISTS movements ("                      // every change of a balance
           "id INTEGER PRIMARY KEY AUTOINCREMENT,"
           "person_id INTEGER NOT NULL REFERENCES people(id),"
           "amount INTEGER NOT NULL,"
           "note TEXT NOT NULL,"
           "created_on TEXT NOT NULL);");

    runSql("CREATE TABLE IF NOT EXISTS sessions ("
           "token_hash TEXT PRIMARY KEY,"
           "person_id INTEGER NOT NULL REFERENCES people(id),"
           "expires_at TEXT NOT NULL);");

    runSql("CREATE TABLE IF NOT EXISTS rentals ("
           "id INTEGER PRIMARY KEY AUTOINCREMENT,"
           "item_id INTEGER NOT NULL REFERENCES items(id),"
           "person_id INTEGER NOT NULL REFERENCES people(id),"
           "start_date TEXT NOT NULL,"
           "due_date TEXT NOT NULL,"
           "returned_date TEXT,"
           "price_per_day INTEGER NOT NULL,"
           "total INTEGER);");
    ensureColumn("rentals", "paid", "INTEGER NOT NULL DEFAULT 0");       // taken from the balance so far
    bool ratingsAreNew = ensureColumn("rentals", "rating", "INTEGER");   // 1 to 5, NULL = not rated yet
    ensureColumn("rentals", "review", "TEXT");
    ensureColumn("rentals", "demo", "INTEGER NOT NULL DEFAULT 0");       // made by a demo scenario

    runSql("CREATE TABLE IF NOT EXISTS favourites ("                     // the heart on an item
           "person_id INTEGER NOT NULL REFERENCES people(id),"
           "item_id INTEGER NOT NULL REFERENCES items(id),"
           "PRIMARY KEY (person_id, item_id));");

    runSql("CREATE TABLE IF NOT EXISTS waitlist ("                       // people waiting for an item that is out
           "id INTEGER PRIMARY KEY AUTOINCREMENT,"                       // the order of the queue
           "item_id INTEGER NOT NULL REFERENCES items(id),"
           "person_id INTEGER NOT NULL REFERENCES people(id),"
           "joined_on TEXT NOT NULL,"
           "UNIQUE (item_id, person_id));");

    runSql("CREATE TABLE IF NOT EXISTS seen_notices ("                   // notifications already opened
           "person_id INTEGER NOT NULL REFERENCES people(id),"
           "notice_key TEXT NOT NULL,"
           "PRIMARY KEY (person_id, notice_key));");

    // Starter data goes in only once, when the database is new.
    if (queryInt("SELECT COUNT(*) FROM items;") == 0) addStarterData();
    if (ratingsAreNew) addStarterRatings();
}
