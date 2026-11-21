// rental.cpp - the rental rules. The web page only displays what this file decides.
#include "rental.hpp"

#include <vector>

#include "db.hpp"

using namespace std;

const int MAX_DAYS = 60;
const int MAX_PRICE = 100000000;
const int MAX_TOP_UP = 50000000;
const long long MAX_BALANCE = 1000000000;
const size_t MAX_TEXT = 80;

// A late day costs one and a half normal days.
static const char* const LATE_RATE = "3 / 2";

static const char* const TODAY = "today()";

// ---------- input checks ----------

bool parseInt(const string& text, int& value) {
    try {
        size_t used = 0;
        int number = stoi(text, &used);
        if (used != text.size()) return false;   // e.g. "12abc"
        value = number;
        return true;
    } catch (...) {
        return false;                            // e.g. "abc" or a huge number
    }
}

string field(const Fields& fields, const string& name) {
    auto it = fields.find(name);
    return it == fields.end() ? "" : it->second;
}

string trim(string text) {
    const char* blanks = " \t\r\n";
    size_t first = text.find_first_not_of(blanks);
    if (first == string::npos) return "";
    return text.substr(first, text.find_last_not_of(blanks) - first + 1);
}

Result fail(int status, const string& message) {
    return {status, "{\"error\":" + jsonString(message) + "}"};
}

static Result done(const string& message) {
    return {200, "{\"ok\":true,\"message\":" + jsonString(message) + "}"};
}

// The manager sees everything; everyone else only their own money and history.
static Param isAdmin(const User& user) { return Param(user.admin ? 1 : 0); }

static bool readDays(const Fields& fields, int& days) {
    return parseInt(field(fields, "days"), days) && days >= 1 && days <= MAX_DAYS;
}

// ---------- SQL shared by several screens ----------

// Money still owed on a rental that is out: today counts as a used day, the
// first day is always charged, and late days cost LATE_RATE of a normal day.
static string runningCostSql() {
    string t = TODAY;
    string used = "MAX(1, CAST(julianday(" + t + ") - julianday(r.start_date) AS INTEGER))";
    string late = "MAX(0, CAST(julianday(" + t + ") - julianday(r.due_date) AS INTEGER))";
    return "((" + used + " - " + late + ") * r.price_per_day + " + late + " * r.price_per_day * " + LATE_RATE + ")";
}

static string activeRentalColumns(bool withCost) {
    string t = TODAY;
    string columns =
        "r.id AS rental_id, i.id AS item_id, i.name AS item, i.category, r.price_per_day,"
        " p.id AS person_id, p.name AS person,"
        " r.start_date, r.due_date,"
        " CAST(julianday(r.due_date) - julianday(" + t + ") AS INTEGER) AS days_left";
    if (withCost) columns += ", " + runningCostSql() + " AS cost_so_far";
    return columns;
}

static const char* const ACTIVE_FROM =
    " FROM rentals r JOIN items i ON i.id = r.item_id JOIN people p ON p.id = r.person_id"
    " WHERE r.returned_date IS NULL";

// ---------- items ----------

Result listItems(const Fields& query) {
    string t = TODAY;
    string sql =
        "SELECT i.id, i.name, i.category, i.rented, i.price_per_day,"
        " p.name AS holder, r.person_id AS holder_id, r.due_date,"
        " CAST(julianday(r.due_date) - julianday(" + t + ") AS INTEGER) AS days_left,"
        " (SELECT COUNT(*) FROM rentals x WHERE x.item_id = i.id) AS times_rented,"
        " (SELECT ROUND(AVG(x.rating), 1) FROM rentals x WHERE x.item_id = i.id) AS rating,"
        " (SELECT COUNT(x.rating) FROM rentals x WHERE x.item_id = i.id) AS ratings"
        " FROM items i"
        " LEFT JOIN rentals r ON r.item_id = i.id AND r.returned_date IS NULL"
        " LEFT JOIN people p ON p.id = r.person_id"
        " WHERE i.retired = 0";
    Params params;

    string status = field(query, "status");
    if (status == "free") sql += " AND i.rented = 0";
    else if (status == "out") sql += " AND i.rented = 1";

    string category = field(query, "category");
    if (!category.empty()) { sql += " AND i.category = ?"; params.push_back(category); }

    string search = trim(field(query, "q"));
    if (!search.empty()) { sql += " AND i.name LIKE ?"; params.push_back("%" + search + "%"); }

    string sort = field(query, "sort");
    if (sort == "price") sql += " ORDER BY i.price_per_day, i.id";
    else if (sort == "price-desc") sql += " ORDER BY i.price_per_day DESC, i.id";
    else if (sort == "name") sql += " ORDER BY i.name COLLATE NOCASE";
    else if (sort == "popular") sql += " ORDER BY times_rented DESC, i.id";
    else if (sort == "rating") sql += " ORDER BY rating IS NULL, rating DESC, ratings DESC, i.id";
    else sql += " ORDER BY i.id";

    string body = "{\"items\":" + queryJson(sql, params);
    body += ",\"counts\":" + queryOneJson(
        "SELECT COUNT(*) AS total, COALESCE(SUM(rented = 0), 0) AS free, COALESCE(SUM(rented = 1), 0) AS out"
        " FROM items WHERE retired = 0;");
    body += ",\"categories\":" + queryJson(
        "SELECT category, COUNT(*) AS items FROM items WHERE retired = 0 GROUP BY category ORDER BY category;");
    return {200, body + "}"};
}

