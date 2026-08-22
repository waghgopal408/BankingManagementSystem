#include "database/Database.h"
#include "ui/Menu.h"
#include "exceptions/Exceptions.h"
#include <iostream>

int main() {
    try {
        Database db("banking.db");
        Menu menu(db);
        menu.run();
    } catch (const DatabaseException& e) {
        std::cerr << "Fatal database error: " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
