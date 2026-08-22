#include "AuthenticationService.h"
#include "PasswordUtil.h"
#include "../exceptions/Exceptions.h"

AuthenticationService::AuthenticationService(Database& database) : db(database) {}

int AuthenticationService::registerCustomer(const std::string& name, const std::string& pin,
                                             const std::string& confirmPin) {
    if (name.empty()) {
        throw ValidationException("Name cannot be empty.");
    }
    if (pin.empty()) {
        throw ValidationException("PIN cannot be empty.");
    }
    if (pin != confirmPin) {
        throw ValidationException("PIN and confirmation do not match.");
    }

    std::string hashed = hashPin(pin);

    sqlite3_stmt* stmt = db.prepare(
        "INSERT INTO Users (name, role, credentials, role_branch_id, status) "
        "VALUES (?, 'CUSTOMER', ?, NULL, 'ACTIVE');");

    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, hashed.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        throw DatabaseException("Failed to register customer.");
    }
    sqlite3_finalize(stmt);

    return static_cast<int>(sqlite3_last_insert_rowid(db.getHandle()));
}

std::unique_ptr<User> AuthenticationService::login(int userId, const std::string& pin) {
    if (failedAttempts[userId] >= MAX_ATTEMPTS) {
        throw AccessControlException("Account locked due to too many failed attempts.");
    }

    sqlite3_stmt* stmt = db.prepare(
        "SELECT name, role, credentials, role_branch_id, status FROM Users WHERE user_id = ?;");
    sqlite3_bind_int(stmt, 1, userId);

    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        throw AuthenticationException("Invalid User ID.");
    }

    std::string name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
    std::string role = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    std::string storedHash = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
    bool hasBranch = sqlite3_column_type(stmt, 3) != SQLITE_NULL;
    int branchId = hasBranch ? sqlite3_column_int(stmt, 3) : -1;
    std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
    sqlite3_finalize(stmt);

    if (status != "ACTIVE") {
        throw AuthenticationException("Account is not active.");
    }

    if (hashPin(pin) != storedHash) {
        failedAttempts[userId]++;
        throw AuthenticationException("Incorrect PIN.");
    }

    failedAttempts[userId] = 0;

    if (role == "CUSTOMER") {
        return std::make_unique<Customer>(userId, name, status);
    } else if (role == "MANAGER") {
        return std::make_unique<Manager>(userId, name, status, branchId);
    } else if (role == "ADMIN") {
        return std::make_unique<Admin>(userId, name, status);
    }

    throw AuthenticationException("Unknown role for this user.");
}
