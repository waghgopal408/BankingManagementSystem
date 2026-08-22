#include "Database.h"
#include "../exceptions/Exceptions.h"
#include "../services/PasswordUtil.h"
#include <iostream>

Database::Database(const std::string& filename) {
    if (sqlite3_open(filename.c_str(), &db) != SQLITE_OK) {
        throw DatabaseException("Cannot open database: " + std::string(sqlite3_errmsg(db)));
    }
    execute("PRAGMA foreign_keys = ON;");
    createTables();
    seedInitialData();
}

Database::~Database() {
    if (db) sqlite3_close(db);
}

sqlite3* Database::getHandle() const {
    return db;
}

void Database::execute(const std::string& sql) {
    char* errMsg = nullptr;
    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &errMsg) != SQLITE_OK) {
        std::string msg = errMsg ? errMsg : "unknown error";
        sqlite3_free(errMsg);
        throw DatabaseException("SQL error: " + msg);
    }
}

sqlite3_stmt* Database::prepare(const std::string& sql) {
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        throw DatabaseException("Prepare failed: " + std::string(sqlite3_errmsg(db)));
    }
    return stmt;
}

void Database::beginTransaction() {
    execute("BEGIN TRANSACTION;");
}

void Database::commitTransaction() {
    execute("COMMIT;");
}

void Database::rollbackTransaction() {
    execute("ROLLBACK;");
}

void Database::createTables() {
    execute(R"(
        CREATE TABLE IF NOT EXISTS Branches (
            branch_id INTEGER PRIMARY KEY AUTOINCREMENT,
            branch_name TEXT NOT NULL,
            address TEXT,
            manager_id INTEGER,
            FOREIGN KEY (manager_id) REFERENCES Users(user_id)
        );
    )");

    execute(R"(
        CREATE TABLE IF NOT EXISTS Users (
            user_id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL,
            role TEXT NOT NULL,
            credentials TEXT NOT NULL,
            role_branch_id INTEGER,
            status TEXT NOT NULL,
            FOREIGN KEY (role_branch_id) REFERENCES Branches(branch_id)
        );
    )");

    execute(R"(
        CREATE TABLE IF NOT EXISTS Accounts (
            account_number INTEGER PRIMARY KEY AUTOINCREMENT,
            customer_id INTEGER NOT NULL,
            branch_id INTEGER NOT NULL,
            pin TEXT NOT NULL,
            status TEXT NOT NULL,
            created_date TEXT NOT NULL,
            balance REAL NOT NULL DEFAULT 0,
            FOREIGN KEY (customer_id) REFERENCES Users(user_id),
            FOREIGN KEY (branch_id) REFERENCES Branches(branch_id)
        );
    )");

    execute(R"(
        CREATE TABLE IF NOT EXISTS SavingsAccountDetails (
            account_number INTEGER PRIMARY KEY,
            interest_rate REAL,
            min_balance REAL,
            interest_type TEXT,
            FOREIGN KEY (account_number) REFERENCES Accounts(account_number)
        );
    )");

    execute(R"(
        CREATE TABLE IF NOT EXISTS CurrentAccountDetails (
            account_number INTEGER PRIMARY KEY,
            overdraft_limit REAL,
            FOREIGN KEY (account_number) REFERENCES Accounts(account_number)
        );
    )");

    execute(R"(
        CREATE TABLE IF NOT EXISTS FDAccountDetails (
            account_number INTEGER PRIMARY KEY,
            tenure_months INTEGER,
            maturity_date TEXT,
            principal REAL,
            interest_rate REAL,
            auto_renew INTEGER,
            FOREIGN KEY (account_number) REFERENCES Accounts(account_number)
        );
    )");

    execute(R"(
        CREATE TABLE IF NOT EXISTS AccountRequest (
            request_id INTEGER PRIMARY KEY AUTOINCREMENT,
            customer_id INTEGER NOT NULL,
            requested_type TEXT NOT NULL,
            branch_id INTEGER NOT NULL,
            status TEXT NOT NULL,
            requested_on TEXT NOT NULL,
            reviewed_by INTEGER,
            FOREIGN KEY (customer_id) REFERENCES Users(user_id),
            FOREIGN KEY (branch_id) REFERENCES Branches(branch_id),
            FOREIGN KEY (reviewed_by) REFERENCES Users(user_id)
        );
    )");

    execute(R"(
        CREATE TABLE IF NOT EXISTS Transactions (
            transaction_id INTEGER PRIMARY KEY AUTOINCREMENT,
            account_number INTEGER NOT NULL,
            type TEXT NOT NULL,
            amount REAL NOT NULL,
            timestamp TEXT NOT NULL,
            balance_after REAL NOT NULL,
            related_account INTEGER,
            FOREIGN KEY (account_number) REFERENCES Accounts(account_number)
        );
    )");

    execute(R"(
        CREATE TABLE IF NOT EXISTS InterestConfig (
            config_id INTEGER PRIMARY KEY AUTOINCREMENT,
            account_type TEXT NOT NULL,
            rate REAL,
            calculation_type TEXT,
            compounding_frequency TEXT
        );
    )");
}

void Database::seedInitialData() {
    sqlite3_stmt* stmt = prepare("SELECT COUNT(*) FROM Users WHERE user_id IN (1,2);");
    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    if (count > 0) return;

    execute("INSERT INTO Branches (branch_id, branch_name, address, manager_id) "
            "VALUES (1, 'Main Branch', 'City Center', NULL);");

    std::string hashedPin = hashPin("1234");

    execute("INSERT INTO Users (user_id, name, role, credentials, role_branch_id, status) "
            "VALUES (1, 'System Admin', 'ADMIN', '" + hashedPin + "', NULL, 'ACTIVE');");

    execute("INSERT INTO Users (user_id, name, role, credentials, role_branch_id, status) "
            "VALUES (2, 'Branch Manager', 'MANAGER', '" + hashedPin + "', 1, 'ACTIVE');");

    execute("UPDATE Branches SET manager_id = 2 WHERE branch_id = 1;");

    execute("DELETE FROM sqlite_sequence WHERE name='Users' AND seq < 2;");
    execute("UPDATE sqlite_sequence SET seq = 2 WHERE name = 'Users';");
    execute("UPDATE sqlite_sequence SET seq = 1 WHERE name = 'Branches';");
}
