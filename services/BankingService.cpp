#include "BankingService.h"
#include "PasswordUtil.h"
#include "../exceptions/Exceptions.h"
#include <iostream>
#include <iomanip>
#include <ctime>

static std::string currentTimestamp() {
    std::time_t t = std::time(nullptr);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    return std::string(buf);
}

BankingService::BankingService(Database& database) : db(database) {}

std::unique_ptr<Account> BankingService::loadAccount(long accountNumber) {
    sqlite3_stmt* stmt = db.prepare(
        "SELECT customer_id, branch_id, balance, status FROM Accounts WHERE account_number = ?;");
    sqlite3_bind_int64(stmt, 1, accountNumber);

    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        throw AccountNotFoundException("Account not found.");
    }

    int custId = sqlite3_column_int(stmt, 0);
    int branchId = sqlite3_column_int(stmt, 1);
    double balance = sqlite3_column_double(stmt, 2);
    std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
    sqlite3_finalize(stmt);

    sqlite3_stmt* sv = db.prepare(
        "SELECT interest_rate, min_balance, interest_type FROM SavingsAccountDetails WHERE account_number = ?;");
    sqlite3_bind_int64(sv, 1, accountNumber);
    if (sqlite3_step(sv) == SQLITE_ROW) {
        double rate = sqlite3_column_double(sv, 0);
        double minBal = sqlite3_column_double(sv, 1);
        std::string type = reinterpret_cast<const char*>(sqlite3_column_text(sv, 2));
        sqlite3_finalize(sv);
        return std::make_unique<SavingsAccount>(accountNumber, custId, branchId, balance, status,
                                                 rate, minBal, type);
    }
    sqlite3_finalize(sv);

    sqlite3_stmt* cu = db.prepare(
        "SELECT overdraft_limit FROM CurrentAccountDetails WHERE account_number = ?;");
    sqlite3_bind_int64(cu, 1, accountNumber);
    if (sqlite3_step(cu) == SQLITE_ROW) {
        double overdraft = sqlite3_column_double(cu, 0);
        sqlite3_finalize(cu);
        return std::make_unique<CurrentAccount>(accountNumber, custId, branchId, balance, status, overdraft);
    }
    sqlite3_finalize(cu);

    sqlite3_stmt* fd = db.prepare(
        "SELECT tenure_months, principal FROM FDAccountDetails WHERE account_number = ?;");
    sqlite3_bind_int64(fd, 1, accountNumber);
    if (sqlite3_step(fd) == SQLITE_ROW) {
        int tenure = sqlite3_column_int(fd, 0);
        double principal = sqlite3_column_double(fd, 1);
        sqlite3_finalize(fd);
        return std::make_unique<FDAccount>(accountNumber, custId, branchId, balance, status, tenure, principal);
    }
    sqlite3_finalize(fd);

    throw DatabaseException("Account has no matching detail record.");
}

void BankingService::insertTransaction(long accountNumber, const std::string& type, double amount,
                                        double balanceAfter, long relatedAccount) {
    sqlite3_stmt* stmt = db.prepare(
        "INSERT INTO Transactions (account_number, type, amount, timestamp, balance_after, related_account) "
        "VALUES (?, ?, ?, ?, ?, ?);");
    sqlite3_bind_int64(stmt, 1, accountNumber);
    sqlite3_bind_text(stmt, 2, type.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 3, amount);
    sqlite3_bind_text(stmt, 4, currentTimestamp().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 5, balanceAfter);
    if (relatedAccount > 0) {
        sqlite3_bind_int64(stmt, 6, relatedAccount);
    } else {
        sqlite3_bind_null(stmt, 6);
    }
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        throw DatabaseException("Failed to record transaction.");
    }
    sqlite3_finalize(stmt);
}

