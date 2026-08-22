#ifndef DATABASE_H
#define DATABASE_H

#include "../sqlite3.h"
#include <string>
#include <vector>

class Database {
private:
    sqlite3* db;

    void createTables();
    void seedInitialData();

public:
    explicit Database(const std::string& filename);
    ~Database();

    sqlite3* getHandle() const;

    void execute(const std::string& sql);
    sqlite3_stmt* prepare(const std::string& sql);

    void beginTransaction();
    void commitTransaction();
    void rollbackTransaction();
};

#endif