Result itemDetail(int id, const User& user) {
    string item = queryOneJson(
        "SELECT i.id, i.name, i.category, i.rented, i.price_per_day, i.retired,"
        " (SELECT COUNT(*) FROM rentals x WHERE x.item_id = i.id) AS times_rented,"
        " (SELECT ROUND(AVG(x.rating), 1) FROM rentals x WHERE x.item_id = i.id) AS rating,"
        " (SELECT COUNT(x.rating) FROM rentals x WHERE x.item_id = i.id) AS ratings,"
        " CASE WHEN ? THEN (SELECT COALESCE(SUM(x.total), 0) FROM rentals x WHERE x.item_id = i.id) END AS earned"
        " FROM items i WHERE i.id = ?;", {isAdmin(user), id});
    if (item == "null") return fail(404, "That item does not exist.");

    string current = queryOneJson("SELECT " + activeRentalColumns(user.admin) + ACTIVE_FROM + " AND i.id = ?;", {id});
    string past = queryJson(
        "SELECT r.id, p.name AS person, r.start_date, r.due_date, r.returned_date, r.total"
        " FROM rentals r JOIN people p ON p.id = r.person_id"
        " WHERE r.item_id = ? AND r.returned_date IS NOT NULL AND (? OR r.person_id = ?)"
        " ORDER BY r.returned_date DESC, r.id DESC LIMIT 6;", {id, isAdmin(user), user.id});
    string reviews = queryJson(
        "SELECT r.id, p.name AS person, r.rating, r.review, r.returned_date"
        " FROM rentals r JOIN people p ON p.id = r.person_id"
        " WHERE r.item_id = ? AND r.rating IS NOT NULL"
        " ORDER BY r.returned_date DESC, r.id DESC LIMIT 5;", {id});
    return {200, "{\"item\":" + item + ",\"current\":" + current + ",\"past\":" + past + ",\"reviews\":" + reviews + "}"};
}

static bool readItemForm(const Fields& form, string& name, string& category, int& price, string& problem) {
    name = trim(field(form, "name"));
    category = trim(field(form, "category"));
    if (name.empty()) { problem = "Give the item a name."; return false; }
    if (category.empty()) { problem = "Choose a category."; return false; }
    if (name.size() > MAX_TEXT || category.size() > MAX_TEXT) { problem = "That text is too long."; return false; }
    if (!parseInt(field(form, "price"), price) || price < 0 || price > MAX_PRICE) {
        problem = "The price must be a whole number of so'm.";
        return false;
    }
    return true;
}

Result addItem(const Fields& form) {
    string name, category, problem;
    int price = 0;
    if (!readItemForm(form, name, category, price, problem)) return fail(400, problem);
    if (!runSql("INSERT INTO items (name, category, price_per_day) VALUES (?, ?, ?);", {name, category, price}))
        return fail(500, "The item could not be saved.");
    return done(name + " added to the catalogue.");
}

Result updateItem(int id, const Fields& form) {
    string name, category, problem;
    int price = 0;
    if (!readItemForm(form, name, category, price, problem)) return fail(400, problem);
    runSql("UPDATE items SET name = ?, category = ?, price_per_day = ? WHERE id = ? AND retired = 0;",
           {name, category, price, id});
    if (changedRows() != 1) return fail(404, "That item does not exist.");
    return done("Saved. Rentals already running keep their old price.");
}

// Items stay in the table so their history still adds up; they just leave the catalogue.
Result retireItem(int id) {
    runSql("UPDATE items SET retired = 1 WHERE id = ? AND rented = 0 AND retired = 0;", {id});
    if (changedRows() != 1) return fail(409, "Only an item that is back at the desk can be removed.");
    return done("Removed from the catalogue. Its history is kept.");
}

// ---------- rent, return, extend ----------

// ---------- money ----------

static string money(long long amount) {
    string digits = to_string(amount < 0 ? -amount : amount);
    for (int i = (int)digits.size() - 3; i > 0; i -= 3) digits.insert(i, ",");
    return (amount < 0 ? "-" : "") + digits + " so'm";
}

static long long balanceOf(long long person) {
    return queryInt("SELECT balance FROM people WHERE id = ?;", {person});
}