void BankingService::viewAccounts(int customerId) {
    sqlite3_stmt* stmt = db.prepare(
        "SELECT account_number, branch_id, status, balance FROM Accounts WHERE customer_id = ?;");
    sqlite3_bind_int(stmt, 1, customerId);

    bool found = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        found = true;
        long accNum = sqlite3_column_int64(stmt, 0);
        int branchId = sqlite3_column_int(stmt, 1);
        std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        double balance = sqlite3_column_double(stmt, 3);
        std::cout << "Account: " << accNum << " | Branch: " << branchId
                  << " | Status: " << status << " | Balance: " << std::fixed
                  << std::setprecision(2) << balance << "\n";
    }
    sqlite3_finalize(stmt);
    if (!found) std::cout << "No accounts found.\n";
}

double BankingService::checkBalance(long accountNumber, int customerId) {
    auto acc = loadAccount(accountNumber);
    if (acc->getCustomerId() != customerId) {
        throw AccessControlException("You do not own this account.");
    }
    return acc->getBalance();
}

void BankingService::deposit(long accountNumber, int customerId, double amount) {
    if (amount <= 0) throw ValidationException("Deposit amount must be positive.");

    auto acc = loadAccount(accountNumber);
    if (acc->getCustomerId() != customerId) {
        throw AccessControlException("You do not own this account.");
    }

    double newBalance = acc->getBalance() + amount;

    sqlite3_stmt* stmt = db.prepare("UPDATE Accounts SET balance = ? WHERE account_number = ?;");
    sqlite3_bind_double(stmt, 1, newBalance);
    sqlite3_bind_int64(stmt, 2, accountNumber);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        throw DatabaseException("Deposit failed.");
    }
    sqlite3_finalize(stmt);

    insertTransaction(accountNumber, "DEPOSIT", amount, newBalance, -1);
}

void BankingService::withdraw(long accountNumber, int customerId, double amount) {
    if (amount <= 0) throw ValidationException("Withdrawal amount must be positive.");

    auto acc = loadAccount(accountNumber);
    if (acc->getCustomerId() != customerId) {
        throw AccessControlException("You do not own this account.");
    }
    if (!acc->canWithdraw(amount)) {
        throw InsufficientFundsException("Insufficient funds for this withdrawal.");
    }

    double newBalance = acc->getBalance() - amount;

    sqlite3_stmt* stmt = db.prepare("UPDATE Accounts SET balance = ? WHERE account_number = ?;");
    sqlite3_bind_double(stmt, 1, newBalance);
    sqlite3_bind_int64(stmt, 2, accountNumber);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        throw DatabaseException("Withdrawal failed.");
    }
    sqlite3_finalize(stmt);

    insertTransaction(accountNumber, "WITHDRAW", amount, newBalance, -1);
}

void BankingService::transfer(long fromAccount, long toAccount, int customerId, double amount) {
    if (fromAccount == toAccount) {
        throw ValidationException("Source and destination accounts must differ.");
    }
    if (amount <= 0) {
        throw ValidationException("Transfer amount must be positive.");
    }

    auto source = loadAccount(fromAccount);
    if (source->getCustomerId() != customerId) {
        throw AccessControlException("You do not own the source account.");
    }
    auto destination = loadAccount(toAccount);

    if (!source->canWithdraw(amount)) {
        throw InsufficientFundsException("Insufficient funds for this transfer.");
    }

    double newSourceBalance = source->getBalance() - amount;
    double newDestBalance = destination->getBalance() + amount;

    db.beginTransaction();
    try {
        sqlite3_stmt* s1 = db.prepare("UPDATE Accounts SET balance = ? WHERE account_number = ?;");
        sqlite3_bind_double(s1, 1, newSourceBalance);
        sqlite3_bind_int64(s1, 2, fromAccount);
        if (sqlite3_step(s1) != SQLITE_DONE) { sqlite3_finalize(s1); throw DatabaseException("Transfer debit failed."); }
        sqlite3_finalize(s1);

        sqlite3_stmt* s2 = db.prepare("UPDATE Accounts SET balance = ? WHERE account_number = ?;");
        sqlite3_bind_double(s2, 1, newDestBalance);
        sqlite3_bind_int64(s2, 2, toAccount);
        if (sqlite3_step(s2) != SQLITE_DONE) { sqlite3_finalize(s2); throw DatabaseException("Transfer credit failed."); }
        sqlite3_finalize(s2);

        insertTransaction(fromAccount, "TRANSFER", amount, newSourceBalance, toAccount);
        insertTransaction(toAccount, "TRANSFER", amount, newDestBalance, fromAccount);

        db.commitTransaction();
    } catch (...) {
        db.rollbackTransaction();
        throw;
    }
}

