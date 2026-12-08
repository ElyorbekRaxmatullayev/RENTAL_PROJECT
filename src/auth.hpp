// auth.hpp - registration, sign-in and sessions.
#pragma once

#include <string>

#include "rental.hpp"

Result registerUser(const Fields& form);
Result loginUser(const Fields& form);
Result logoutUser(const std::string& token);

// Who is signed in, for the page to decide what to show.
Result currentUser(const std::string& token);

// Finds the person a session token belongs to. Returns false if it is missing or expired.
bool userFromToken(const std::string& token, User& user);

// Profile: change the name, or the password (which signs out every other device).
Result renameUser(const Fields& form, const User& user);
Result changePassword(const Fields& form, const User& user, const std::string& token);
