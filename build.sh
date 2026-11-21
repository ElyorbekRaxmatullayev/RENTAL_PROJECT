#!/bin/sh
# Builds a self-contained Linux binary. Needs: g++ libsqlite3-dev libssl-dev
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -O2 -Wall -static -pthread -o rental-linux \
    src/main.cpp src/db.cpp src/rental.cpp src/auth.cpp \
    -lsqlite3 -lcrypto -ldl -lm
echo "Built rental-linux"
