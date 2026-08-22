#ifndef BANKING_SERVICE_H
#define BANKING_SERVICE_H

#include <string>
#include <vector>
#include <memory>
#include "../database/Database.h"
#include "../models/Account.h"

class BankingService {
private:
    Database& db;

    std::unique_ptr<Account> loadAccount(long accountNumber);
    void insertTransaction(long accountNumber, const std::string& type, double amount,
                            double balanceAfter, long relatedAccount);

public:
    explicit BankingService(Database& database);

    // Customer operations
    void viewAccounts(int customerId);
    double checkBalance(long accountNumber, int customerId);
    void deposit(long accountNumber, int customerId, double amount);
    void withdraw(long accountNumber, int customerId, double amount);
    void transfer(long fromAccount, long toAccount, int customerId, double amount);
    void viewTransactionHistory(long accountNumber, int customerId);
    void requestNewAccount(int customerId, const std::string& requestedType, int branchId);

    // Manager operations
    void viewBranchCustomers(int branchId);
    void viewBranchAccounts(int branchId);
    void viewAccountRequests(int branchId);
    void approveRequest(long requestId, int managerId);
    void rejectRequest(long requestId, int managerId);
    void viewBranchTransactions(int branchId);

    // Admin operations
    int createUser(const std::string& name, const std::string& pin, const std::string& role, int branchId);
    int createBranch(const std::string& name, const std::string& address);
    void viewAllUsers();
    void viewAllBranches();
    void viewAllAccounts();
    void viewAllTransactions();
    void viewAllRequests();

    void createAccountFromRequest(long requestId, const std::string& requestedType,
                                   int customerId, int branchId);
};

#endif