void BankingService::viewTransactionHistory(long accountNumber, int customerId) {
    auto acc = loadAccount(accountNumber);
    if (acc->getCustomerId() != customerId) {
        throw AccessControlException("You do not own this account.");
    }

    sqlite3_stmt* stmt = db.prepare(
        "SELECT transaction_id, type, amount, timestamp, balance_after, related_account "
        "FROM Transactions WHERE account_number = ? ORDER BY transaction_id;");
    sqlite3_bind_int64(stmt, 1, accountNumber);

    bool found = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        found = true;
        long id = sqlite3_column_int64(stmt, 0);
        std::string type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        double amount = sqlite3_column_double(stmt, 2);
        std::string ts = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        double balAfter = sqlite3_column_double(stmt, 4);
        std::cout << "#" << id << " [" << ts << "] " << type << " " << std::fixed
                  << std::setprecision(2) << amount << " -> Balance: " << balAfter << "\n";
    }
    sqlite3_finalize(stmt);
    if (!found) std::cout << "No transactions found.\n";
}

void BankingService::requestNewAccount(int customerId, const std::string& requestedType, int branchId) {
    if (requestedType != "SAVINGS" && requestedType != "CURRENT" && requestedType != "FD") {
        throw ValidationException("Invalid account type requested.");
    }

    sqlite3_stmt* check = db.prepare("SELECT COUNT(*) FROM Branches WHERE branch_id = ?;");
    sqlite3_bind_int(check, 1, branchId);
    sqlite3_step(check);
    int branchCount = sqlite3_column_int(check, 0);
    sqlite3_finalize(check);
    if (branchCount == 0) {
        throw ValidationException("Invalid branch.");
    }

    sqlite3_stmt* dup = db.prepare(
        "SELECT COUNT(*) FROM AccountRequest WHERE customer_id = ? AND requested_type = ? AND status = 'PENDING';");
    sqlite3_bind_int(dup, 1, customerId);
    sqlite3_bind_text(dup, 2, requestedType.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(dup);
    int dupCount = sqlite3_column_int(dup, 0);
    sqlite3_finalize(dup);
    if (dupCount > 0) {
        throw DuplicateAccountException("You already have a pending request of this type.");
    }

    sqlite3_stmt* stmt = db.prepare(
        "INSERT INTO AccountRequest (customer_id, requested_type, branch_id, status, requested_on, reviewed_by) "
        "VALUES (?, ?, ?, 'PENDING', ?, NULL);");
    sqlite3_bind_int(stmt, 1, customerId);
    sqlite3_bind_text(stmt, 2, requestedType.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, branchId);
    sqlite3_bind_text(stmt, 4, currentTimestamp().c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        throw DatabaseException("Failed to create account request.");
    }
    sqlite3_finalize(stmt);
    std::cout << "Account request submitted. Awaiting manager approval.\n";
}

void BankingService::viewBranchCustomers(int branchId) {
    sqlite3_stmt* stmt = db.prepare(
        "SELECT DISTINCT u.user_id, u.name, u.status FROM Users u "
        "JOIN Accounts a ON a.customer_id = u.user_id WHERE a.branch_id = ?;");
    sqlite3_bind_int(stmt, 1, branchId);

    bool found = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        found = true;
        int id = sqlite3_column_int(stmt, 0);
        std::string name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        std::cout << "ID: " << id << " | Name: " << name << " | Status: " << status << "\n";
    }
    sqlite3_finalize(stmt);
    if (!found) std::cout << "No customers found for this branch.\n";
}

