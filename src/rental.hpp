// rental.hpp - the rental rules: what can be rented, by whom, for how long and at what price.
#pragma once

#include <map>
#include <string>

// Parameters of a request: from the URL query or from the form body.
using Fields = std::map<std::string, std::string>;

struct Result {
    int status = 200;
    std::string body;           // JSON
    std::string cookie;         // value for a Set-Cookie header, if any
};

// The signed-in person making the request.
struct User {
    int id = 0;
    std::string name;
    std::string studentId;
    bool admin = false;         // the desk manager
};

Result listItems(const Fields& query, const User& user);
Result itemDetail(int id, const User& user);
Result addItem(const Fields& form, const User& user);
Result updateItem(int id, const Fields& form, const User& user);
Result retireItem(int id, const User& user);

Result quote(const Fields& query, const User& user);
Result balanceScreen(const User& user);
Result topUp(const Fields& form, const User& user);
Result rentItem(int id, const Fields& form, const User& user);
Result returnItem(int id, const User& user);
Result extendRental(int id, const Fields& form, const User& user);
Result rateRental(int id, const Fields& form, const User& user);

Result notifications(const User& user);
Result markNotificationsRead(const User& user);

Result demoScreen(const User& user);
Result runDemo(const Fields& form, const User& user);
Result clearDemo(const User& user);

Result desk(const User& user);
Result myThings(const User& user);
Result history(const Fields& query, const User& user);
Result report(const Fields& query);
std::string historyCsv();

Result listPeople();

// Holds and the waitlist. A hold keeps a free item for one person until the end of tomorrow.
void refreshHolds();
Result holdItem(int id, const User& user);
Result releaseHold(int id, const User& user);
Result joinWaitlist(int id, const User& user);
Result leaveWaitlist(int id, const User& user);

// The heart on an item, and the profile page.
Result toggleSaved(int id, const User& user);
Result profile(const User& user);

// Small helpers shared with auth.cpp.
bool parseInt(const std::string& text, int& value);     // "abc", "12abc" or a huge number return false
std::string field(const Fields& fields, const std::string& name);
std::string trim(std::string text);
Result fail(int status, const std::string& message);
