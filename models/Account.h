#ifndef ACCOUNT_H
#define ACCOUNT_H

#include <string>
#include "../exceptions/Exceptions.h"

class Account {
protected:
    long accountNumber;
    int customerId;
    int branchId;
    double balance;
    std::string status;

public:
    Account(long accNum, int custId, int branch, double bal, const std::string& st)
        : accountNumber(accNum), customerId(custId), branchId(branch), balance(bal), status(st) {}

    virtual ~Account() = default;

    long getAccountNumber() const { return accountNumber; }
    int getCustomerId() const { return customerId; }
    int getBranchId() const { return branchId; }
    double getBalance() const { return balance; }

    // Checks if a withdrawal amount is allowed for this account type.
    // Different account types allow different limits (polymorphism).
    virtual bool canWithdraw(double amount) const {
        return amount <= balance;
    }

    virtual std::string getAccountType() const {
        return "GENERIC";
    }
};

class SavingsAccount : public Account {
private:
    double interestRate;
    double minBalance;
    std::string interestType;

public:
    SavingsAccount(long accNum, int custId, int branch, double bal, const std::string& st,
                   double rate, double minBal, const std::string& intType)
        : Account(accNum, custId, branch, bal, st),
          interestRate(rate), minBalance(minBal), interestType(intType) {}

    bool canWithdraw(double amount) const override {
        return (balance - amount) >= minBalance;
    }

    std::string getAccountType() const override {
        return "SAVINGS";
    }
};

class CurrentAccount : public Account {
private:
    double overdraftLimit;

public:
    CurrentAccount(long accNum, int custId, int branch, double bal, const std::string& st,
                   double overdraft)
        : Account(accNum, custId, branch, bal, st), overdraftLimit(overdraft) {}

    bool canWithdraw(double amount) const override {
        return amount <= (balance + overdraftLimit);
    }

    std::string getAccountType() const override {
        return "CURRENT";
    }
};

class FDAccount : public Account {
private:
    int tenureMonths;
    double principal;

public:
    FDAccount(long accNum, int custId, int branch, double bal, const std::string& st,
              int tenure, double princ)
        : Account(accNum, custId, branch, bal, st), tenureMonths(tenure), principal(princ) {}

    bool canWithdraw(double amount) const override {
        // FD accounts are locked-in; no withdrawals before maturity.
        return false;
    }

    std::string getAccountType() const override {
        return "FD";
    }
};

#endif
