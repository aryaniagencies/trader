//test

#include <sqlite3.h>
#include <iostream>
#include <string>

int main() {
    sqlite3* db = nullptr;
    if (sqlite3_open("tasks.db", &db) != SQLITE_OK) {
        std::cerr << "Failed to open DB: " << sqlite3_errmsg(db) << "\n";
        sqlite3_close(db);
        return 1;
    }

    const char* create_sql =
        "CREATE TABLE IF NOT EXISTS tasks ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  title TEXT NOT NULL,"
        "  priority INTEGER NOT NULL"
        ");";

    char* err_msg = nullptr;
    if (sqlite3_exec(db, create_sql, nullptr, nullptr, &err_msg) != SQLITE_OK) {
        std::cerr << "Create table error: " << (err_msg ? err_msg : "unknown") << "\n";
        sqlite3_free(err_msg);
        sqlite3_close(db);
        return 1;
    }

    // Insert using a prepared statement and bound parameters
    const char* insert_sql = "INSERT INTO tasks (title, priority) VALUES (?, ?);";
    sqlite3_stmt* insert_stmt = nullptr;
    if (sqlite3_prepare_v2(db, insert_sql, -1, &insert_stmt, nullptr) == SQLITE_OK) {
        std::string title = "Ship C++ feature";
        int priority = 1;
        sqlite3_bind_text(insert_stmt, 1, title.c_str(), static_cast<int>(title.size()), SQLITE_TRANSIENT);
        sqlite3_bind_int(insert_stmt, 2, priority);

        if (sqlite3_step(insert_stmt) != SQLITE_DONE) {
            std::cerr << "Insert failed: " << sqlite3_errmsg(db) << "\n";
        }
    }
    sqlite3_finalize(insert_stmt);

    // Read rows
    const char* select_sql = "SELECT id, title, priority FROM tasks WHERE priority <= ?;";
    sqlite3_stmt* select_stmt = nullptr;
    if (sqlite3_prepare_v2(db, select_sql, -1, &select_stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(select_stmt, 1, 2);

        while (sqlite3_step(select_stmt) == SQLITE_ROW) {
            int id = sqlite3_column_int(select_stmt, 0);
            const unsigned char* text = sqlite3_column_text(select_stmt, 1);
            int prio = sqlite3_column_int(select_stmt, 2);

            std::cout << "#" << id << " [" << prio << "] "
                      << (text ? reinterpret_cast<const char*>(text) : "") << "\n";
        }
    }
    sqlite3_finalize(select_stmt);

    sqlite3_close(db);
    return 0;
}