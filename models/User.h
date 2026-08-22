#ifndef USER_H
#define USER_H

#include <string>

class User {
protected:
    int userId;
    std::string name;
    std::string role;
    std::string status;

public:
    User(int id, const std::string& n, const std::string& r, const std::string& s)
        : userId(id), name(n), role(r), status(s) {}

    virtual ~User() = default;

    int getUserId() const { return userId; }
    std::string getName() const { return name; }
    std::string getRole() const { return role; }
    std::string getStatus() const { return status; }

    virtual std::string getMenuTitle() const {
        return "USER MENU";
    }
};

class Customer : public User {
public:
    Customer(int id, const std::string& n, const std::string& s)
        : User(id, n, "CUSTOMER", s) {}

    std::string getMenuTitle() const override {
        return "CUSTOMER MENU";
    }
};

class Manager : public User {
private:
    int branchId;

public:
    Manager(int id, const std::string& n, const std::string& s, int branch)
        : User(id, n, "MANAGER", s), branchId(branch) {}

    int getBranchId() const { return branchId; }

    std::string getMenuTitle() const override {
        return "MANAGER MENU";
    }
};

class Admin : public User {
public:
    Admin(int id, const std::string& n, const std::string& s)
        : User(id, n, "ADMIN", s) {}

    std::string getMenuTitle() const override {
        return "ADMIN MENU";
    }
};

#endif
