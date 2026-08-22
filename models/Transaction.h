#ifndef TRANSACTION_H
#define TRANSACTION_H

#include <string>

class Transaction {
public:
    long transactionId;
    long accountNumber;
    std::string type;
    double amount;
    std::string timestamp;
    double balanceAfter;
    long relatedAccount;

    Transaction(long id, long accNum, const std::string& t, double amt,
                const std::string& ts, double balAfter, long related)
        : transactionId(id), accountNumber(accNum), type(t), amount(amt),
          timestamp(ts), balanceAfter(balAfter), relatedAccount(related) {}
};

#endif