static void recordMovement(long long person, long long amount, const string& note) {
    runSql("INSERT INTO movements (person_id, amount, note, created_on) VALUES (?, ?, ?, today());",
           {person, amount, note});
}

// Add to a balance, or take from it with a negative amount. Late days may push it below zero.
static void moveMoney(long long person, long long amount, const string& note) {
    runSql("UPDATE people SET balance = balance + ? WHERE id = ?;", {amount, person});
    recordMovement(person, amount, note);
}

// Take money only if it is there. The WHERE clause does the check, like renting an item.
static bool takeMoney(long long person, long long amount, const string& note) {
    runSql("UPDATE people SET balance = balance - ? WHERE id = ? AND balance >= ?;", {amount, person, amount});
    if (changedRows() != 1) return false;
    recordMovement(person, -amount, note);
    return true;
}

// Money moved by a demo rental is labelled, so clearing the demo can undo it exactly.
static string demoPrefix(long long rentalId) {
    return queryInt("SELECT demo FROM rentals WHERE id = ?;", {rentalId}) ? "Demo: " : "";
}

static Result notEnoughMoney(long long needed, long long person) {
    return fail(402, "Not enough money. This costs " + money(needed) +
                     ", the balance is " + money(balanceOf(person)) + ".");
}

Result balanceScreen(const User& user) {
    string body = "{\"balance\":" + to_string(balanceOf(user.id));
    body += ",\"maxTopUp\":" + to_string(MAX_TOP_UP);
    body += ",\"movements\":" + queryJson(
        "SELECT id, amount, note, created_on FROM movements WHERE person_id = ?"
        " ORDER BY id DESC LIMIT 12;", {user.id});
    return {200, body + "}"};
}

Result topUp(const Fields& form, const User& user) {
    int amount = 0;
    if (!parseInt(field(form, "amount"), amount) || amount < 1 || amount > MAX_TOP_UP)
        return fail(400, "Enter a whole amount from 1 to " + money(MAX_TOP_UP) + ".");
    if (balanceOf(user.id) + amount > MAX_BALANCE)
        return fail(409, "The balance cannot go above " + money(MAX_BALANCE) + ".");
    moveMoney(user.id, amount, "Top-up");
    return {200, "{\"ok\":true,\"balance\":" + to_string(balanceOf(user.id)) +
                 ",\"message\":" + jsonString("Added " + money(amount) + " to your balance.") + "}"};
}

// ---------- rent, return, extend prices ----------

Result quote(const Fields& query, const User& user) {
    int id = 0, days = 0;
    if (!parseInt(field(query, "item"), id)) return fail(400, "Choose an item.");
    if (!readDays(query, days)) return fail(400, "Rent for 1 to 60 days.");

    int person = user.id;
    if (user.admin && !parseInt(field(query, "person"), person)) person = user.id;

    string body = queryOneJson(
        "SELECT price_per_day, ? AS days, price_per_day * ? AS total,"
        " price_per_day * " + string(LATE_RATE) + " AS late_per_day,"
        " date(today(), '+' || ? || ' days') AS due_date"
        " FROM items WHERE id = ? AND retired = 0;",
        {days, days, days, id});
    if (body == "null") return fail(404, "That item does not exist.");
    body.pop_back();     // add the renter's balance to the object
    return {200, body + ",\"balance\":" + to_string(balanceOf(person)) + "}"};
}

// Change the "rented" flag of one item. Works for both renting and returning.
// The WHERE clause checks the current state, so an item cannot be rented twice.
static bool changeRentedState(int id, int fromState, int toState) {
    runSql("UPDATE items SET rented = ? WHERE id = ? AND rented = ? AND retired = 0;", {toState, id, fromState});
    return changedRows() == 1;
}

Result rentItem(int id, const Fields& form, const User& user) {
    int person = user.id, days = 0;
    if (!readDays(form, days)) return fail(400, "Rent for 1 to 60 days.");

    // Only the desk manager may rent on someone else's behalf.
    string forPerson = field(form, "person");
    if (user.admin && !forPerson.empty()) {
        if (!parseInt(forPerson, person)) return fail(400, "Choose who is renting.");
        if (!queryInt("SELECT COUNT(*) FROM people WHERE id = ?;", {person}))
            return fail(404, "That person does not exist.");
    }

    long long price = queryInt("SELECT price_per_day FROM items WHERE id = ? AND rented = 0 AND retired = 0;", {id}, -1);
    if (price < 0) return fail(409, "Someone has already rented this item.");
    long long total = price * days;
    string itemName = queryText("SELECT name FROM items WHERE id = ?;", {id});

    // The whole rental is paid up front. Without the money nothing changes.
    runSql("BEGIN IMMEDIATE;");
    if (!takeMoney(person, total, "Rent: " + itemName)) {
        runSql("ROLLBACK;");
        return notEnoughMoney(total, person);
    }
    if (!changeRentedState(id, 0, 1)) {
        runSql("ROLLBACK;");
        return fail(409, "Someone has already rented this item.");
    }
    bool saved = runSql(
        "INSERT INTO rentals (item_id, person_id, start_date, due_date, price_per_day, paid)"
        " SELECT id, ?, today(), date(today(), '+' || ? || ' days'), price_per_day, ?"
        " FROM items WHERE id = ?;",
        {person, days, total, id});
    if (!saved) {
        runSql("ROLLBACK;");
        return fail(500, "The rental could not be saved.");
    }
    runSql("COMMIT;");
    return done("Done! The item is now in My things.");
}

