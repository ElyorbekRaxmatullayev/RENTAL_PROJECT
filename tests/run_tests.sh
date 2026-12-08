#!/bin/bash
# Automatic tests for RENTAL (Linux). They start the server on a fresh, temporary database,
# send real requests with curl and check each answer's status code and message.
#
#   sh build.sh                       # builds ./rental-linux
#   bash tests/run_tests.sh           # or: bash tests/run_tests.sh path/to/binary
#
# Needs: curl and python3. The project's own rental.db is never touched.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="${1:-$ROOT/rental-linux}"
[ -x "$BIN" ] || { echo "Build first: sh build.sh  (or pass the path of the binary)"; exit 1; }
PORT=8099; B="http://127.0.0.1:$PORT"; O="Origin: $B"
WORK="$(mktemp -d)"; cp -r "$ROOT/web" "$WORK/"; cd "$WORK" || exit 1
"$BIN" $PORT --no-open > server.log 2>&1 &
SRV=$!; trap 'kill $SRV 2>/dev/null; rm -rf "$WORK"' EXIT
for i in $(seq 1 50); do curl -s -o /dev/null "$B/" && break; sleep 0.1; done

q() { python3 -c "import sqlite3,sys;r=sqlite3.connect('rental.db').execute(sys.argv[1]).fetchone();print(r[0] if r else '')" "$1"; }
PASS=0; FAIL=0
check() {  # check "name" expected-code "expected text" curl-arguments...
  local name="$1" code="$2" text="$3"; shift 3
  local out got body
  out=$(curl -s -w '\n%{http_code}' "$@"); got=$(echo "$out" | tail -n1); body=$(echo "$out" | sed '$d')
  if [ "$got" = "$code" ] && [[ "$body" == *"$text"* ]]; then PASS=$((PASS+1)); echo "PASS  $name"
  else FAIL=$((FAIL+1)); echo "FAIL  $name"; echo "      expected $code \"$text\""; echo "      got      $got $body"; fi
}
post() { curl -s -o /dev/null -H "$O" "$@"; }

# accounts: the first one becomes the desk manager
post -c man.txt --data-urlencode "name=Desk Manager" -d student_id=100001 -d password=manager123 "$B/api/auth/register"
check "01 short password"            400 "at least 8 characters"  -H "$O" --data-urlencode "name=Ali Valiyev" -d student_id=260001 -d password=abc "$B/api/auth/register"
check "02 letter in the student ID"  400 "6 digits"               -H "$O" --data-urlencode "name=Ali Valiyev" -d student_id=26A001 -d password=password123 "$B/api/auth/register"
post -c a.txt --data-urlencode "name=Ali Valiyev" -d student_id=260001 -d password=password123 "$B/api/auth/register"
post -c b.txt --data-urlencode "name=Sara Karimova" -d student_id=260002 -d password=password123 "$B/api/auth/register"
check "03 wrong password"            401 "not right"              -H "$O" -d student_id=260001 -d password=wrongpass1 "$B/api/auth/login"
check "04 not signed in"             401 "Please sign in."        "$B/api/balance"
check "05 top-up with text"          400 "whole amount"           -b a.txt -H "$O" -d amount=abc "$B/api/balance/top-up"
check "06 top-up 300,000"            200 '"balance":300000'       -b a.txt -H "$O" -d amount=300000 "$B/api/balance/top-up"
check "07 rent for 0 days"           400 "Rent for 1 to 60 days." -b a.txt -H "$O" -d days=0 "$B/api/items/7/rent"
check "08 rent for 61 days"          400 "Rent for 1 to 60 days." -b a.txt -H "$O" -d days=61 "$B/api/items/7/rent"
check "09 rent with text as days"    400 "Rent for 1 to 60 days." -b a.txt -H "$O" -d days=abc "$B/api/items/7/rent"
check "10 rent the projector 3 days" 200 "Done!"                  -b a.txt -H "$O" -d days=3 "$B/api/items/7/rent"
check "    balance is now 135,000"   200 '"balance":135000'       -b a.txt "$B/api/balance"
check "11 same item, second student" 409 "already rented"         -b b.txt -H "$O" -d days=2 "$B/api/items/7/rent"
check "12 rent with no money"        402 "Not enough money"       -b b.txt -H "$O" -d days=2 "$B/api/items/8/rent"
check "13 student opens the reports" 403 "Only the desk manager"  -b a.txt "$B/api/report"
R=$(q "select id from rentals where item_id=7 and returned_date is null")
check "14 extend past 60 days"       409 "60 days at most"        -b a.txt -H "$O" -d days=58 "$B/api/rentals/$R/extend"
check "15 return the same day"       200 '"refund":110000'        -b a.txt -H "$O" -X POST "$B/api/items/7/return"
check "    balance is now 245,000"   200 '"balance":245000'       -b a.txt "$B/api/balance"
check "16 rate a returned rental"    200 "Thanks for the rating." -b a.txt -H "$O" -d stars=5 --data-urlencode "review=Worked well" "$B/api/rentals/$R/rate"
check "17 rate it again"             409 "only once"              -b a.txt -H "$O" -d stars=4 "$B/api/rentals/$R/rate"
check "18 path traversal"            404 "Not found."             --path-as-is "$B/../src/db.cpp"
check "19 SQL text as a name"        200 "DROP TABLE people"      -H "$O" --data-urlencode "name=x'); DROP TABLE people; --" -d student_id=260003 -d password=password123 "$B/api/auth/register"
[ "$(q 'select count(*) from people')" -ge 8 ] && { PASS=$((PASS+1)); echo "PASS      people table is intact"; } || { FAIL=$((FAIL+1)); echo "FAIL      people table changed"; }
post -b man.txt -d amount=1000000 "$B/api/balance/top-up"
post -b man.txt -d scenario=late "$B/api/demo/run"                  # 45,000 a day, 8 days ago, due 3 days ago
I=$(q "select item_id from rentals where demo=1 and returned_date is null")
check "20 return 3 days late"        200 '"total":427500'         -b man.txt -H "$O" -X POST "$B/api/items/$I/return"
post -b man.txt -X POST "$B/api/demo/clear"
post -b man.txt -d scenario=late "$B/api/demo/run"
R=$(q "select id from rentals where demo=1 and returned_date is null")
check "21 extend a late rental"      409 "already late"           -b man.txt -H "$O" -d days=3 "$B/api/rentals/$R/extend"

post -b man.txt -X POST "$B/api/demo/clear"
post -b man.txt -d scenario=due-3 "$B/api/demo/run"                 # 3 days left: not late
R=$(q "select id from rentals where demo=1 and returned_date is null")
check "22 extend on time still works" 200 "New return date saved" -b man.txt -H "$O" -d days=2 "$B/api/rentals/$R/extend"

# one student rents an item, a second student joins its waitlist, the first one tries to extend
check "    rent the projector 2 days" 200 "Done!"                    -b a.txt -H "$O" -d days=2 "$B/api/items/7/rent"
check "    second student joins the waitlist" 200 '"place":1'      -b b.txt -H "$O" -X POST "$B/api/items/7/wait"
R=$(q "select id from rentals where item_id=7 and returned_date is null")
check "23 extend while others wait"  409 "Other people are waiting" -b a.txt -H "$O" -d days=2 "$B/api/rentals/$R/extend"

echo; echo "$PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
