#include "Menu.h"
#include "../exceptions/Exceptions.h"
#include <iostream>
#include <limits>

#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

static std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string value;
    if (!std::getline(std::cin, value)) {
        std::cout << "\nNo more input. Exiting.\n";
        std::exit(0);
    }
    return value;
}

static int readInt(const std::string& prompt) {
    std::cout << prompt;
    int value;
    while (!(std::cin >> value)) {
        if (std::cin.eof()) {
            std::cout << "\nNo more input. Exiting.\n";
            std::exit(0);
        }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "Invalid input, try again: ";
    }
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    return value;
}

static double readDouble(const std::string& prompt) {
    std::cout << prompt;
    double value;
    while (!(std::cin >> value)) {
        if (std::cin.eof()) {
            std::cout << "\nNo more input. Exiting.\n";
            std::exit(0);
        }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "Invalid input, try again: ";
    }
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    return value;
}

#ifdef _WIN32
static std::string readMaskedPin(const std::string& prompt) {
    std::cout << prompt;
    std::string pin;
    char ch;
    while ((ch = _getch()) != '\r' && ch != '\n') {
        if (ch == '\b') {
            if (!pin.empty()) {
                pin.pop_back();
                std::cout << "\b \b";
            }
        } else {
            pin.push_back(ch);
            std::cout << '*';
        }
    }
    std::cout << "\n";
    return pin;
}
#else
static std::string readMaskedPin(const std::string& prompt) {
    std::cout << prompt;
    termios oldSettings{}, newSettings{};
    tcgetattr(STDIN_FILENO, &oldSettings);
    newSettings = oldSettings;
    newSettings.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &newSettings);

    std::string pin;
    bool ok = static_cast<bool>(std::getline(std::cin, pin));

    tcsetattr(STDIN_FILENO, TCSANOW, &oldSettings);
    std::cout << "\n";

    if (!ok) {
        std::cout << "No more input. Exiting.\n";
        std::exit(0);
    }
    return pin;
}
#endif

Menu::Menu(Database& database) : db(database), authService(database), bankingService(database) {}

void Menu::run() {
    while (true) {
        std::cout << "\n========================================\n";
        std::cout << "       BANKING MANAGEMENT SYSTEM\n";
        std::cout << "========================================\n";
        std::cout << "1. Register\n2. Login\n3. Exit\n";
        int choice = readInt("Enter choice: ");

        switch (choice) {
            case 1: handleRegister(); break;
            case 2: handleLogin(); break;
            case 3: std::cout << "Goodbye!\n"; return;
            default: std::cout << "Invalid menu choice.\n";
        }
    }
}

void Menu::handleRegister() {
    std::cout << "\n========================================\n";
    std::cout << "          CUSTOMER REGISTRATION\n";
    std::cout << "========================================\n";

    std::string name = readLine("Enter Name: ");
    std::string pin = readMaskedPin("Enter PIN: ");
    std::string confirmPin = readMaskedPin("Confirm PIN: ");

    try {
        int userId = authService.registerCustomer(name, pin, confirmPin);
        std::cout << "\nRegistration successful!\n";
        std::cout << "Your User ID: " << userId << "\n";
        std::cout << "Please use this ID to login.\n";
    } catch (const ValidationException& e) {
        std::cout << "Validation error: " << e.what() << "\n";
    } catch (const DatabaseException& e) {
        std::cout << "Database error: " << e.what() << "\n";
    }
}

void Menu::handleLogin() {
    std::cout << "\n=================================\n";
    std::cout << "      BANKING MANAGEMENT SYSTEM\n";
    std::cout << "=================================\n";

    int userId = readInt("User ID: ");
    std::string pin = readMaskedPin("PIN: ");

    try {
        std::unique_ptr<User> user = authService.login(userId, pin);
        std::cout << "\nLogin successful.\n";
        std::cout << "Welcome, " << user->getName() << "!\n";

        if (auto* customer = dynamic_cast<Customer*>(user.get())) {
            customerMenu(customer);
        } else if (auto* manager = dynamic_cast<Manager*>(user.get())) {
            managerMenu(manager);
        } else if (auto* admin = dynamic_cast<Admin*>(user.get())) {
            adminMenu(admin);
        }
    } catch (const AuthenticationException& e) {
        std::cout << "Login failed: " << e.what() << "\n";
    } catch (const AccessControlException& e) {
        std::cout << "Access denied: " << e.what() << "\n";
    }
}

