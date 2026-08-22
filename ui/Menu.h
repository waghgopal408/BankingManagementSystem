#ifndef MENU_H
#define MENU_H

#include "../database/Database.h"
#include "../services/AuthenticationService.h"
#include "../services/BankingService.h"
#include "../models/User.h"

class Menu {
private:
    Database& db;
    AuthenticationService authService;
    BankingService bankingService;

    void showMainMenu();
    void handleRegister();
    void handleLogin();

    void customerMenu(Customer* customer);
    void managerMenu(Manager* manager);
    void adminMenu(Admin* admin);

public:
    explicit Menu(Database& database);
    void run();
};

#endif
