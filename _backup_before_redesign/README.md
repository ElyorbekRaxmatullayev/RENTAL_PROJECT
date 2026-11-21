# RENTAL

Rent what you need. Return when you're done. A CAU student project: all the logic is C++ with SQLite, the browser only displays it.

## Run

Double-click `rental.exe`, or from this folder:

```bash
.\rental.exe
```

It opens http://127.0.0.1:8080/. Use another port with `.\rental.exe 9000`. Stop it with Ctrl+C.

The first account you create becomes the **desk manager**. Everyone who registers after that is a normal renter.

## Build

**Windows.** Needs the Visual Studio C++ build tools and the Windows SDK. No other libraries: networking is Winsock, the database is the SQLite built into Windows (`winsqlite3`), and password hashing is Windows CNG.

```bash
.\build.bat
```

**Linux.** Needs `g++`, `libsqlite3-dev` and `libssl-dev`. It uses POSIX sockets and OpenSSL instead. `deploy/` holds the systemd unit and the nginx site used on the server.

```bash
sh build.sh
```

## What it does

| Screen | What you can do |
| --- | --- |
| Sign in | Create an account with a student ID and password, sign in, sign out |
| Desk | See what is free, who has what, and when it comes back on the return board |
| Catalogue | Search, filter by category or status, sort, rent, return, open an item's card |
| My things | Your running rentals and their cost, extend, return |
| Balance | Enter an amount and top up, see every movement of money |
| Bell | Reminders from 3 days before a return date, late rentals, a balance below zero, rentals waiting for a rating |
| Ratings | After a return, give 1 to 5 stars and a comment. Items show their average in the catalogue |
| Demo | Manager only: one-click situations (due soon, late, waiting for a rating, no money), and Clear to undo them all |
| History | Finished rentals with search. The manager sees everyone and can export CSV |
| Reports | Manager only: earnings per week, by category, top items |

The manager can also add, edit and remove items, return anything, and rent on someone's behalf.

**Prices.** A rental costs the day price for each used day, and the first day is always charged. A late day costs one and a half normal days. A rental can run for at most 60 days.

**Balance.** A rental or an extension is paid up front from the balance, and without enough money it is refused. Returning early puts the unused days back on the balance. Late days are taken on return, which can push the balance below zero. Top-up is a demo: it adds the amount with no real payment behind it.

## How it works inside

```
web/  (index.html, app.css, app.js, charts.js)   the interface
   |   HTTP on 127.0.0.1, form fields in, JSON out
src/main.cpp     small web server, routes, who may call what
src/auth.cpp     accounts, password hashing, sessions
src/rental.cpp   the rental rules: rent, return, extend, prices, reports
src/db.cpp       SQLite helpers, tables, starter data
rental.db        the data, created on first run
```

Carried over from the console version: `changeRentedState` (the `WHERE` clause checks the current state, so one item can't be rented twice), `parseInt` (`abc` or `12abc` give a message rather than a crash), and bound SQL parameters everywhere. A `rental.db` from the console version is upgraded in place.

**Accounts.** Passwords are stored only as salted PBKDF2-SHA256 hashes (600,000 rounds). A session is a random token in an `HttpOnly`, `SameSite=Strict` cookie, and the database keeps only the token's hash. Permissions are checked on the server, so hiding a button is never the only protection. Requests from other web sites are refused.

**Sample data.** A new database starts with 12 items, 4 sample people and 25 sample rentals dated relative to today. Sample people have no password and can't sign in. To start empty, stop the program, delete `rental.db` and remove `addStarterData()` from `setupDatabase()` in `src/db.cpp`.

The program listens on 127.0.0.1 only and speaks plain HTTP. On a public server, put nginx with HTTPS in front of it, as in `deploy/nginx-rental.conf`.