void BankingService::viewBranchAccounts(int branchId) {
    sqlite3_stmt* stmt = db.prepare(
        "SELECT account_number, customer_id, status, balance FROM Accounts WHERE branch_id = ?;");
    sqlite3_bind_int(stmt, 1, branchId);

    bool found = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        found = true;
        long accNum = sqlite3_column_int64(stmt, 0);
        int custId = sqlite3_column_int(stmt, 1);
        std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        double balance = sqlite3_column_double(stmt, 3);
        std::cout << "Account: " << accNum << " | Customer: " << custId
                  << " | Status: " << status << " | Balance: " << std::fixed
                  << std::setprecision(2) << balance << "\n";
    }
    sqlite3_finalize(stmt);
    if (!found) std::cout << "No accounts found for this branch.\n";
}

void BankingService::viewAccountRequests(int branchId) {
    sqlite3_stmt* stmt = db.prepare(
        "SELECT request_id, customer_id, requested_type, status, requested_on "
        "FROM AccountRequest WHERE branch_id = ?;");
    sqlite3_bind_int(stmt, 1, branchId);

    bool found = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        found = true;
        long id = sqlite3_column_int64(stmt, 0);
        int custId = sqlite3_column_int(stmt, 1);
        std::string type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        std::string reqOn = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        std::cout << "Request#" << id << " | Customer: " << custId << " | Type: " << type
                  << " | Status: " << status << " | On: " << reqOn << "\n";
    }
    sqlite3_finalize(stmt);
    if (!found) std::cout << "No account requests for this branch.\n";
}

void BankingService::createAccountFromRequest(long requestId, const std::string& requestedType,
                                               int customerId, int branchId) {
    std::string today = currentTimestamp();

    sqlite3_stmt* accStmt = db.prepare(
        "INSERT INTO Accounts (customer_id, branch_id, pin, status, created_date, balance) "
        "VALUES (?, ?, '0000', 'ACTIVE', ?, 0);");
    sqlite3_bind_int(accStmt, 1, customerId);
    sqlite3_bind_int(accStmt, 2, branchId);
    sqlite3_bind_text(accStmt, 3, today.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(accStmt) != SQLITE_DONE) {
        sqlite3_finalize(accStmt);
        throw DatabaseException("Failed to create account.");
    }
    sqlite3_finalize(accStmt);

    long accountNumber = sqlite3_last_insert_rowid(db.getHandle());

    if (requestedType == "SAVINGS") {
        sqlite3_stmt* stmt = db.prepare(
            "INSERT INTO SavingsAccountDetails (account_number, interest_rate, min_balance, interest_type) "
            "VALUES (?, 4.0, 1000, 'SIMPLE');");
        sqlite3_bind_int64(stmt, 1, accountNumber);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    } else if (requestedType == "CURRENT") {
        sqlite3_stmt* stmt = db.prepare(
            "INSERT INTO CurrentAccountDetails (account_number, overdraft_limit) VALUES (?, 5000);");
        sqlite3_bind_int64(stmt, 1, accountNumber);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    } else if (requestedType == "FD") {
        sqlite3_stmt* stmt = db.prepare(
            "INSERT INTO FDAccountDetails (account_number, tenure_months, maturity_date, principal, interest_rate, auto_renew) "
            "VALUES (?, 12, '', 0, 6.5, 0);");
        sqlite3_bind_int64(stmt, 1, accountNumber);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

void BankingService::approveRequest(long requestId, int managerId) {
    sqlite3_stmt* stmt = db.prepare(
        "SELECT customer_id, requested_type, branch_id, status FROM AccountRequest WHERE request_id = ?;");
    sqlite3_bind_int64(stmt, 1, requestId);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        throw ValidationException("Invalid account request.");
    }
    int customerId = sqlite3_column_int(stmt, 0);
    std::string type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    int branchId = sqlite3_column_int(stmt, 2);
    std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
    sqlite3_finalize(stmt);

    if (status != "PENDING") {
        throw ValidationException("Request has already been reviewed.");
    }

    db.beginTransaction();
    try {
        createAccountFromRequest(requestId, type, customerId, branchId);

        sqlite3_stmt* upd = db.prepare(
            "UPDATE AccountRequest SET status = 'APPROVED', reviewed_by = ? WHERE request_id = ?;");
        sqlite3_bind_int(upd, 1, managerId);
        sqlite3_bind_int64(upd, 2, requestId);
        if (sqlite3_step(upd) != SQLITE_DONE) { sqlite3_finalize(upd); throw DatabaseException("Approval failed."); }
        sqlite3_finalize(upd);

        db.commitTransaction();
    } catch (...) {
        db.rollbackTransaction();
        throw;
    }
}

void BankingService::rejectRequest(long requestId, int managerId) {
    sqlite3_stmt* stmt = db.prepare("SELECT status FROM AccountRequest WHERE request_id = ?;");
    sqlite3_bind_int64(stmt, 1, requestId);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        throw ValidationException("Invalid account request.");
    }
    std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
    sqlite3_finalize(stmt);

    if (status != "PENDING") {
        throw ValidationException("Request has already been reviewed.");
    }

    sqlite3_stmt* upd = db.prepare(
        "UPDATE AccountRequest SET status = 'REJECTED', reviewed_by = ? WHERE request_id = ?;");
    sqlite3_bind_int(upd, 1, managerId);
    sqlite3_bind_int64(upd, 2, requestId);
    if (sqlite3_step(upd) != SQLITE_DONE) {
        sqlite3_finalize(upd);
        throw DatabaseException("Rejection failed.");
    }
    sqlite3_finalize(upd);
}

