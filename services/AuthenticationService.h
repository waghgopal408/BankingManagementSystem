#ifndef AUTHENTICATION_SERVICE_H
#define AUTHENTICATION_SERVICE_H

#include <string>
#include <map>
#include <memory>
#include "../database/Database.h"
#include "../models/User.h"

class AuthenticationService {
private:
    Database& db;
    std::map<int, int> failedAttempts;

    static const int MAX_ATTEMPTS = 3;

public:
    explicit AuthenticationService(Database& database);

    int registerCustomer(const std::string& name, const std::string& pin, const std::string& confirmPin);
    std::unique_ptr<User> login(int userId, const std::string& pin);
};

#endif