Result returnItem(int id, const User& user) {
    long long holder = queryInt("SELECT person_id FROM rentals WHERE item_id = ? AND returned_date IS NULL;", {id}, -1);
    if (!user.admin && holder < 0) return fail(409, "This item is not out right now.");
    if (!user.admin && holder != user.id) return fail(403, "Only the person who rented this item can return it.");

    long long cost = queryInt(
        "SELECT " + runningCostSql() + " FROM rentals r WHERE r.item_id = ? AND r.returned_date IS NULL;", {id}, -1);

    runSql("BEGIN IMMEDIATE;");
    if (!changeRentedState(id, 1, 0)) {
        runSql("ROLLBACK;");
        return fail(409, "This item is not out right now.");
    }
    // A database from the console program may have rented items with no rental row.
    long long rentalId = queryInt("SELECT id FROM rentals WHERE item_id = ? AND returned_date IS NULL;", {id}, -1);
    long long paid = queryInt("SELECT paid FROM rentals WHERE item_id = ? AND returned_date IS NULL;", {id});
    string prefix = demoPrefix(rentalId);
    runSql("UPDATE rentals SET returned_date = today(), total = ?"
           " WHERE item_id = ? AND returned_date IS NULL;",
           {cost < 0 ? Param::none() : Param(cost), id});

    // Settle up: unused days go back to the balance, late days are taken from it.
    long long difference = cost < 0 ? 0 : paid - cost;
    string itemName = queryText("SELECT name FROM items WHERE id = ?;", {id});
    if (difference > 0) moveMoney(holder, difference, prefix + "Refund for unused days: " + itemName);
    if (difference < 0) moveMoney(holder, difference, prefix + "Late days: " + itemName);
    runSql("COMMIT;");

    string body = "{\"ok\":true,\"message\":\"Item returned. It is available again.\",\"total\":";
    body += cost < 0 ? "null" : to_string(cost);
    body += ",\"refund\":" + to_string(difference > 0 ? difference : 0);
    body += ",\"extra\":" + to_string(difference < 0 ? -difference : 0);
    body += ",\"rental_id\":" + to_string(rentalId);
    body += ",\"mine\":" + string(holder == user.id ? "true" : "false");
    return {200, body + "}"};
}

Result extendRental(int id, const Fields& form, const User& user) {
    int days = 0;
    if (!readDays(form, days)) return fail(400, "Extend by 1 to 60 days.");
    long long holder = queryInt("SELECT person_id FROM rentals WHERE id = ? AND returned_date IS NULL;", {id}, -1);
    if (holder < 0) return fail(404, "That rental is not running.");
    if (!user.admin && holder != user.id) return fail(403, "Only the person who rented this item can extend it.");
    long long price = queryInt(
        "SELECT price_per_day FROM rentals WHERE id = ? AND returned_date IS NULL"
        " AND julianday(due_date) + ? - julianday(start_date) <= ?;",
        {id, days, MAX_DAYS}, -1);
    if (price < 0) return fail(409, "A rental can run for 60 days at most.");

    long long cost = price * days;
    string itemName = queryText("SELECT i.name FROM rentals r JOIN items i ON i.id = r.item_id WHERE r.id = ?;", {id});

    runSql("BEGIN IMMEDIATE;");
    if (!takeMoney(holder, cost, demoPrefix(id) + "Extend: " + itemName)) {
        runSql("ROLLBACK;");
        return notEnoughMoney(cost, holder);
    }
    runSql("UPDATE rentals SET due_date = date(due_date, '+' || ? || ' days'), paid = paid + ? WHERE id = ?;",
           {days, cost, id});
    runSql("COMMIT;");
    return done("New return date saved. " + money(cost) + " taken from the balance.");
}

// ---------- screens ----------