void BankingService::viewBranchTransactions(int branchId) {
    sqlite3_stmt* stmt = db.prepare(
        "SELECT t.transaction_id, t.account_number, t.type, t.amount, t.timestamp, t.balance_after "
        "FROM Transactions t JOIN Accounts a ON a.account_number = t.account_number "
        "WHERE a.branch_id = ? ORDER BY t.transaction_id;");
    sqlite3_bind_int(stmt, 1, branchId);

    bool found = false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        found = true;
        long id = sqlite3_column_int64(stmt, 0);
        long accNum = sqlite3_column_int64(stmt, 1);
        std::string type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        double amount = sqlite3_column_double(stmt, 3);
        std::string ts = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        double balAfter = sqlite3_column_double(stmt, 5);
        std::cout << "#" << id << " Acc:" << accNum << " [" << ts << "] " << type << " "
                  << std::fixed << std::setprecision(2) << amount << " -> " << balAfter << "\n";
    }
    sqlite3_finalize(stmt);
    if (!found) std::cout << "No transactions found for this branch.\n";
}

int BankingService::createUser(const std::string& name, const std::string& pin,
                                const std::string& role, int branchId) {
    if (name.empty() || pin.empty()) {
        throw ValidationException("Name and PIN are required.");
    }
    if (role != "CUSTOMER" && role != "MANAGER" && role != "ADMIN") {
        throw ValidationException("Invalid role.");
    }

    std::string hashed = hashPin(pin);

    sqlite3_stmt* stmt = db.prepare(
        "INSERT INTO Users (name, role, credentials, role_branch_id, status) VALUES (?, ?, ?, ?, 'ACTIVE');");
    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, role.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, hashed.c_str(), -1, SQLITE_TRANSIENT);
    if (branchId > 0) sqlite3_bind_int(stmt, 4, branchId);
    else sqlite3_bind_null(stmt, 4);

    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        throw DatabaseException("Failed to create user.");
    }
    sqlite3_finalize(stmt);
    long newId = sqlite3_last_insert_rowid(db.getHandle());

    if (role == "MANAGER" && branchId > 0) {
        sqlite3_stmt* upd = db.prepare("UPDATE Branches SET manager_id = ? WHERE branch_id = ?;");
        sqlite3_bind_int64(upd, 1, newId);
        sqlite3_bind_int(upd, 2, branchId);
        sqlite3_step(upd);
        sqlite3_finalize(upd);
    }

    return static_cast<int>(newId);
}

