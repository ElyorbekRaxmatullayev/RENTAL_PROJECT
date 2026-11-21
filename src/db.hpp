// db.hpp - a thin layer over SQLite: one connection, prepared statements, JSON output.
#pragma once

#include <string>
#include <vector>

// Teams with the normal SQLite amalgamation get <sqlite3.h>.
// On Windows the same API ships with the system as winsqlite3, so nothing has to be installed.
#if __has_include(<sqlite3.h>)
#include <sqlite3.h>
#else
#include <winsqlite/winsqlite3.h>
#endif

extern sqlite3* db;

// One value to bind to a "?" in a statement. Values are never glued into the SQL text.
struct Param {
    enum Kind { Integer, Text, Null } kind;
    long long number = 0;
    std::string text;

    Param(int v) : kind(Integer), number(v) {}
    Param(long long v) : kind(Integer), number(v) {}
    Param(const std::string& v) : kind(Text), text(v) {}
    Param(const char* v) : kind(Text), text(v) {}
    static Param none() { Param p(0); p.kind = Null; return p; }
};
using Params = std::vector<Param>;

// Run an SQL command that returns no rows. Returns false on a database error.
bool runSql(const std::string& sql, const Params& params = {});

// Number of rows changed by the last command.
int changedRows();
long long lastInsertId();

// First column of the first row, or fallback when there is no row.
long long queryInt(const std::string& sql, const Params& params = {}, long long fallback = 0);
std::string queryText(const std::string& sql, const Params& params = {});

// Run a SELECT and return its rows as a JSON array of objects, named after the columns.
std::string queryJson(const std::string& sql, const Params& params = {});

// Run a SELECT and return the first row as a JSON object, or "null".
std::string queryOneJson(const std::string& sql, const Params& params = {});

// Run a SELECT and return the rows as text cells (used by the CSV export).
std::vector<std::vector<std::string>> queryRows(const std::string& sql, const Params& params = {});

// Quote a string for JSON output.
std::string jsonString(const std::string& text);

// Create or upgrade the tables and add the starter data once.
void setupDatabase();