Result desk(const User& user) {
    string t = TODAY;
    string body = "{\"today\":" + jsonString(queryText("SELECT " + t + ";"));

    body += ",\"counts\":" + queryOneJson(
        "SELECT COUNT(*) AS total, COALESCE(SUM(rented = 0), 0) AS free, COALESCE(SUM(rented = 1), 0) AS out"
        " FROM items WHERE retired = 0;");

    body += ",\"overdue\":" + to_string(queryInt(
        string("SELECT COUNT(*) FROM rentals r WHERE r.returned_date IS NULL AND r.due_date < ") + t + ";"));

    body += ",\"dueThisWeek\":" + to_string(queryInt(
        "SELECT COUNT(*) FROM rentals r WHERE r.returned_date IS NULL AND r.due_date >= " + t +
        " AND r.due_date <= date(today(),'+7 days');"));

    if (user.admin) {
        body += ",\"earnedLast30\":" + to_string(queryInt(
            "SELECT COALESCE(SUM(total), 0) FROM rentals"
            " WHERE returned_date > date(today(),'-30 days');"));
        body += ",\"earnedPrev30\":" + to_string(queryInt(
            "SELECT COALESCE(SUM(total), 0) FROM rentals"
            " WHERE returned_date > date(today(),'-60 days')"
            " AND returned_date <= date(today(),'-30 days');"));
    }

    body += ",\"mine\":" + to_string(queryInt(
        "SELECT COUNT(*) FROM rentals WHERE person_id = ? AND returned_date IS NULL;", {user.id}));

    body += ",\"out\":" + queryJson(
        "SELECT " + activeRentalColumns(false) + ACTIVE_FROM + " ORDER BY r.due_date, r.id;");

    body += ",\"free\":" + queryJson(
        "SELECT id, name, category, price_per_day FROM items"
        " WHERE retired = 0 AND rented = 0 ORDER BY id LIMIT 5;");

    body += ",\"recent\":" + queryJson(
        "SELECT r.id, i.name AS item, p.name AS person, r.returned_date, r.total"
        " FROM rentals r JOIN items i ON i.id = r.item_id JOIN people p ON p.id = r.person_id"
        " WHERE r.returned_date IS NOT NULL AND (? OR r.person_id = ?)"
        " ORDER BY r.returned_date DESC, r.id DESC LIMIT 4;", {isAdmin(user), user.id});
    return {200, body + "}"};
}

Result myThings(const User& user) {
    string body = "{\"out\":" + queryJson(
        "SELECT " + activeRentalColumns(true) + ACTIVE_FROM + " AND p.id = ? ORDER BY r.due_date, r.id;", {user.id});
    body += ",\"spent\":" + to_string(queryInt(
        "SELECT COALESCE(SUM(total), 0) FROM rentals WHERE person_id = ? AND returned_date IS NOT NULL;", {user.id}));
    body += ",\"past\":" + to_string(queryInt(
        "SELECT COUNT(*) FROM rentals WHERE person_id = ? AND returned_date IS NOT NULL;", {user.id}));
    body += ",\"balance\":" + to_string(balanceOf(user.id));
    return {200, body + "}"};
}

static const char* const HISTORY_FROM =
    " FROM rentals r JOIN items i ON i.id = r.item_id JOIN people p ON p.id = r.person_id"
    " WHERE r.returned_date IS NOT NULL";

Result history(const Fields& query, const User& user) {
    string where;
    Params params;
    string search = trim(field(query, "q"));
    if (!search.empty()) {
        where = " AND (i.name LIKE ? OR p.name LIKE ? OR p.student_id LIKE ?)";
        string like = "%" + search + "%";
        params = {like, like, like};
    }
    if (!user.admin) {
        where += " AND p.id = ?";
        params.push_back(user.id);
    }
    string body = "{\"rows\":" + queryJson(
        "SELECT r.id, i.id AS item_id, i.name AS item, i.category, p.id AS person_id, p.name AS person, p.student_id,"
        " r.start_date, r.due_date, r.returned_date, r.total, r.rating, r.review,"
        " MAX(0, CAST(julianday(r.returned_date) - julianday(r.due_date) AS INTEGER)) AS late_days"
        + string(HISTORY_FROM) + where + " ORDER BY r.returned_date DESC, r.id DESC;", params);
    body += ",\"sum\":" + to_string(queryInt("SELECT COALESCE(SUM(r.total), 0)" + string(HISTORY_FROM) + where + ";", params));
    return {200, body + "}"};
}

static string csvCell(const string& text) {
    string out = "\"";
    // A leading = + - @ would run as a formula when the file is opened in Excel.
    if (!text.empty() && string("=+-@").find(text[0]) != string::npos) out += "'";
    for (char c : text) {
        if (c == '"') out += '"';
        out += c;
    }
    return out + "\"";
}

string historyCsv() {
    string csv = "\xEF\xBB\xBFItem,Category,Person,Student ID,Rented on,Due,Returned,Total (so'm),Rating,Review\r\n";
    auto rows = queryRows(
        "SELECT i.name, i.category, p.name, p.student_id, r.start_date, r.due_date, r.returned_date, r.total, r.rating, r.review"
        + string(HISTORY_FROM) + " ORDER BY r.returned_date DESC, r.id DESC;");
    for (const auto& row : rows) {
        for (size_t i = 0; i < row.size(); i++) {
            if (i) csv += ",";
            csv += csvCell(row[i]);
        }
        csv += "\r\n";
    }
    return csv;
}