int BankingService::createBranch(const std::string& name, const std::string& address) {
    if (name.empty()) {
        throw ValidationException("Branch name is required.");
    }
    sqlite3_stmt* stmt = db.prepare("INSERT INTO Branches (branch_name, address, manager_id) VALUES (?, ?, NULL);");
    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, address.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        throw DatabaseException("Failed to create branch.");
    }
    sqlite3_finalize(stmt);
    return static_cast<int>(sqlite3_last_insert_rowid(db.getHandle()));
}

void BankingService::viewAllUsers() {
    sqlite3_stmt* stmt = db.prepare("SELECT user_id, name, role, status FROM Users;");
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int id = sqlite3_column_int(stmt, 0);
        std::string name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        std::string role = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        std::cout << "ID: " << id << " | " << name << " | " << role << " | " << status << "\n";
    }
    sqlite3_finalize(stmt);
}

void BankingService::viewAllBranches() {
    sqlite3_stmt* stmt = db.prepare("SELECT branch_id, branch_name, address, manager_id FROM Branches;");
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int id = sqlite3_column_int(stmt, 0);
        std::string name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        std::string address = sqlite3_column_text(stmt, 2) ? reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2)) : "";
        bool hasManager = sqlite3_column_type(stmt, 3) != SQLITE_NULL;
        std::cout << "Branch " << id << ": " << name << " | " << address << " | Manager: "
                  << (hasManager ? std::to_string(sqlite3_column_int(stmt, 3)) : "none") << "\n";
    }
    sqlite3_finalize(stmt);
}

void BankingService::viewAllAccounts() {
    sqlite3_stmt* stmt = db.prepare("SELECT account_number, customer_id, branch_id, status, balance FROM Accounts;");
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        long accNum = sqlite3_column_int64(stmt, 0);
        int custId = sqlite3_column_int(stmt, 1);
        int branchId = sqlite3_column_int(stmt, 2);
        std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        double balance = sqlite3_column_double(stmt, 4);
        std::cout << "Account: " << accNum << " | Customer: " << custId << " | Branch: " << branchId
                  << " | Status: " << status << " | Balance: " << std::fixed
                  << std::setprecision(2) << balance << "\n";
    }
    sqlite3_finalize(stmt);
}

void BankingService::viewAllTransactions() {
    sqlite3_stmt* stmt = db.prepare(
        "SELECT transaction_id, account_number, type, amount, timestamp, balance_after FROM Transactions;");
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        long id = sqlite3_column_int64(stmt, 0);
        long accNum = sqlite3_column_int64(stmt, 1);
        std::string type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        double amount = sqlite3_column_double(stmt, 3);
        std::string ts = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        double balAfter = sqlite3_column_double(stmt, 5);
        std::cout << "#" << id << " Acc:" << accNum << " [" << ts << "] " << type << " "
                  << std::fixed << std::setprecision(2) << amount << " -> " << balAfter << "\n";
    }
    sqlite3_finalize(stmt);
}

void BankingService::viewAllRequests() {
    sqlite3_stmt* stmt = db.prepare(
        "SELECT request_id, customer_id, requested_type, branch_id, status, requested_on FROM AccountRequest;");
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        long id = sqlite3_column_int64(stmt, 0);
        int custId = sqlite3_column_int(stmt, 1);
        std::string type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        int branchId = sqlite3_column_int(stmt, 3);
        std::string status = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        std::string reqOn = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
        std::cout << "Request#" << id << " | Customer: " << custId << " | Type: " << type
                  << " | Branch: " << branchId << " | Status: " << status << " | On: " << reqOn << "\n";
    }
    sqlite3_finalize(stmt);
}
