# Tests

`run_tests.sh` checks the program automatically. It builds nothing and touches no real data: it starts the
server on a fresh, temporary database, sends each request below with `curl`, and compares the status code and
the message with what we expect.

```bash
sh build.sh                 # builds ./rental-linux
bash tests/run_tests.sh     # prints PASS or FAIL for each case, then a summary
```

Needs Linux or WSL, `curl` and `python3`. On Windows the same cases can be checked by hand in the browser.

| # | Test case | Input | Expected output |
| --- | --- | --- | --- |
| 1 | Register with a short password | password `abc` | `400` Use at least 8 characters for the password. |
| 2 | Register with a letter in the student ID | `26A001` | `400` A student ID has 6 digits. |
| 3 | Sign in with a wrong password | `260001`, `wrongpass1` | `401` That student ID or password is not right. |
| 4 | Use the app without signing in | `GET /api/balance` | `401` Please sign in. |
| 5 | Top up with text | `abc` | `400` Enter a whole amount from 1 to 50,000,000 so'm. |
| 6 | Top up | `300000` | `200`, balance 300,000 |
| 7 | Rent for 0 days | `0` | `400` Rent for 1 to 60 days. |
| 8 | Rent for 61 days | `61` | `400` Rent for 1 to 60 days. |
| 9 | Rent with text as days | `abc` | `400` Rent for 1 to 60 days. |
| 10 | Rent the projector (55,000 a day) | 3 days | `200`, balance 300,000 → 135,000 |
| 11 | A second student rents the same item | 2 days | `409` Someone has already rented this item. |
| 12 | Rent with an empty balance | 80,000 a day, 2 days | `402` Not enough money. This costs 160,000 so'm, the balance is 0 so'm. |
| 13 | A student uses a manager action | open the reports | `403` Only the desk manager can do that. |
| 14 | Extend past 60 days in total | +58 days to a 3-day rental | `409` A rental can run for 60 days at most. |
| 15 | Return on the same day | projector, 165,000 paid | `200`, total 55,000 (the first day), refund 110,000, balance 245,000 |
| 16 | Rate a returned rental | 5 stars | `200` Thanks for the rating. |
| 17 | Rate the same rental again | 4 stars | `409` You can rate only your own finished rental, and only once. |
| 18 | Read a source file through the web server | `GET /../src/db.cpp` | `404` Not found. |
| 19 | SQL injection in a name | `x'); DROP TABLE people; --` | Saved as a plain name; the people table is intact |
| 20 | Return 3 days late | 45,000 a day, 8 days used, 225,000 paid | `200`, total 5 × 45,000 + 3 × 67,500 = 427,500, extra 202,500 |
| 21 | Extend a rental that is already 3 days late | 3 days | `409` This rental is already late. Return it first; the late days are charged at 1.5 times the price. |
| 22 | Extend a rental that is not late | 3 days left, +2 days | `200` New return date saved. |
| 23 | Extend while another student is on the item's waitlist | projector rented, a second student joins its waitlist, +2 days | `409` Other people are waiting for this item. Return it on time instead. |

Test 21 found a real bug: before the fix, extending a late rental moved its due date and the late fee was lost
(427,500 became 360,000). `extendRental` in `src/rental.cpp` now refuses to extend a rental whose due date has passed.