Result report(const Fields& query) {
    int weeks = 8;
    string asked = field(query, "weeks");
    if (!asked.empty() && (!parseInt(asked, weeks) || weeks < 1 || weeks > 26))
        return fail(400, "Choose 1 to 26 weeks.");

    // Week 0 is the current seven days, week 1 the seven before, and so on.
    string bucket = "CAST((julianday(today()) - julianday(returned_date)) / 7 AS INTEGER)";
    string days = to_string(weeks * 7);
    string since = "date(today(),'-" + days + " days')";

    string body = "{\"weeks\":" + to_string(weeks);
    body += ",\"earnings\":" + queryJson(
        "SELECT " + bucket + " AS week_ago, SUM(total) AS earned, COUNT(*) AS rentals FROM rentals"
        " WHERE returned_date IS NOT NULL AND returned_date > " + since + " GROUP BY week_ago;");
    body += ",\"byCategory\":" + queryJson(
        "SELECT i.category, COUNT(*) AS rentals, SUM(r.total) AS earned"
        " FROM rentals r JOIN items i ON i.id = r.item_id"
        " WHERE r.returned_date > " + since + " GROUP BY i.category ORDER BY earned DESC;");
    body += ",\"topItems\":" + queryJson(
        "SELECT i.name, COUNT(*) AS rentals, SUM(r.total) AS earned"
        " FROM rentals r JOIN items i ON i.id = r.item_id"
        " WHERE r.returned_date > " + since + " GROUP BY i.id ORDER BY earned DESC, rentals DESC LIMIT 6;");
    body += ",\"totals\":" + queryOneJson(
        "SELECT COUNT(*) AS rentals, COALESCE(SUM(total), 0) AS earned,"
        " COALESCE(SUM(julianday(returned_date) > julianday(due_date)), 0) AS late,"
        " COALESCE(AVG(julianday(returned_date) - julianday(start_date)), 0) AS avg_days"
        " FROM rentals WHERE returned_date > " + since + ";");
    return {200, body + "}"};
}

// ---------- ratings ----------

const size_t MAX_REVIEW = 300;

Result rateRental(int id, const Fields& form, const User& user) {
    int stars = 0;
    if (!parseInt(field(form, "stars"), stars) || stars < 1 || stars > 5) return fail(400, "Choose 1 to 5 stars.");
    string review = trim(field(form, "review"));
    if (review.size() > MAX_REVIEW) return fail(400, "Keep the comment under 300 characters.");

    // The WHERE clause keeps it to your own finished rental, and to one rating each.
    runSql("UPDATE rentals SET rating = ?, review = ?"
           " WHERE id = ? AND person_id = ? AND returned_date IS NOT NULL AND rating IS NULL;",
           {stars, review.empty() ? Param::none() : Param(review), id, user.id});
    if (changedRows() != 1) return fail(409, "You can rate only your own finished rental, and only once.");
    return done("Thanks for the rating.");
}

// ---------- notifications ----------

const int WARN_DAYS = 3;       // start reminding this many days before the return date
const int RATE_WINDOW = 14;    // ask for a rating for this many days after the return

struct Notice {
    string key, kind, title, text, item;
    int itemId = 0, rentalId = 0;
};

static string dayCount(int n) { return to_string(n) + (n == 1 ? " day" : " days"); }

