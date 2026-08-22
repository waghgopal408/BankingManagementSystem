#ifndef EXCEPTIONS_H
#define EXCEPTIONS_H

#include <stdexcept>
#include <string>

class ValidationException : public std::runtime_error {
public:
    explicit ValidationException(const std::string& msg) : std::runtime_error(msg) {}
};

class AuthenticationException : public std::runtime_error {
public:
    explicit AuthenticationException(const std::string& msg) : std::runtime_error(msg) {}
};

class AccessControlException : public std::runtime_error {
public:
    explicit AccessControlException(const std::string& msg) : std::runtime_error(msg) {}
};

class AccountNotFoundException : public std::runtime_error {
public:
    explicit AccountNotFoundException(const std::string& msg) : std::runtime_error(msg) {}
};

class DuplicateAccountException : public std::runtime_error {
public:
    explicit DuplicateAccountException(const std::string& msg) : std::runtime_error(msg) {}
};

class InsufficientFundsException : public std::runtime_error {
public:
    explicit InsufficientFundsException(const std::string& msg) : std::runtime_error(msg) {}
};

class DatabaseException : public std::runtime_error {
public:
    explicit DatabaseException(const std::string& msg) : std::runtime_error(msg) {}
};

#endif