void Menu::customerMenu(Customer* customer) {
    bool loggedIn = true;
    while (loggedIn) {
        std::cout << "\n========================================\n";
        std::cout << "             CUSTOMER MENU\n";
        std::cout << "========================================\n";
        std::cout << "1. View Profile\n2. View Accounts\n3. Check Balance\n4. Deposit\n"
                  << "5. Withdraw\n6. Transfer Money\n7. Transaction History\n"
                  << "8. Request New Account\n9. Logout\n";
        int choice = readInt("Enter choice: ");

        try {
            switch (choice) {
                case 1:
                    std::cout << "User ID: " << customer->getUserId() << "\nName: " << customer->getName()
                              << "\nRole: " << customer->getRole() << "\nStatus: " << customer->getStatus() << "\n";
                    break;
                case 2:
                    bankingService.viewAccounts(customer->getUserId());
                    break;
                case 3: {
                    long accNum = readInt("Enter Account Number: ");
                    double bal = bankingService.checkBalance(accNum, customer->getUserId());
                    std::cout << "Balance: " << bal << "\n";
                    break;
                }
                case 4: {
                    long accNum = readInt("Enter Account Number: ");
                    double amount = readDouble("Enter Amount: ");
                    bankingService.deposit(accNum, customer->getUserId(), amount);
                    std::cout << "Deposit successful.\n";
                    break;
                }
                case 5: {
                    long accNum = readInt("Enter Account Number: ");
                    double amount = readDouble("Enter Amount: ");
                    bankingService.withdraw(accNum, customer->getUserId(), amount);
                    std::cout << "Withdrawal successful.\n";
                    break;
                }
                case 6: {
                    long fromAcc = readInt("From Account: ");
                    long toAcc = readInt("To Account: ");
                    double amount = readDouble("Enter Amount: ");
                    bankingService.transfer(fromAcc, toAcc, customer->getUserId(), amount);
                    std::cout << "Transfer successful.\n";
                    break;
                }
                case 7: {
                    long accNum = readInt("Enter Account Number: ");
                    bankingService.viewTransactionHistory(accNum, customer->getUserId());
                    break;
                }
                case 8: {
                    std::cout << "Account Types: SAVINGS, CURRENT, FD\n";
                    std::string type = readLine("Enter requested type: ");
                    int branchId = readInt("Enter Branch ID: ");
                    bankingService.requestNewAccount(customer->getUserId(), type, branchId);
                    break;
                }
                case 9:
                    std::cout << "Logging out...\n";
                    loggedIn = false;
                    break;
                default:
                    std::cout << "Invalid menu choice.\n";
            }
        } catch (const ValidationException& e) {
            std::cout << "Validation error: " << e.what() << "\n";
        } catch (const AccessControlException& e) {
            std::cout << "Access denied: " << e.what() << "\n";
        } catch (const AccountNotFoundException& e) {
            std::cout << "Account error: " << e.what() << "\n";
        } catch (const InsufficientFundsException& e) {
            std::cout << "Transaction error: " << e.what() << "\n";
        } catch (const DuplicateAccountException& e) {
            std::cout << "Duplicate: " << e.what() << "\n";
        } catch (const DatabaseException& e) {
            std::cout << "Database error: " << e.what() << "\n";
        }
    }
}

void Menu::managerMenu(Manager* manager) {
    bool loggedIn = true;
    while (loggedIn) {
        std::cout << "\n========================================\n";
        std::cout << "             MANAGER MENU\n";
        std::cout << "========================================\n";
        std::cout << "1. View Branch Customers\n2. View Branch Accounts\n3. View Account Requests\n"
                  << "4. Approve Request\n5. Reject Request\n6. View Transactions\n7. Logout\n";
        int choice = readInt("Enter choice: ");

        try {
            switch (choice) {
                case 1:
                    bankingService.viewBranchCustomers(manager->getBranchId());
                    break;
                case 2:
                    bankingService.viewBranchAccounts(manager->getBranchId());
                    break;
                case 3:
                    bankingService.viewAccountRequests(manager->getBranchId());
                    break;
                case 4: {
                    long reqId = readInt("Enter Request ID: ");
                    bankingService.approveRequest(reqId, manager->getUserId());
                    std::cout << "Request approved.\n";
                    break;
                }
                case 5: {
                    long reqId = readInt("Enter Request ID: ");
                    bankingService.rejectRequest(reqId, manager->getUserId());
                    std::cout << "Request rejected.\n";
                    break;
                }
                case 6:
                    bankingService.viewBranchTransactions(manager->getBranchId());
                    break;
                case 7:
                    std::cout << "Logging out...\n";
                    loggedIn = false;
                    break;
                default:
                    std::cout << "Invalid menu choice.\n";
            }
        } catch (const ValidationException& e) {
            std::cout << "Validation error: " << e.what() << "\n";
        } catch (const DatabaseException& e) {
            std::cout << "Database error: " << e.what() << "\n";
        }
    }
}

void Menu::adminMenu(Admin* admin) {
    bool loggedIn = true;
    while (loggedIn) {
        std::cout << "\n========================================\n";
        std::cout << "              ADMIN MENU\n";
        std::cout << "========================================\n";
        std::cout << "1. Create User\n2. Create Branch\n3. View Users\n4. View Branches\n"
                  << "5. View Accounts\n6. View Transactions\n7. View Requests\n8. Logout\n";
        int choice = readInt("Enter choice: ");

        try {
            switch (choice) {
                case 1: {
                    std::string name = readLine("Enter Name: ");
                    std::string pin = readMaskedPin("Enter PIN: ");
                    std::string role = readLine("Enter Role (CUSTOMER/MANAGER/ADMIN): ");
                    int branchId = -1;
                    if (role == "MANAGER") {
                        branchId = readInt("Enter Branch ID: ");
                    }
                    int newId = bankingService.createUser(name, pin, role, branchId);
                    std::cout << "User created with ID: " << newId << "\n";
                    break;
                }
                case 2: {
                    std::string name = readLine("Enter Branch Name: ");
                    std::string address = readLine("Enter Address: ");
                    int branchId = bankingService.createBranch(name, address);
                    std::cout << "Branch created with ID: " << branchId << "\n";
                    break;
                }
                case 3:
                    bankingService.viewAllUsers();
                    break;
                case 4:
                    bankingService.viewAllBranches();
                    break;
                case 5:
                    bankingService.viewAllAccounts();
                    break;
                case 6:
                    bankingService.viewAllTransactions();
                    break;
                case 7:
                    bankingService.viewAllRequests();
                    break;
                case 8:
                    std::cout << "Logging out...\n";
                    loggedIn = false;
                    break;
                default:
                    std::cout << "Invalid menu choice.\n";
            }
        } catch (const ValidationException& e) {
            std::cout << "Validation error: " << e.what() << "\n";
        } catch (const DatabaseException& e) {
            std::cout << "Database error: " << e.what() << "\n";
        }
    }
}