// Notices are worked out from the rentals each time, so they are never out of date.
// The key holds the day count, which makes each new day a new notice.
static vector<Notice> collectNotices(const User& user) {
    vector<Notice> notices;

    auto mine = queryRows(
        "SELECT r.id, i.id, i.name, CAST(julianday(r.due_date) - julianday(today()) AS INTEGER), r.price_per_day"
        " FROM rentals r JOIN items i ON i.id = r.item_id"
        " WHERE r.person_id = ? AND r.returned_date IS NULL AND r.due_date <= date(today(), '+' || ? || ' days')"
        " ORDER BY r.due_date, r.id;", {user.id, WARN_DAYS});
    for (const auto& row : mine) {
        Notice n;
        int left = 0;
        long long price = 0;
        parseInt(row[0], n.rentalId);
        parseInt(row[1], n.itemId);
        parseInt(row[3], left);
        try { price = stoll(row[4]); } catch (...) {}
        n.item = row[2];
        n.key = "due:" + row[0] + ":" + row[3];
        n.kind = left < 0 ? "late" : "due";
        if (left < 0) {
            n.title = n.item + " is " + dayCount(-left) + " late";
            n.text = "Each late day costs " + money(price * 3 / 2) + ". Return it to stop the charge.";
        } else if (left == 0) {
            n.title = n.item + " is due today";
            n.text = "Bring it back today or extend it to avoid late days.";
        } else if (left == 1) {
            n.title = n.item + " is due tomorrow";
            n.text = "Bring it back tomorrow or extend the rental.";
        } else {
            n.title = dayCount(left) + " left for " + n.item;
            n.text = "Bring it back in time or extend the rental.";
        }
        notices.push_back(n);
    }

    long long balance = balanceOf(user.id);
    if (balance < 0) {
        Notice n;
        n.key = "money:" + to_string(balance);
        n.kind = "money";
        n.title = "Your balance is below zero";
        n.text = "Top up " + money(-balance) + " to be able to rent again.";
        notices.push_back(n);
    }

    if (user.admin) {
        auto late = queryRows(
            "SELECT r.id, i.id, i.name, CAST(julianday(today()) - julianday(r.due_date) AS INTEGER), p.name"
            " FROM rentals r JOIN items i ON i.id = r.item_id JOIN people p ON p.id = r.person_id"
            " WHERE r.person_id <> ? AND r.returned_date IS NULL AND r.due_date < today()"
            " ORDER BY r.due_date, r.id LIMIT 10;", {user.id});
        for (const auto& row : late) {
            Notice n;
            int overdue = 0;
            parseInt(row[0], n.rentalId);
            parseInt(row[1], n.itemId);
            parseInt(row[3], overdue);
            n.item = row[2];
            n.key = "desk-late:" + row[0] + ":" + row[3];
            n.kind = "desk";
            n.title = n.item + " is " + dayCount(overdue) + " late";
            n.text = "It is with " + row[4] + ".";
            notices.push_back(n);
        }
    }

    auto toRate = queryRows(
        "SELECT r.id, i.id, i.name FROM rentals r JOIN items i ON i.id = r.item_id"
        " WHERE r.person_id = ? AND r.returned_date IS NOT NULL AND r.rating IS NULL"
        " AND r.returned_date >= date(today(), '-' || ? || ' days')"
        " ORDER BY r.returned_date DESC, r.id DESC LIMIT 5;", {user.id, RATE_WINDOW});
    for (const auto& row : toRate) {
        Notice n;
        parseInt(row[0], n.rentalId);
        parseInt(row[1], n.itemId);
        n.item = row[2];
        n.key = "rate:" + row[0];
        n.kind = "rate";
        n.title = "How was " + n.item + "?";
        n.text = "Rate this rental to help the next person.";
        notices.push_back(n);
    }
    return notices;
}

Result notifications(const User& user) {
    string list = "[";
    int unread = 0;
    bool first = true;
    for (const Notice& n : collectNotices(user)) {
        bool isNew = !queryInt("SELECT COUNT(*) FROM seen_notices WHERE person_id = ? AND notice_key = ?;", {user.id, n.key});
        if (isNew) unread++;
        if (!first) list += ",";
        first = false;
        list += "{\"key\":" + jsonString(n.key) + ",\"kind\":" + jsonString(n.kind) +
                ",\"title\":" + jsonString(n.title) + ",\"text\":" + jsonString(n.text) +
                ",\"item\":" + jsonString(n.item) + ",\"item_id\":" + to_string(n.itemId) +
                ",\"rental_id\":" + to_string(n.rentalId) +
                ",\"unread\":" + (isNew ? "true" : "false") + "}";
    }
    return {200, "{\"notices\":" + list + "],\"unread\":" + to_string(unread) + "}"};
}

Result markNotificationsRead(const User& user) {
    for (const Notice& n : collectNotices(user))
        runSql("INSERT OR IGNORE INTO seen_notices (person_id, notice_key) VALUES (?, ?);", {user.id, n.key});
    return {200, "{\"ok\":true}"};
}

// ---------- demo scenarios ----------
// Each one sets up a situation on the manager's own account, for showing the app.

struct DemoScenario {
    const char* id;
    const char* title;
    const char* text;
    const char* screen;     // where to look afterwards
    int startAgo, dueIn, returnedAgo;   // returnedAgo < 0 means the rental is still running
};

static const DemoScenario DEMOS[] = {
    {"due-3",   "3 days left",         "A running rental that ends in 3 days. A reminder appears in the bell.",            "my",        4,  3, -1},
    {"due-1",   "Due tomorrow",        "A running rental that ends tomorrow, with a more urgent reminder.",                "my",        6,  1, -1},
    {"late",    "3 days late",         "An overdue rental. Returning it charges one and a half times the price per late day.", "my",    8, -3, -1},
    {"rate",    "Waiting for a rating","A rental returned yesterday. The bell asks for a rating and History offers it.",   "history",   6, -1,  1},
};

