<p align="center"><img src="web/assets/brand/logo.svg" alt="Rental" width="260"></p>

# RENTAL

Rent what you need. Return when you're done.

A CAU student project. Students rent laptops, clothes, electronics and lab equipment from a campus desk by the day, and the desk manager sees what is free, who has what and when it comes back. All the logic is C++ with SQLite. The browser only displays it.

![Sign-in screen](docs/sign-in.jpg)

| Catalogue | Desk |
| --- | --- |
| ![Catalogue](docs/catalogue.jpg) | ![Desk](docs/desk.jpg) |

## Contents

- [Run](#run)
- [Build](#build)
- [What it does](#what-it-does)
- [Screenshots](#screenshots)
- [Sample inputs and outputs](#sample-inputs-and-outputs)
- [Tests](#tests)
- [How it works inside](#how-it-works-inside)
- [Design](#design)
- [Team](#team)
- [Report and slides](#report-and-slides)
- [Tools, credits and use of AI](#tools-credits-and-use-of-ai)

## Run

Double-click `rental.exe`, or from this folder:

```bash
.\rental.exe
```

It opens http://127.0.0.1:8080/. Use another port with `.\rental.exe 9000`. Start it without opening the browser with `.\rental.exe --no-open`. Stop it with Ctrl+C.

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

The interface is plain files in `web/`, so a change to the HTML, CSS or JavaScript needs no rebuild: reload the page.

## What it does

| Screen | What you can do |
| --- | --- |
| Sign in | Create an account with a student ID and password, sign in, sign out |
| Desk | See what is free, who has what, and when it comes back on the return board |
| Catalogue | Search, filter by category or status, sort, rent, return, open an item's card |
| Holds | Keep a free item for yourself until the end of tomorrow, up to 2 at a time. Nobody else can rent it meanwhile |
| Waitlist | Queue for an item that is out. When it comes back it is held for the first person in line, and the bell says so |
| Saved | Tap the heart on any item. The Saved tab lists them |
| My things | Your running rentals and their cost, extend, return |
| Balance | Enter an amount and top up, see every movement of money |
| Bell | Reminders from 3 days before a return date, late rentals, a balance below zero, rentals waiting for a rating |
| Ratings | After a return, give 1 to 5 stars and a comment. Items show their average in the catalogue |
| Demo | Manager only: one-click situations (due soon, late, waiting for a rating, no money), and Clear to undo them all |
| Profile | Your stats, six badges earned from what you do, the categories you rent most, your name, password and theme |
| Theme | Light, dark, or the same as your device. The choice is remembered in the browser |
| History | Finished rentals with search. The manager sees everyone and can export CSV |
| Reports | Manager only: earnings per week, by category, top items |

**Anyone can put an item up for rent.** It is listed under their name: only they (or the manager) can edit or remove it, they cannot rent it themselves, and its rent goes to their balance when it comes back. The catalogue's Mine tab lists them. Items the manager adds belong to the rental desk.

The manager can also edit and remove any item, return anything, and rent on someone's behalf.

**Prices.** A rental costs the day price for each used day, and the first day is always charged. A late day costs one and a half normal days. A rental can run for at most 60 days.

**Balance.** A rental or an extension is paid up front from the balance, and without enough money it is refused. Returning early puts the unused days back on the balance. Late days are taken on return, which can push the balance below zero. A rental that is already late can't be extended: it must be returned first. Top-up is a demo: it adds the amount with no real payment behind it.

## Screenshots

| Sign in | Catalogue |
| --- | --- |
| ![Sign in](docs/screenshots/1-sign-in.jpg) | ![Catalogue](docs/screenshots/2-catalogue.jpg) |

| Renting, with the price preview | Invalid input (0 days) is refused |
| --- | --- |
| ![Rent dialog](docs/screenshots/3-rent.jpg) | ![Invalid input](docs/screenshots/4-invalid-input.jpg) |

| My things | The manager's desk |
| --- | --- |
| ![My things](docs/screenshots/5-my-things.jpg) | ![Desk](docs/screenshots/6-desk.jpg) |

| Reports (manager) |
| --- |
| ![Reports](docs/screenshots/7-reports.jpg) |

## Sample inputs and outputs

Real answers from the program. The projector costs 55,000 so'm a day.

| You do | Input | The program answers |
| --- | --- | --- |
| Register | password `abc` | `400` Use at least 8 characters for the password. |
| Register | student ID `26A001` | `400` A student ID has 6 digits. |
| Sign in | a wrong password | `401` That student ID or password is not right. |
| Top up | `abc` | `400` Enter a whole amount from 1 to 50,000,000 so'm. |
| Rent | `0`, `61` or `abc` days | `400` Rent for 1 to 60 days. |
| Rent the projector | 3 days, balance 300,000 | `200` Done! Balance 135,000 so'm |
| Rent an item someone already has | 2 days | `409` Someone has already rented this item. |
| Rent with an empty balance | 2 days of an 80,000 item | `402` Not enough money. This costs 160,000 so'm, the balance is 0 so'm. |
| Return the projector the same day | — | `200` total 55,000 (the first day), refund 110,000 |
| Return 3 days late | 45,000 a day, 8 days used | `200` total 5 × 45,000 + 3 × 67,500 = 427,500 |
| Extend a rental that is already late | 3 days | `409` This rental is already late. Return it first; the late days are charged at 1.5 times the price. |
| Name a user `x'); DROP TABLE people; --` | — | Saved as a plain name; nothing happens to the database |

## Tests

`tests/run_tests.sh` starts the program on a fresh, temporary database, sends real requests and checks every answer: wrong input, money, double renting, permissions, late fees and SQL injection. Your own `rental.db` is never touched. It needs Linux (or WSL), `curl` and `python3`.

```bash
sh build.sh
bash tests/run_tests.sh
```

The list of test cases, with inputs and expected outputs, is in [tests/README.md](tests/README.md).

## How it works inside

```
Browser                         rental.exe (C++17)                     Disk
┌──────────────────────┐  HTTP  ┌────────────────────────────────┐   ┌───────────┐
│ web/index.html       │ ─────► │ main.cpp    web server, routes │   │           │
│ web/app.css          │  form  │ auth.cpp    accounts, sessions │ ► │ rental.db │
│ web/app.js           │ ◄───── │ rental.cpp  the rental rules   │   │ (SQLite)  │
│ web/charts.js        │  JSON  │ db.cpp      SQL helpers, tables│   │           │
└──────────────────────┘        └────────────────────────────────┘   └───────────┘
```

### Files

| Path | What is in it |
| --- | --- |
| `src/main.cpp` | A small HTTP/1.1 server on raw sockets (Winsock on Windows, POSIX on Linux). It reads the request, serves files from `web/`, routes `/api/...` and decides who may call what |
| `src/auth.cpp` | Registration, sign-in, sign-out, password hashing, session tokens |
| `src/rental.cpp` | The rules: rent, return, extend, quote a price, balance and top-up, ratings, notifications, the demo scenarios, the desk, history and reports |
| `src/db.cpp` | Opening the database, prepared statements, creating and upgrading tables, the starter data |
| `web/index.html` | One page: the sign-in screen, the app shell and the empty dialogs |
| `web/app.js` | Draws every screen from the server's JSON and sends the forms. It holds no rules of its own |
| `web/charts.js` | The charts (return board, bars, bar lists), drawn as SVG without a library |
| `web/app.css` | The whole look: colours, type, layout, phone and tablet sizes, the dark theme |
| `web/theme.js` | Picks light or dark before the page is drawn, so it never flashes white |
| `web/assets/` | Logo, illustrations, item pictures and the two fonts |
| `deploy/` | The systemd unit and the nginx site for the public server |

### One request, start to finish

1. `app.js` calls `fetch('/api/items/3/rent')` with the form fields `days=3`.
2. `main.cpp` reads the request, checks that it comes from the same site, and finds the session cookie.
3. `auth.cpp` turns the cookie into a user. No valid session means `401`.
4. `main.cpp` matches the path and method to a function, here `rentItem`. Manager-only routes answer `403` to everyone else.
5. `rental.cpp` checks the rules (is it free, are the days 1 to 60, is there enough money), then changes the item, the rental and the balance.
6. The answer goes back as JSON with a message, and the page redraws the screen it is on.

One mutex guards the database, so two requests can never change it at the same moment.

### The API

Every route lives under `/api`. `GET` reads, `POST` changes something and takes ordinary form fields.

| Route | Method | For | What it does |
| --- | --- | --- | --- |
| `auth/me` | GET | anyone | Who is signed in, and whether any account exists yet |
| `auth/register`, `auth/login`, `auth/logout` | POST | anyone | Create an account, sign in, sign out |
| `desk` | GET | signed in | Counts, the return board, free items, recent returns |
| `items` | GET | signed in | The catalogue with `status`, `category`, `sort` and `q` filters |
| `items/{id}` | GET | signed in | One item with its current rental, past rentals and reviews |
| `items/{id}/rent`, `items/{id}/return` | POST | signed in | Rent or return an item |
| `quote` | GET | signed in | The price and return date for an item and a number of days |
| `rentals/{id}/extend`, `rentals/{id}/rate` | POST | signed in | Add days to a rental, rate a finished one |
| `my-things` | GET | signed in | Your running rentals and totals, your holds and your places in queues |
| `items/{id}/hold`, `items/{id}/release` | POST | signed in | Hold a free item for a day, or let it go |
| `items/{id}/wait`, `items/{id}/leave` | POST | signed in | Join or leave an item's waitlist |
| `items/{id}/save` | POST | signed in | Save or unsave an item |
| `profile`, `profile/name`, `profile/password` | GET, POST | signed in | The profile page, a new name, a new password |
| `balance`, `balance/top-up` | GET, POST | signed in | The balance with its movements, and adding money |
| `notifications`, `notifications/read` | GET, POST | signed in | The bell |
| `history` | GET | signed in | Finished rentals: your own, or everyone's for the manager |
| `items` | POST | signed in | Put an item up for rent: it is yours, and its rent comes to your balance |
| `items/{id}/update`, `items/{id}/retire` | POST | owner or manager | Edit or remove an item |
| `people`, `report`, `history.csv` | GET | manager | The list of people, the reports, the CSV export |
| `demo`, `demo/run`, `demo/clear` | GET, POST | manager | The practice scenarios |

### The database

`rental.db` is one SQLite file, created on first run.

| Table | What it keeps |
| --- | --- |
| `items` | Name, category, day price, whether it is out, whether it was removed, who it is held for and until when |
| `people` | Name, student ID, password hash, whether they are the manager, the balance in so'm |
| `rentals` | Item, person, start, due and return dates, the day price at the time, what was paid, the total, the rating and review |
| `movements` | Every change of a balance with a note and a date |
| `sessions` | The hash of each session token, its owner and when it expires |
| `seen_notices` | Which notifications a person has already opened |
| `favourites` | Which items each person saved |
| `waitlist` | Who waits for which item, in the order they joined |

New columns are added with `ensureColumn`, so a `rental.db` from an older version, including the first console one, is upgraded in place.

### Safe and reliable

Carried over from the console version: `changeRentedState` (the `WHERE` clause checks the current state, so one item can't be rented twice), `parseInt` (`abc` or `12abc` give a message rather than a crash), and bound SQL parameters everywhere.

**Holds pass on by themselves.** Before every request the server looks for holds that ran out and gives the item to the next person in its queue, or frees it. A return does the same at once. Nothing has to run on a timer.

**Accounts.** Passwords are stored only as salted PBKDF2-SHA256 hashes (600,000 rounds). Changing the password signs out every other device. A session is a random token in an `HttpOnly`, `SameSite=Strict` cookie, and the database keeps only the token's hash. Permissions are checked on the server, so hiding a button is never the only protection. Requests from other web sites are refused.

**Files.** Only files inside `web/` can be served: the path is resolved and compared with the folder before anything is read.

**Sample data.** A new database starts with 12 items, 4 sample people and 25 sample rentals dated relative to today. Sample people have no password and can't sign in. To start empty, stop the program, delete `rental.db` and remove `addStarterData()` from `setupDatabase()` in `src/db.cpp`.

The program listens on 127.0.0.1 only and speaks plain HTTP. On a public server, put nginx with HTTPS in front of it, as in `deploy/nginx-rental.conf`.

## Design

The look follows the project's slides: a violet-to-blue gradient, navy ink, and the cardboard yellow of the box in the logo.

| Part | Choice |
| --- | --- |
| Colours | Violet `#7C5CFC`, blue `#5B8DEF`, navy `#17163A`, cardboard `#F7B733`, lavender ground `#F3F2FB` |
| Type | Outfit for headings and numbers, DM Sans for text. Both are served from `web/assets/fonts`, so the page works with no internet |
| Price tag | Every price sits on a cardboard hang-tag. It is the one decorative shape, and it appears only where a price is the point |
| Pictures | One picture per kind of item in `web/assets/icons`. `app.js` picks it from the item's name, then from its category |
| Layout | A navy rail on the left, white cards on a lavender ground. Below 860 px the rail becomes a menu, and below 640 px tables turn into two-line rows |

To add a kind of item, put `name.webp` in `web/assets/icons`, then add a line drawing to `DRAWINGS` and a pattern to `KINDS` in `web/app.js`. If a picture file is missing, the line drawing is shown instead.

All colours and sizes are variables at the top of `web/app.css`. Motion is switched off for people who ask their system for less of it, and keyboard focus is always visible.

## Team

CAU students, 4 people, one project. The work was shared equally: each member wrote one C++ source file and took two other parts of the project. The header files were written together, and every member reviewed the others' code.

| Who | Student ID | C++ code | Two other parts |
| --- | --- | --- | --- |
| Elyorbek Raxmatullayev | 260313 | `main.cpp`: the web server, threads, routing | Build scripts and online deployment (`deploy/`); the GitHub repository |
| Doniyor Nukurdinov | 260299 | `rental.cpp`: the rental rules, prices and money | The presentation slides; the written report |
| Zafarbek Soipov | 260115 | `auth.cpp`: accounts, passwords, sessions | The web pages (`index.html`, `app.js`, `charts.js`); this README |
| Abdulaziz Mahmudjonov | 260279 | `db.cpp`: the database helpers and tables | The visual design (`app.css`); testing (`tests/`) |

## Report and slides

- [Final report (PDF)](docs/Team_Report.pdf)
- [Presentation slides (PDF)](docs/Team_Slides.pdf)

## Tools, credits and use of AI

- **C++17, SQLite, Winsock or POSIX sockets, Windows CNG or OpenSSL** for the program itself. No web framework.
- **Use of AI.** We used AI assistants to polish our C++ code (readability, comments and small corrections) and to help us write the code in the other languages of the project: the HTML, CSS and JavaScript in `web/`. The program design, the rules and the C++ structure are our own, and every member reviewed the AI-assisted code and can explain it. Each source file says so in a comment at the top.
- **Claude** (Anthropic) helped redesign the interface (`web/app.css`, the sign-in screen, the catalogue cards) and write this README.
- **Google Gemini** generated the item pictures and the sign-in illustration. They were cut out of their background and saved as WebP.
- **Outfit** and **DM Sans** typefaces, both under the SIL Open Font License.