static const char* const NO_MONEY_ID = "no-money";
const int NO_MONEY_BALANCE = 5000;

Result demoScreen(const User& user) {
    string list = "[";
    for (const DemoScenario& d : DEMOS) {
        list += "{\"id\":" + jsonString(d.id) + ",\"title\":" + jsonString(d.title) +
                ",\"text\":" + jsonString(d.text) + ",\"screen\":" + jsonString(d.screen) + "},";
    }
    list += "{\"id\":" + jsonString(NO_MONEY_ID) + ",\"title\":\"Not enough money\",\"text\":" +
            jsonString("Sets your balance to " + money(NO_MONEY_BALANCE) + ". Try to rent something and the rental is refused.") +
            ",\"screen\":\"catalogue\"}]";
    long long active = queryInt("SELECT COUNT(*) FROM rentals WHERE demo = 1 AND person_id = ?;", {user.id}) +
                       queryInt("SELECT COUNT(*) FROM movements WHERE person_id = ? AND note LIKE 'Demo:%';", {user.id});
    return {200, "{\"scenarios\":" + list + ",\"active\":" + to_string(active) + "}"};
}

Result runDemo(const Fields& form, const User& user) {
    string id = field(form, "scenario");

    if (id == NO_MONEY_ID) {
        long long change = NO_MONEY_BALANCE - balanceOf(user.id);
        if (change != 0) moveMoney(user.id, change, "Demo: balance set to " + money(NO_MONEY_BALANCE));
        return done("Your balance is now " + money(NO_MONEY_BALANCE) + ". Try to rent something.");
    }

    const DemoScenario* scenario = nullptr;
    for (const DemoScenario& d : DEMOS)
        if (id == d.id) scenario = &d;
    if (!scenario) return fail(404, "There is no such scenario.");

    int itemId = (int)queryInt("SELECT id FROM items WHERE rented = 0 AND retired = 0 AND price_per_day > 0 ORDER BY id LIMIT 1;", {}, -1);
    if (itemId < 0) return fail(409, "Every item is out. Clear the demo or return something first.");

    int rentedDays = scenario->startAgo + scenario->dueIn;
    bool running = scenario->returnedAgo < 0;

    runSql("BEGIN IMMEDIATE;");
    if (running && !changeRentedState(itemId, 0, 1)) {
        runSql("ROLLBACK;");
        return fail(409, "That item was just rented. Try again.");
    }
    bool saved = runSql(
        "INSERT INTO rentals (item_id, person_id, start_date, due_date, returned_date, price_per_day, paid, total, demo)"
        " SELECT id, ?, date(today(), '-' || ? || ' days'), date(today(), ? || ' days'),"
        " CASE WHEN ? THEN NULL ELSE date(today(), '-' || ? || ' days') END,"
        " price_per_day, price_per_day * ?, CASE WHEN ? THEN NULL ELSE price_per_day * ? END, 1"
        " FROM items WHERE id = ?;",
        {user.id, scenario->startAgo, (scenario->dueIn >= 0 ? "+" : "") + to_string(scenario->dueIn),
         running ? 1 : 0, scenario->returnedAgo, rentedDays, running ? 1 : 0, rentedDays, itemId});
    if (!saved) {
        runSql("ROLLBACK;");
        return fail(500, "The scenario could not be set up.");
    }
    runSql("COMMIT;");
    return {200, "{\"ok\":true,\"message\":" + jsonString(string(scenario->title) + ": ready.") +
                 ",\"screen\":" + jsonString(scenario->screen) + "}"};
}

// Removes everything the scenarios made and puts the balance back where it was.
Result clearDemo(const User& user) {
    runSql("BEGIN IMMEDIATE;");
    runSql("UPDATE items SET rented = 0 WHERE id IN"
           " (SELECT item_id FROM rentals WHERE demo = 1 AND person_id = ? AND returned_date IS NULL);", {user.id});
    runSql("DELETE FROM rentals WHERE demo = 1 AND person_id = ?;", {user.id});
    runSql("UPDATE people SET balance = balance -"
           " (SELECT COALESCE(SUM(amount), 0) FROM movements WHERE person_id = ? AND note LIKE 'Demo:%')"
           " WHERE id = ?;", {user.id, user.id});
    runSql("DELETE FROM movements WHERE person_id = ? AND note LIKE 'Demo:%';", {user.id});
    runSql("COMMIT;");
    return done("Demo cleared. Your balance is back to " + money(balanceOf(user.id)) + ".");
}

// ---------- people ----------

Result listPeople() {
    return {200, "{\"people\":" + queryJson(
        "SELECT p.id, p.name, p.student_id,"
        " (SELECT COUNT(*) FROM rentals r WHERE r.person_id = p.id AND r.returned_date IS NULL) AS out_now"
        " FROM people p ORDER BY p.name COLLATE NOCASE;") + "}"};
}
